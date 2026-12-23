#!/usr/bin/env python3
"""
build_tools/patch_uboot.py - Patch compiled-in environment in ARK1680 U-Boot binary

The U-Boot binary contains a small compiled-in env block used as fallback
when the primary env storage (NAND mtd3) fails its CRC check. This script:
  1. Finds and patches key=value pairs in that block
  2. Patches the ARM32 MOV instructions that load CONFIG_ENV_OFFSET (0x120000)
     to load an invalid address (0xFF000000) instead, forcing CRC failure so
     U-Boot uses the compiled-in defaults

Background:
  The ARK1680 U-Boot encodes CONFIG_ENV_OFFSET=0x120000 as a rotated
  immediate in ARM32 MOV instructions (imm12=0x0812, i.e. 0x12 ROR 16).
  A naive byte-search for \\x00\\x00\\x12\\x00 finds only non-aligned hits
  inside unrelated instructions. The correct approach is to search for the ARM
  instruction encoding at 4-byte-aligned addresses.

  --mode sdboot needs ~500 bytes for its full env preset. A raw NAND-dumped
  or Holden-derived uboot.bin has no reserved env buffer — only a handful of
  incidental padding bytes exist before real binary data (a command table) —
  so --mode sdboot is refused on those binaries by measure_env_capacity().
  It only works on a binary genuinely compiled with a real CONFIG_ENV_SIZE
  buffer (real ARK1680 BSP source, e.g. linux-arkmicro). See
  docs/reference/UBOOT_REVERSE_ENGINEERING.md for the full writeup, including a real
  corrupted uboot_sdboot.bin this project produced by getting this wrong
  before the safety check existed — quarantined under corrupted/, do not use.

  Without a real BSP-compiled U-Boot available, boot from SD manually at the
  U-Boot prompt instead of patching the binary at all — see the README's
  "Manual SD Card Boot" section (no patching, no corruption risk).

Examples:
  # Inspect compiled-in env
  python build_tools/patch_uboot.py -i uboot.bin --dump-env

  # Find ARM MOV instructions that load CONFIG_ENV_OFFSET
  python build_tools/patch_uboot.py -i uboot.bin --find-nand-offset

  # Source-compiled binary with a real env buffer: only needs NAND offset disabled
  python build_tools/patch_uboot.py -i uboot_sdboot.bin -o uboot_final.bin --patch-nand-offset

  # Full sdboot preset — only works on a binary with a real reserved env
  # buffer; refused (not corrupted) on a raw/Holden-derived uboot.bin
  python build_tools/patch_uboot.py -i uboot_sdboot.bin -o uboot_final.bin --mode sdboot --patch-nand-offset

  # Custom root device
  python build_tools/patch_uboot.py -i uboot_sdboot.bin -o uboot_final.bin --mode sdboot --root /dev/mmcblk1p2 --patch-nand-offset

  # Minimal script-loading bootcmd — fits a raw/Holden-derived uboot.bin's
  # tiny ~52 B safe capacity. --replace-env drops bootdelay/baudrate to make
  # room. Pair with a boot script named "s" on SD p1 — see
  # firmware_source/env/sdboot_script.txt and docs/reference/UBOOT_REVERSE_ENGINEERING.md.
  python build_tools/patch_uboot.py -i uboot.bin -o uboot_selfcontained.bin --mode sdscript --replace-env --patch-nand-offset

  # Manual, single-value env patch — safe even on a raw/Holden-derived
  # uboot.bin as long as the new value is no longer than the old one
  python build_tools/patch_uboot.py -i uboot.bin -o uboot_patched.bin --set bootdelay=9

  # Dry run — show what would change without writing
  python build_tools/patch_uboot.py -i uboot_sdboot.bin --mode sdboot --patch-nand-offset --dry-run
"""

import argparse
import datetime
import struct
import sys
from pathlib import Path


