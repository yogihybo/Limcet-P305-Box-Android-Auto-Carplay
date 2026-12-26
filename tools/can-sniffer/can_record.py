#!/usr/bin/env python3
"""Record the car's CAN messages through the MCU, listening only. Nothing is written to flash.

A small program (recorder.c) is loaded into the MCU's memory over the debug probe and copies every
message into a buffer, which this script reads out into a CSV file.

    python3 can_record.py drive.csv                 # stops after 10 minutes, or Ctrl+C
    python3 can_record.py drive.csv --minutes 3

While it runs, type a note and press Enter ("reverse", "60 km/h"). Notes go in the file with the
time, and can_report.py uses them. The head unit is off meanwhile: switch the car's power off and on
afterwards. Read README.md first.
"""
import argparse
import csv
import os
import select
import struct
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, ".."))
from openocd import OpenOcd  # noqa: E402

INFO, RING, FRAMES, MAGIC = 0x20001000, 0x20002000, 3584, 0x43414E52
UPDATE_FLAG = 0x20004004        # the bootloader reads this after a reset
VTOR, DBGMCU_CR = 0xE000ED08, 0xE0042004
PORT = 6667


def parse_frame(raw):
    time_dlc, ident, d0, d1 = struct.unpack("<4I", raw)
    size = min(time_dlc >> 28, 8)
    ext = ident >> 31
    return {
        "ms": time_dlc & 0x0FFFFFFF, "bus": 2 if ident & (1 << 30) else 1,
        "id": f"{ident & 0x1FFFFFFF:08X}" if ext else f"{ident & 0x7FF:03X}",
        "remote": (ident >> 29) & 1 if not ext else 0,
        "data": struct.pack("<2I", d0, d1)[:size].hex().upper(),
    }


def ranges(read, written):
    """Which parts of the ring to fetch: (skipped, [(first slot, count), ...])."""
    new = (written - read) & 0xFFFFFFFF
    # Keep clear of the slots that are overwritten while we read.
    skipped = max(0, new - (FRAMES - 512))
    first, count = (read + skipped) % FRAMES, new - skipped
    head = min(count, FRAMES - first)
    return skipped, [(s, n) for s, n in ((first, head), (0, count - head)) if n]


class Probe:
    def __init__(self, folder):
        self.dump = os.path.join(folder, "dump.bin")
        self.proc = subprocess.Popen(
            ["openocd", "-f", os.path.join(HERE, "..", "pico_stm32_vehicle_readonly.cfg"),
             "-c", "cortex_m reset_config sysresetreq", "-c", f"tcl_port {PORT}", "-c", "adapter speed 4000",
             "-c", "init"], stdout=open(os.path.join(folder, "openocd.log"), "w"), stderr=subprocess.STDOUT)
        for _ in range(50):
            self.rpc = OpenOcd("localhost", PORT)
            try:
                self.rpc.connect()
                return
            except OSError:
                if self.proc.poll() is not None:
                    break
                time.sleep(0.1)
        self.proc.terminate()
        sys.exit("The probe didn't connect:\n" + open(os.path.join(folder, "openocd.log")).read()[-1500:])

    def command(self, text):
        return self.rpc.send(f"capture {{{text}}}")

    def read(self, addr, size):
        if os.path.exists(self.dump):
            os.unlink(self.dump)
        out = self.command(f"dump_image {self.dump} 0x{addr:08x} {size}")
        data = open(self.dump, "rb").read() if os.path.exists(self.dump) else b""
        if len(data) != size:
            sys.exit(f"Lost the connection to the MCU: {out}")
        return data

    def info(self):
        names = ("magic", "written", "ms", "clock_ok", "over1", "over2", "esr1", "esr2", "failed")
        return dict(zip(names, struct.unpack("<9I", self.read(INFO, 36))))

    def close(self):
        try:
            self.command("halt")
            self.command(f"mww 0x{UPDATE_FLAG:08x} 0")
        except OSError:
            pass
        self.proc.terminate()


def start(probe, image):
    raw = open(image, "rb").read()
    sp, pc = struct.unpack_from("<2I", raw)
    for text in ("reset halt", f"mww 0x{DBGMCU_CR:08x} 0x300", f"mww 0x{INFO:08x} 0",
                 f"load_image {image} 0x20000000 bin"):
        out = probe.command(text)
    if probe.read(0x20000000, len(raw)) != raw:
        sys.exit(f"The recorder didn't load: {out}")
    for text in (f"mww 0x{VTOR:08x} 0x20000000", f"reg sp 0x{sp:08x}", "reg xPSR 0x01000000",
                 f"reg pc 0x{pc & ~1:08x}", "resume"):
        probe.command(text)
    time.sleep(0.5)
    info = probe.info()
    if info["magic"] != MAGIC:
        sys.exit("The recorder didn't start. Nothing was changed; switch the power off and on.")
    print("Recording, listening only." + ("" if info["clock_ok"] else " WARNING: the crystal didn't start, "
          "so the CAN speed is only approximate and there may be errors."))
    for bit, name in ((1, "CAN1"), (2, "CAN2")):
        if info["failed"] & bit:
            print(f"{name} hasn't seen a quiet bus yet.")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("file", help="CSV file to write")
    ap.add_argument("--minutes", type=float, default=10)
    args = ap.parse_args()
    if os.path.exists(args.file):
        sys.exit(f"{args.file} already exists. Choose another name.")
    image = os.path.join(HERE, "build", "recorder.bin")
    if subprocess.call(["make", "-s", "-C", HERE]) or not os.path.exists(image):
        sys.exit("The recorder didn't build.")

    with tempfile.TemporaryDirectory() as folder, open(args.file, "w", newline="") as out:
        rows = csv.writer(out)
        rows.writerow(["seconds", "bus", "id", "remote", "data", "note"])
        probe = Probe(folder)
        read = skipped = 0
        began = said = time.time()
        try:
            start(probe, image)
            while time.time() - began < args.minutes * 60:
                info = probe.info()
                lost, parts = ranges(read, info["written"])
                skipped += lost
                for slot, count in parts:
                    raw = probe.read(RING + slot * 16, count * 16)
                    for i in range(count):
                        f = parse_frame(raw[i * 16:i * 16 + 16])
                        rows.writerow([f"{f['ms'] / 1000:.3f}", f["bus"], f["id"], f["remote"], f["data"], ""])
                read = info["written"]
                if select.select([sys.stdin], [], [], 0)[0]:
                    note = sys.stdin.readline().strip()
                    if note:
                        rows.writerow([f"{info['ms'] / 1000:.3f}", "", "", "", "", note])
                        print(f"  noted at {info['ms'] / 1000:.1f} s")
                if time.time() - said > 5:
                    said = time.time()
                    out.flush()
                    print(f"{info['ms'] / 1000:6.0f} s  {read} messages, {skipped} missed by the PC, "
                          f"chip buffer full {info['over1'] + info['over2']} times, "
                          f"errors {info['esr1']:08X} {info['esr2']:08X}")
        except KeyboardInterrupt:
            pass
        finally:
            probe.close()
    print(f"\n{read - skipped} messages in {args.file}, {skipped} missed. Unplug the probe, then switch the power off and on.")


if __name__ == "__main__":
    main()
