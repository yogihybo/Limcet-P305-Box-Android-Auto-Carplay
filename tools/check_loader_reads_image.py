#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Would the box's factory loader start U-Boot from this card image? Runs the loader's own code on a PC.

usage: check_loader_reads_image.py IMAGE...        (needs: pip install unicorn)

It runs the card routine (0x3500) of the factory Stepldr.bin in an ARM emulator. Only the card controller and the serial
output are replaced: sectors come from the image file. Passes if the loader jumps to 0x30000 with UBOOT.BIN there."""
import os
import struct
import sys

from unicorn import UC_ARCH_ARM, UC_HOOK_CODE, UC_MODE_ARM, Uc, UcError
from unicorn.arm_const import (UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_SP)

LOADER = os.path.join(os.path.dirname(__file__), "..", "firmware_dumps", "AA-NEW-P306_extracted", "Stepldr.bin")
UBOOT, RETURN = 0x30000, 0x7F0000


def run(image):
    said, reads, ended = [], [], []
    f = open(image, "rb")
    mu = Uc(UC_ARCH_ARM, UC_MODE_ARM)
    mu.mem_map(0, 0x800000)
    mu.mem_map(0xE0000000, 0x10000000)  # chip registers
    mu.mem_write(0, open(LOADER, "rb").read())

    def text(a):
        return bytes(mu.mem_read(a, 80)).split(b"\0")[0].decode("latin1").strip()

    def read_sectors(uc, *_):  # first sector, count, buffer
        first, count, buffer = (uc.reg_read(r) for r in (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2))
        f.seek(first * 512)
        uc.mem_write(buffer, f.read(count * 512).ljust(count * 512, b"\0"))
        reads.append(count)

    def end(uc, pc, *_):
        ended.append(pc)
        uc.emu_stop()

    # Pins, card present (1 = yes), card start-up (0 = fine), read sectors (0 = fine), print: each only returns its answer
    for a, answer in ((0x2570, 0), (0x30C4, 1), (0x308C, 0), (0x2D00, 0), (0x3814, 0)):
        mu.mem_write(a, bytes([answer]) + bytes.fromhex("00a0e3" "1eff2fe1"))  # mov r0, #answer; bx lr
    mu.hook_add(UC_HOOK_CODE, read_sectors, begin=0x2D00, end=0x2D00)
    mu.hook_add(UC_HOOK_CODE, lambda uc, *_: said.append(text(uc.reg_read(UC_ARM_REG_R0))), begin=0x3814, end=0x3814)
    for a in (UBOOT, RETURN):
        mu.hook_add(UC_HOOK_CODE, end, begin=a, end=a)
    mu.reg_write(UC_ARM_REG_SP, 0x7E0000)
    mu.reg_write(UC_ARM_REG_LR, RETURN)
    try:
        mu.emu_start(0x3500, 0xFFFFFFFC, timeout=20_000_000)
    except UcError as e:
        said.append(f"(emulator: {e} at {mu.reg_read(UC_ARM_REG_PC):#x})")
    return ended == [UBOOT], bytes(mu.mem_read(UBOOT, 0x80000)), said, sum(reads)


def uboot_of(image):
    """UBOOT.BIN straight from the image's FAT32 partition."""
    f = open(image, "rb")
    base = struct.unpack_from("<I", f.read(512), 454)[0] * 512
    f.seek(base)
    v = f.read(512)
    spc, res = v[13], struct.unpack_from("<H", v, 14)[0]
    fs, root = struct.unpack_from("<I", v, 36)[0], struct.unpack_from("<I", v, 44)[0]
    f.seek(base + res * 512)
    fat = f.read(fs * 512)

    def chain(c):
        out = b""
        while 2 <= c < 0x0FFFFFF8:
            f.seek(base + (res + v[16] * fs + (c - 2) * spc) * 512)
            out += f.read(spc * 512)
            c = struct.unpack_from("<I", fat, c * 4)[0] & 0x0FFFFFFF
        return out

    d = chain(root)
    for i in range(0, len(d), 32):
        if d[i:i + 11] == b"UBOOT   BIN":
            hi, lo, size = struct.unpack_from("<H", d, i + 20)[0], struct.unpack_from("<H", d, i + 26)[0], struct.unpack_from("<I", d, i + 28)[0]
            return i // 32, chain(hi << 16 | lo)[:size]
    return None, b""


failed = 0
for p in sys.argv[1:] or sys.exit(__doc__):
    entry, want = uboot_of(p)
    jumped, got, said, sectors = run(p)
    good = jumped and bool(want) and got[:len(want)] == want
    failed += not good
    print(f"{'ok  ' if good else 'FAIL'} {os.path.basename(p)}: UBOOT.BIN is root entry {entry}, {len(want)} bytes; {sectors} sectors read; loader said: {said}")
sys.exit(failed != 0)
