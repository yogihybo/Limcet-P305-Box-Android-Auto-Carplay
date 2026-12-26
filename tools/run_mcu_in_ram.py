#!/usr/bin/env python3
"""Run our MCU firmware from the chip's memory, leaving its flash alone.

    make -C hardware/MCU/source RAM=1
    python3 tools/run_mcu_in_ram.py

The probe is set up without any flash commands, so this can't erase or change the chip's own firmware.
It runs until the chip loses power or resets; then the firmware in flash starts again.
BENCH BOARD ONLY so far. Unlike the CAN recorder, this drives the MCU's outputs and joins the CAN bus.
"""
import os
import struct
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
IMAGE = os.path.join(ROOT, "hardware/MCU/source/build_ram/can_app.bin")
BASE = 0x20008000
UPDATE_FLAG = 0x20004004        # the bootloader reads this after a reset


def main():
    try:
        image = open(IMAGE, "rb").read()
    except OSError:
        sys.exit("No program. Run: make -C hardware/MCU/source RAM=1")
    stack, start = struct.unpack_from("<2I", image)
    if len(image) > 0x8000 or not BASE < start < BASE + len(image) or not 0x20000000 < stack <= BASE:
        sys.exit(f"{IMAGE} isn't a memory build. Nothing was loaded.")
    commands = [
        "init", "reset halt",
        "mww 0xE0042004 0x300",                 # the watchdogs wait while the chip is halted
        f"mww 0x{UPDATE_FLAG:08x} 0",
        f"load_image {IMAGE} 0x{BASE:08x} bin", f"verify_image {IMAGE} 0x{BASE:08x} bin",
        f"mww 0xE000ED08 0x{BASE:08x}",         # vector table
        f"reg sp 0x{stack:08x}", "reg xPSR 0x01000000", f"reg pc 0x{start & ~1:08x}", "resume", "sleep 300",
        "mdw 0xE000ED08", "mdw 0xE000ED28", "shutdown",
    ]
    args = ["openocd", "-f", os.path.join(ROOT, "tools/pico_stm32_vehicle_readonly.cfg"),
            "-c", "cortex_m reset_config sysresetreq"]
    for command in commands:
        args += ["-c", command]
    run = subprocess.run(args, capture_output=True, text=True, timeout=30)
    text = run.stdout + run.stderr
    if f"0xe000ed08: {BASE:08x}" not in text or "0xe000ed28: 00000000" not in text or "verified" not in text:
        sys.exit("It didn't start:\n" + text[-1500:])
    print(f"Running from memory at 0x{BASE:08x}, {len(image)} bytes, no faults. Flash wasn't touched.")


if __name__ == "__main__":
    main()
