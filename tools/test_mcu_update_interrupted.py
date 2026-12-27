#!/usr/bin/env python3
"""Bench test: can an update that was cut off always be done again? BENCH BOARD ONLY: it erases the application.

For each case an update is started over the serial line and stopped. Then the board must be waiting for an update, without
starting the half-written application, and a normal update must work.

  erase     power cut while the application is being erased
  early     power cut after 3 blocks, in the middle of the 4th
  half      power cut half way
  last      power cut after all blocks but the last
  resume    the sender dies half way; a new one goes on where it stopped (--resume). The MCU keeps its power
  restart   the same, but the new one starts from the beginning. That has to wait until the MCU gives up, some minutes

A power cut is imitated: the update request in RAM is cleared and the chip is reset. On an unlocked chip that's done with the
probe. On a read-protected one there's no reset without the probe, so use --by-hand and cut the board's power when asked.

  python3 tools/test_mcu_update_interrupted.py FIRMWARE.bin [case ...]
"""
import argparse, os, socket, subprocess, sys, time

import serial

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import mcu_update_sender as sender  # noqa: E402

BENCH_CHIP = 0x05D6FF39  # the car's chip has another number
CASES = ("erase", "early", "half", "last", "resume")


class Probe:
    """One OpenOCD for the whole run, so that a reset comes within milliseconds."""

    def __init__(self):
        self.p = subprocess.Popen(["openocd", "-f", os.path.join(ROOT, "tools", "pico_stm32.cfg"), "-c", "gdb_port disabled",
                                   "-c", "telnet_port disabled", "-c", "tcl_port 6677", "-c", "init"],
                                  stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        end = time.time() + 8
        while True:
            try:
                self.s = socket.create_connection(("127.0.0.1", 6677), timeout=20)
                break
            except OSError:
                if time.time() > end or self.p.poll() is not None:
                    sys.exit("OpenOCD didn't start")
                time.sleep(0.1)

    def cmd(self, c):
        self.s.sendall(c.encode() + b"\x1a")
        r = b""
        while not r.endswith(b"\x1a"):
            r += self.s.recv(65536)
        return r[:-1].decode()

    def word(self, a):
        return int(self.cmd(f"mrw 0x{a:08x}"), 0)

    def close(self):
        try:
            self.cmd("shutdown")
        except OSError:
            pass
        self.p.wait(5)


def frames(ser, seconds, want=None):
    got, end = [], time.time() + seconds
    while time.time() < end:
        c, d = sender.read_frame(ser, 0.2)
        if c is not None:
            got.append((c, bytes(d)))
            if want and got[-1] == want:
                break
    return got


def start(ser, blocks):
    """Asks for an update until the bootloader is ready."""
    for _ in range(30):
        ser.write(sender.make_packet(0xE1, blocks.to_bytes(2, "big")))
        if frames(ser, 0.6, (0xE2, b"\x01"))[-1:] == [(0xE2, b"\x01")]:
            return
    raise AssertionError("the bootloader never got ready")


def block(wire, i):
    return sender.make_packet(0xE3, i.to_bytes(2, "big") + wire[i * 128:(i + 1) * 128])


def send(ser, wire, count):
    for i in range(count):
        ser.write(block(wire, i))
        r = frames(ser, 5 if i == 0 else 1, (0xE4, i.to_bytes(2, "big")))
        assert r[-1:] == [(0xE4, i.to_bytes(2, "big"))], f"block {i}: {r}"


def whole_update(path, *options):
    r = subprocess.run([sys.executable, os.path.join(ROOT, "tools", "mcu_update_sender.py"), "-p", "/dev/ttyACM0", path, *options],
                       capture_output=True, text=True, timeout=500)
    assert r.returncode == 0 and "SUCCESSFUL" in r.stdout, r.stdout[-300:] + r.stderr[-300:]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("firmware")
    ap.add_argument("cases", nargs="*", default=list(CASES))
    ap.add_argument("--by-hand", action="store_true", help="read-protected bench board: you cut the power yourself")
    a = ap.parse_args()
    plain = open(a.firmware, "rb").read()
    padded = plain + b"\xff" * (-len(plain) % 128)
    wire = sender.obfuscate(padded)
    n = len(wire) // 128
    probe = None
    if not a.by_hand:
        probe = Probe()
        chip = probe.word(0x1FFFF7E8)
        if chip != BENCH_CHIP:
            probe.close()
            sys.exit(f"This isn't the bench board (chip {chip:08x}). Nothing was changed.")
    failed = 0
    try:
        for case in a.cases:
            t0 = time.time()
            ser = serial.Serial("/dev/ttyACM0", 38400, timeout=0.05)
            try:
                if probe:
                    probe.cmd("mww 0x40011414 4")  # ignition on for the stock firmware, see run_bench_end_to_end_test.py
                start(ser, n)
                if case == "erase":
                    ser.write(block(wire, 0))
                    ser.flush()
                    time.sleep(0.4)  # the block takes 35 ms, the erase after it 1-2 s
                else:
                    sent = {"early": 3, "last": n - 1}.get(case, n // 2)
                    send(ser, wire, sent)
                    ser.write(block(wire, sent)[:70])
                    ser.flush()
                    time.sleep(0.05)
                note = ""
                if case not in ("resume", "restart"):
                    if probe:
                        probe.cmd("mww 0x20004004 0")
                        probe.cmd("reset run")
                    else:
                        input(f"{case}: turn the board's power OFF, wait 5 s, turn it ON again, then press Enter: ")
                    ser.reset_input_buffer()
                    got = frames(ser, 9, (0xE2, b"\x00"))
                    assert got and got[-1] == (0xE2, b"\x00"), f"it doesn't ask for an update: {got}"
                    assert not any(c == 0x7F for c, _ in got), "it started the half-written application"
                    if probe:
                        note = f", flag {probe.word(0x08002FFC) >> 16:04x}, asked after the cut"
                ser.close()
                t1 = time.time()
                whole_update(a.firmware, *(["--resume"] if case == "resume" else []))
                note += f", new update took {time.time() - t1:.0f} s"
                time.sleep(2.5)
                if probe:
                    probe.cmd("halt")
                    probe.cmd(f"dump_image /tmp/mcu-interrupted.bin 0x08003000 {len(plain)}")
                    probe.cmd("resume")
                    with open("/tmp/mcu-interrupted.bin", "rb") as f:
                        assert f.read() == plain, "the flash isn't the same as the file"
                    os.unlink("/tmp/mcu-interrupted.bin")
                    assert probe.word(0x08002FFC) >> 16 == 0xFFFF, "the flag is still set"
                    assert probe.word(0xE000ED08) == 0x08003000, "the application isn't running"
                    note += ", flash same as the file, application running"
                print(f"{case}: ok{note} ({time.time() - t0:.0f} s)", flush=True)
            except AssertionError as e:
                failed += 1
                print(f"{case}: FAILED: {e}", flush=True)
            finally:
                ser.close()
    finally:
        if probe:
            probe.close()
    print("all ok" if not failed else f"{failed} failed")
    return failed != 0


if __name__ == "__main__":
    sys.exit(main())