def patch_uboot_banner(data: bytearray, tag: str = "ubootconsole") -> str:
    """
    Patch the U-Boot startup header version string in-place without changing
    binary length or structure.

    Original: "U-Boot 2012.10 (root2023120611 - 11:46:47)"
    Patched : "U-Boot 2012.10 (ubootconsole 2026-07-23 ...)"
    """
    marker = b'U-Boot 2012.10 ('
    idx = data.find(marker)
    if idx == -1:
        return None
    end_idx = data.find(b')', idx)
    if end_idx == -1:
        return None

    orig_banner = data[idx:end_idx + 1].decode('latin1')
    orig_len = len(orig_banner)

    now_str = datetime.datetime.now().strftime('%Y-%m-%d %H:%M')
    new_inner = f"U-Boot 2012.10 ({tag} {now_str})"

    if len(new_inner) < orig_len:
        new_banner = new_inner[:-1] + ' ' * (orig_len - len(new_inner)) + ')'
    elif len(new_inner) > orig_len:
        new_banner = new_inner[:orig_len - 1] + ')'
    else:
        new_banner = new_inner

    data[idx:idx + len(new_banner)] = new_banner.encode('latin1')
    return new_banner


# ---------------------------------------------------------------------------
# Compiled-in env block
# ---------------------------------------------------------------------------

def find_env_block(data: bytes) -> int:
    """
    Find the compiled-in env block offset by locating 'bootcmd=' preceded
    by a null byte (start of a new env entry) or at offset 0.
    Returns -1 if not found.
    """
    marker = b'bootcmd='
    pos = 0
    while True:
        idx = data.find(marker, pos)
        if idx == -1:
            return -1
        if idx == 0 or data[idx - 1] == 0:
            return idx
        pos = idx + 1


def parse_env(data: bytes, offset: int, max_size: int = 4096) -> dict:
    """Parse null-terminated key=value pairs from env block into an ordered dict."""
    env = {}
    pos = offset
    end = min(offset + max_size, len(data))
    while pos < end:
        null = data.find(b'\x00', pos, end)
        if null == -1 or null == pos:
            break
        entry = data[pos:null].decode('ascii', errors='replace')
        if '=' in entry:
            k, v = entry.split('=', 1)
            env[k] = v
        pos = null + 1
    return env


def serialize_env(env: dict) -> bytes:
    """Serialize env dict to null-terminated byte string (double-null terminated)."""
    entries = [f'{k}={v}'.encode('ascii') for k, v in env.items()]
    return b'\x00'.join(entries) + b'\x00\x00'


def measure_env_capacity(data: bytes, offset: int, max_size: int) -> tuple:
    """
    Measure how many bytes from offset are safe to overwrite.

    Many U-Boot binaries (e.g. a raw NAND dump) don't reserve a fixed-size
    buffer for the compiled-in env — the env strings sit directly against
    whatever binary data follows (command tables, code, ...), with at most a
    few incidental zero bytes of alignment padding. Blindly clearing a fixed
    max_size window in that case overwrites real data. Only source-compiled
    binaries with a real CONFIG_ENV_SIZE buffer (e.g. uboot_sdboot.bin) have
    a large genuine zero-padded region here.

    Returns (original_length, safe_capacity):
      - original_length: bytes from offset through the env block's own
        double-null terminator (i.e. exactly what's already env content).
      - safe_capacity: original_length plus any zero bytes immediately
        following it (verified padding), capped at max_size. It is never
        safe to write more than this many bytes at offset.
    """
    pos = offset
    end = min(offset + max_size, len(data))
    while pos < end:
        null = data.find(b'\x00', pos, end)
        if null == -1:
            pos = end
            break
        if null == pos:
            pos = null + 1
            break
        pos = null + 1
    original_length = pos - offset

    safe_capacity = original_length
    while offset + safe_capacity < end and data[offset + safe_capacity] == 0:
        safe_capacity += 1

    return original_length, safe_capacity


def patch_env_block(data: bytearray, offset: int, patches: dict,
                    max_size: int = 4096, replace: bool = False) -> bool:
    """
    Merge patches into the existing compiled-in env block and write back.
    If replace=True, the existing env is discarded entirely and only
    `patches` is written — useful to free up space in a tiny compiled-in
    buffer (e.g. dropping bootdelay/baudrate to fit a longer bootcmd).
    Only ever touches bytes verified safe by measure_env_capacity() — never
    the fixed max_size window itself. Returns False if the patched env
    doesn't fit in that safe region.
    """
    if replace:
        env = dict(patches)
    else:
        env = parse_env(bytes(data), offset, max_size)
        env.update(patches)
    serialized = serialize_env(env)

    original_length, safe_capacity = measure_env_capacity(bytes(data), offset, max_size)

    if len(serialized) > safe_capacity:
        print(f"ERROR: patched env ({len(serialized)} B) exceeds the {safe_capacity} B "
              f"safe to rewrite here")
        print(f"       ({original_length} B of existing env + "
              f"{safe_capacity - original_length} B of verified zero padding).")
        print("       Writing more would overwrite non-zero data immediately after the")
        print("       env block — expected for a raw/dumped uboot.bin with no reserved")
        print("       env buffer. Use a source-compiled binary with a real env buffer")
        print("       (e.g. uboot_sdboot.bin) instead, or reduce the env entries.")
        return False

    write_len = max(len(serialized), original_length)
    padded = serialized + b'\x00' * (write_len - len(serialized))
    data[offset:offset + write_len] = padded
    return True


