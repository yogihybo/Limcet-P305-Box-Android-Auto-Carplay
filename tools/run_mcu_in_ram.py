#!/usr/bin/env python3
"""Run our MCU firmware from the chip's memory, leaving its flash alone.

    make -C hardware/MCU/source RAM=1
    python3 tools/run_mcu_in_ram.py              our firmware
    python3 tools/run_mcu_in_ram.py --factory    the factory app, from our reconstruction of it

The probe is set up without any flash commands, so this can't erase or change the chip's own firmware.
It runs until the chip loses power or resets; then the firmware in flash starts again.
BENCH BOARD ONLY so far. Unlike the CAN recorder, this drives the MCU's outputs and joins the CAN bus.
"""
import os
import struct
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
IMAGE = os.path.join(ROOT, "hardware/MCU/source/build_ram/can_app.bin")
BASE = 0x20008000
UPDATE_FLAG = 0x20004004        # the bootloader reads this after a reset


FACTORY = os.path.join(ROOT, "hardware/MCU/live_dumps/vehicle_live_2026-09-14/live_factory_app_52k_reconstructed.bin")
APP, APP_END = 0x08003000, 0x0800D398   # where the factory app runs from in flash
FACTORY_BASE = 0x20005400               # above the 20 KB of memory it uses
# Every place in it that holds an address inside itself: the vectors, the constants that the code
# loads (found by scanning), and these tables.
TABLES = [(0x08003004, 0x08003150), (0x0800B988, 0x0800BA24), (0x0800D278, 0x0800D2CC)]


def factory_image():
    """The factory app with its own addresses moved to FACTORY_BASE."""
    image = bytearray(open(FACTORY, "rb").read()[:APP_END - APP])
    places = {a for start, end in TABLES for a in range(start, end, 4)}
    for at in range(0x150, 0x8980, 2):      # LDR Rt, [PC, #n]
        op = struct.unpack_from("<H", image, at)[0]
        if op >> 11 == 9:
            places.add(((APP + at + 4) & ~3) + (op & 0xFF) * 4)
    for place in places:
        if place - APP + 4 <= len(image):
            value = struct.unpack_from("<I", image, place - APP)[0]
            if APP <= value <= APP_END:
                struct.pack_into("<I", image, place - APP, value - APP + FACTORY_BASE)
    return bytes(image)


def load_commands(factory=False, workdir=None):
    """(openocd commands that load the firmware and leave it ready to resume, base address, size)"""
    if factory:
        base, image = FACTORY_BASE, factory_image()
        path = os.path.join(workdir or tempfile.mkdtemp(), "factory_ram.bin")
        with open(path, "wb") as f:
            f.write(image)
    else:
        base, path = BASE, IMAGE
        try:
            image = open(path, "rb").read()
        except OSError:
            sys.exit("No program. Run: make -C hardware/MCU/source RAM=1")
    stack, start = struct.unpack_from("<2I", image)
    if base + len(image) > 0x20010000 or not base < start < base + len(image) or not 0x20000000 < stack <= base:
        sys.exit(f"{path} isn't a memory build. Nothing was loaded.")
    return [
        "init", "reset halt",
        "mww 0xE0042004 0x300",                 # the watchdogs wait while the chip is halted
        f"mww 0x{UPDATE_FLAG:08x} 0",
        f"load_image {path} 0x{base:08x} bin", f"verify_image {path} 0x{base:08x} bin",
        f"mww 0xE000ED08 0x{base:08x}",         # vector table
        f"reg sp 0x{stack:08x}", "reg xPSR 0x01000000", f"reg pc 0x{start & ~1:08x}",
    ], base, len(image)


def main():
    if sys.argv[1:] not in ([], ["--factory"]):
        sys.exit(__doc__)
    commands, base, size = load_commands(factory=bool(sys.argv[1:]))
    commands += ["resume", "sleep 300", "mdw 0xE000ED08", "mdw 0xE000ED28", "shutdown"]
    args = ["openocd", "-f", os.path.join(ROOT, "tools/pico_stm32_vehicle_readonly.cfg"),
            "-c", "cortex_m reset_config sysresetreq"]
    for command in commands:
        args += ["-c", command]
    run = subprocess.run(args, capture_output=True, text=True, timeout=30)
    text = run.stdout + run.stderr
    if f"0xe000ed08: {base:08x}" not in text or "0xe000ed28: 00000000" not in text or "verified" not in text:
        sys.exit("It didn't start:\n" + text[-1500:])
    print(f"Running from memory at 0x{base:08x}, {size} bytes, no faults. Flash wasn't touched.")


if __name__ == "__main__":
    main()
