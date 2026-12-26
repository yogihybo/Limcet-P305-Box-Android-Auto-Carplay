#!/usr/bin/env python3
"""Bench board check of the recorder, with no CAN bus: each controller receives its own messages.

    python3 test_loopback.py

In silent loopback mode the messages stay inside the chip, so nothing reaches the CAN pins. It checks the
chip, the recorder and the PC side together, but not the CAN speed or the wiring. Run it from any folder.
"""
import os
import random
import struct
import subprocess
import sys
import tempfile
import time

import can_record as r

IMAGE = os.path.join(r.HERE, "build", "recorder.bin")
if subprocess.call(["make", "-s", "-C", r.HERE]):
    sys.exit("The recorder didn't build.")
random.seed(5)
ok = True
with tempfile.TemporaryDirectory() as folder:
    probe = r.Probe(folder)

    def write(addr, value):
        probe.command(f"mww 0x{addr:08x} 0x{value:08x}")

    def read(addr):
        return struct.unpack("<I", probe.read(addr, 4))[0]

    try:
        r.start(probe, IMAGE)
        for bus, base in ((1, 0x40006400), (2, 0x40006800)):
            write(base, (read(base) | 1) & ~2)                  # MCR: initialisation mode
            time.sleep(0.05)
            write(base + 0x1C, read(base + 0x1C) | 1 << 30)     # BTR: loopback, as well as silent
            if read(base + 0x1C) >> 30 != 3:
                sys.exit(f"CAN{bus} isn't in silent loopback mode. Nothing was sent.")
            write(base, read(base) & ~3)
            time.sleep(0.05)
            before, sent, got = probe.info()["written"], [], []
            for i in range(60):
                extended = i % 4 == 3
                ident = random.getrandbits(29 if extended else 11)
                size, data = random.randint(0, 8), random.randbytes(8)
                low, high = struct.unpack("<2I", data)
                write(base + 0x184, size)
                write(base + 0x188, low)
                write(base + 0x18C, high)
                write(base + 0x180, (ident << 3 | 4 if extended else ident << 21) | 1)
                sent.append((bus, f"{ident:08X}" if extended else f"{ident:03X}", data[:size].hex().upper()))
            time.sleep(0.1)
            info = probe.info()
            for slot, count in r.ranges(before, info["written"])[1]:
                raw = probe.read(r.RING + slot * 16, count * 16)
                for i in range(count):
                    f = r.parse_frame(raw[i * 16:i * 16 + 16])
                    got.append((f["bus"], f["id"], f["data"]))
            ok &= got == sent
            print(f"CAN{bus}: sent {len(sent)}, received {len(got)}, {'identical' if got == sent else 'DIFFERENT'}")
    finally:
        probe.close()
print("loopback: ok" if ok else "loopback: FAILED")
sys.exit(not ok)