# ---------------------------------------------------------------------------
# NAND env offset — ARM instruction patching
# ---------------------------------------------------------------------------

# NAND env partition start on Prado: mtd3 (U-Boot-Env) at 128K+512K+512K = 0x120000
DEFAULT_NAND_ENV_OFFSET = 0x00120000

# Replacement offset — beyond any real NAND range, guarantees CRC failure
INVALID_NAND_OFFSET = 0xFF000000

# ARM32 rotated-immediate encoding of 0x120000:
#   0x12 ROR 16  → imm8=0x12, rot4=8 → imm12 = (8<<8)|0x12 = 0x0812
_IMM12_VALID   = 0x0812

# ARM32 rotated-immediate encoding of 0xFF000000:
#   0xFF ROR 8   → imm8=0xFF, rot4=4 → imm12 = (4<<8)|0xFF = 0x04FF
_IMM12_INVALID = 0x04FF

# Instruction mask/pattern for "AL-condition MOV Rd, #0x120000" (any Rd):
#   bits 31-28 = 1110 (AL), 27-26 = 00, 25 (I) = 1, 24-21 = 1101 (MOV),
#   20 (S) = 0, 19-16 = 0000 (Rn ignored), 15-12 = Rd (variable), 11-0 = imm12
_MOV_MASK    = 0xFFFF0FFF   # mask out Rd nibble (bits 15-12)
_MOV_PATTERN = 0xE3A00000 | _IMM12_VALID   # 0xE3A00812 with Rd=0


def find_nand_offset_candidates(data: bytes) -> list:
    """
    Find all 4-byte-aligned ARM32 MOV instructions that load DEFAULT_NAND_ENV_OFFSET.
    Returns list of dicts with 'offset', 'word', and 'rd' keys.
    """
    candidates = []
    for off in range(0, len(data) - 3, 4):
        w = struct.unpack_from('<I', data, off)[0]
        if (w & _MOV_MASK) == _MOV_PATTERN:
            rd = (w >> 12) & 0xF
            candidates.append({'offset': off, 'word': w, 'rd': rd})
    return candidates


def patch_nand_offset(data: bytearray, candidates: list,
                      new_imm12: int = _IMM12_INVALID) -> int:
    """
    Patch all found MOV Rd, #0x120000 instructions to MOV Rd, #0xFF000000.
    Returns the number of instructions patched.
    """
    count = 0
    for c in candidates:
        old_w = struct.unpack_from('<I', data, c['offset'])[0]
        new_w = (old_w & ~0xFFF) | new_imm12
        struct.pack_into('<I', data, c['offset'], new_w)
        count += 1
    return count


# ---------------------------------------------------------------------------
# Preset profiles
# ---------------------------------------------------------------------------

PRESETS = {
    'sdboot': {
        'description': 'Boot from SD card — ext4 rootfs on /dev/mmcblk0p2',
        'env': {
            'bootcmd':    'run sdboot',
            'bootfile':   'zImage',
            'mmcdev':     '1',
            'bootdelay':  '3',
            'sdboot':     (
                'run sdbootargs; '
                'fatload mmc ${mmcdev}:1 ${loadaddr} ${bootfile}; '
                'bootz ${loadaddr}'
            ),
            'sdbootargs': (
                'setenv bootargs console=ttyS0,115200n8 console=tty0 mem=180M '
                'root=/dev/mmcblk0p2 rootfstype=ext4 rootwait rw'
            ),
            # usbboot convenience: 'run usbboot' at U-Boot prompt to boot from USB drive
            # USB drive layout: FAT p1 with zImage, ext4 p2 as rootfs (/dev/sda2 in kernel)
            'usbboot':     (
                'usb start; '
                'fatload usb 0:1 ${loadaddr} ${bootfile}; '
                'run usbbootargs; '
                'bootz ${loadaddr}'
            ),
            'usbbootargs': (
                'setenv bootargs console=ttyS0,115200n8 console=tty0 mem=180M '
                'root=/dev/sda2 rootfstype=ext4 rootwait rw'
            ),
        },
    },
    'hybrid': {
        'description': 'Hybrid Boot — SD Kernel (zImage_stock) + NAND RootFS/partitions',
        'env': {
            'bootcmd':    'run sdboot',
            'bootfile':   'zImage_stock',
            'bootdelay':  '2',
            'sdboot':     (
                'run sdbootargs; '
                'fatload mmc 0:1 1000000 ${bootfile}; '
                'bootz 1000000'
            ),
            'sdbootargs': (
                'setenv bootargs console=ttyS0,115200n8 mem=180M earlyprintk=serial '
                'ubi.mtd=6 root=ubi0:rootfs rootfstype=ubifs rootwait ro ${mtdparts} screen=${screen}'
            ),
        },
    },
    'sdscript': {
        'description': (
            'Minimal bootcmd that loads and runs a boot script from SD p1 — '
            'fits the ~52 B safe capacity of a raw/Holden-derived uboot.bin '
            '(unlike sdboot above, which needs ~500 B and only fits a binary '
            'with a real reserved env buffer). Use with --replace-env, since '
            'dropping bootdelay/baudrate is what makes it fit. The real boot '
            'logic (bootargs, fatload zImage, bootz) lives in the script file '
            'itself — see firmware_source/env/sdboot_script.txt — not in this env entry.'
        ),
        'env': {
            'bootcmd': 'fatload mmc 0:1 1000000 s;source 1000000',
        },
    },
}


# ---------------------------------------------------------------------------
# CLI
# ---------------------------------------------------------------------------

def main():
    ap = argparse.ArgumentParser(
        description='Patch compiled-in environment in ARK1680 U-Boot binary',
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog=__doc__,
    )
    ap.add_argument('-i', '--input', required=True,
                    help='Input U-Boot binary')
    ap.add_argument('-o', '--output',
                    help='Output patched binary (default: <input>_patched.bin)')
    ap.add_argument('--dump-env', action='store_true',
                    help='Print compiled-in env block and exit')
    ap.add_argument('--find-nand-offset', action='store_true',
                    help='List ARM MOV instructions that load CONFIG_ENV_OFFSET and exit')
    ap.add_argument('--mode', choices=list(PRESETS.keys()),
                    help='Apply a preset patch profile to the compiled-in env')
    ap.add_argument('--root', default='/dev/mmcblk0p2', metavar='DEVICE',
                    help='Root device for sdboot mode (default: /dev/mmcblk0p2)')
    ap.add_argument('--set', metavar='KEY=VALUE', action='append', dest='setenv',
                    help='Set a compiled-in env variable (repeatable, applied after --mode)')
    ap.add_argument('--replace-env', action='store_true',
                    help=(
                        'Discard the existing compiled-in env entirely, using only the '
                        '--mode/--set values, instead of merging with existing keys. '
                        'Needed to free up space in a tiny safe-capacity binary — e.g. '
                        'dropping bootdelay/baudrate to fit a longer bootcmd.'
                    ))
    ap.add_argument('--patch-nand-offset', action='store_true',
                    help=(
                        'Patch all ARM MOV #0x120000 instructions to MOV #0xFF000000, '
                        'forcing NAND env CRC failure so compiled-in defaults are used'
                    ))
    ap.add_argument('--env-block-size', type=int, default=4096, metavar='BYTES',
                    help='Max bytes after the env offset to scan for parsing and safe '
                         'padding (default: 4096) — not a guarantee that many bytes '
                         'are writable; see measure_env_capacity()')
    ap.add_argument('--dry-run', action='store_true',
                    help='Show changes without writing output file')
    args = ap.parse_args()

    data_ro = Path(args.input).read_bytes()
    data = bytearray(data_ro)

    # Locate compiled-in env block
    env_offset = find_env_block(data_ro)
    if env_offset == -1:
        print("ERROR: compiled-in env block not found (no 'bootcmd=' preceded by null byte)")
        sys.exit(1)
    print(f"Compiled-in env block: 0x{env_offset:08X}")

    # --dump-env
    if args.dump_env:
        env = parse_env(data_ro, env_offset, args.env_block_size)
        print("\nCompiled-in environment:")
        for k, v in env.items():
            print(f"  {k}={v}")
        return

    # Always find candidates (used for --find-nand-offset and --patch-nand-offset)
    candidates = find_nand_offset_candidates(data_ro)

    # --find-nand-offset
    if args.find_nand_offset:
        if not candidates:
            print(f"\nNo ARM MOV #0x{DEFAULT_NAND_ENV_OFFSET:08X} instructions found.")
            print("  (imm12=0x0812 pattern at 4-byte-aligned addresses)")
        else:
            print(f"\nARM MOV #0x{DEFAULT_NAND_ENV_OFFSET:08X} candidates "
                  f"(imm12=0x{_IMM12_VALID:03X}):")
            for c in candidates:
                print(f"  {c['offset']:#010x}: {c['word']:#010x}  "
                      f"MOV r{c['rd']}, #0x{DEFAULT_NAND_ENV_OFFSET:08X}")
            print(f"\nRun --patch-nand-offset to redirect all to #0x{INVALID_NAND_OFFSET:08X}.")
        return

    # Collect env patches
    patches = {}

    if args.mode:
        preset = PRESETS[args.mode]
        print(f"\nMode: {args.mode} — {preset['description']}")
        patches.update(preset['env'])
        if args.mode == 'sdboot' and args.root != '/dev/mmcblk0p2':
            patches['sdbootargs'] = (
                f"setenv bootargs console=ttyS0,115200n8 mem=180M "
                f"root={args.root} rootfstype=ext4 rootwait rw"
            )

    if args.setenv:
        for item in args.setenv:
            if '=' not in item:
                print(f"ERROR: --set requires KEY=VALUE, got: {item!r}")
                sys.exit(1)
            k, v = item.split('=', 1)
            patches[k] = v

    if not patches and not args.patch_nand_offset:
        print("\nNothing to patch. Use --mode, --set, or --patch-nand-offset.")
        ap.print_help()
        sys.exit(1)

    # Show and apply env patches
    if patches:
        orig = parse_env(data_ro, env_offset, args.env_block_size)
        print("\nEnv patches:")
        for k, v in patches.items():
            old = orig.get(k, '<not present>')
            print(f"  {k}:")
            print(f"    before: {old}")
            print(f"    after:  {v}")
        if args.replace_env:
            removed = [k for k in orig if k not in patches]
            if removed:
                print("\n  Keys removed (--replace-env):")
                for k in removed:
                    print(f"    {k}={orig[k]}")
        if not args.dry_run:
            if not patch_env_block(data, env_offset, patches, args.env_block_size,
                                   replace=args.replace_env):
                sys.exit(1)

    # Show and apply NAND offset patch
    if args.patch_nand_offset:
        if not candidates:
            print(f"\nWARNING: no ARM MOV #0x{DEFAULT_NAND_ENV_OFFSET:08X} instructions found.")
            print("  NAND env offset was NOT patched.")
        else:
            print(f"\nNAND offset patch — redirecting "
                  f"#0x{DEFAULT_NAND_ENV_OFFSET:08X} → #0x{INVALID_NAND_OFFSET:08X}:")
            for c in candidates:
                new_w = (c['word'] & ~0xFFF) | _IMM12_INVALID
                print(f"  {c['offset']:#010x}: {c['word']:#010x} → {new_w:#010x}  "
                      f"(MOV r{c['rd']}, #0x{DEFAULT_NAND_ENV_OFFSET:08X} "
                      f"→ MOV r{c['rd']}, #0x{INVALID_NAND_OFFSET:08X})")
            print("  NAND env CRC will fail; U-Boot falls back to compiled-in defaults.")
            if not args.dry_run:
                patch_nand_offset(data, candidates)

    # Patch U-Boot header banner
    tag_name = "ubootconsole" if (args.mode == 'sdscript' or not args.mode) else args.mode
    new_banner = patch_uboot_banner(data, tag=tag_name)
    if new_banner:
        print(f"\nHeader banner patch: updated version string to '{new_banner}'")

    # Write output
    out_path = args.output or (Path(args.input).stem + '_patched.bin')
    if args.dry_run:
        print(f"\n[dry-run] would write {len(data):,} bytes to {out_path}")
    else:
        Path(out_path).write_bytes(bytes(data))
        print(f"\nWrote {len(data):,} bytes to {out_path}")
        print(f"Place as UBOOT.BIN on SD p1 FAT32 for Stepldr to load.")


if __name__ == '__main__':
    main()
