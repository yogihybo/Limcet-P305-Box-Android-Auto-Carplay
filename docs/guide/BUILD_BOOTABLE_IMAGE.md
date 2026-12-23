# Building a Bootable SD Card or USB Drive Image — Reference

Background doc for [Device Guide §8.0 Building a Bootable SD Card or USB Drive](DEVICE_GUIDE.md#80-building-a-bootable-sd-card-or-usb-drive).

**Status:** Reference — full menu layout, CLI-flag reference, and image contents behind §8.0's
summary.

## What `stock/build_bootable_sdcard.sh` does

Assembles the full bootable image (or writes directly to a block device): patches its own
auto-detected U-Boot source via `build_tools/patch_uboot.py`, partitions and formats p1/p2/p3,
syncs the rootfs and userdata trees, patches `rcS` on the p2 copy only (the source tree is never
modified), and populates `/nanddata/` (see [`docs/guide/SD_USB_BOOT_REFERENCE.md`](SD_USB_BOOT_REFERENCE.md)
for what that is). Output lands in `image/boot/` (gitignored).

> **U-Boot patching here is the same env-relocation technique described in
> [`docs/guide/SD_USB_BOOT_REFERENCE.md`](SD_USB_BOOT_REFERENCE.md)** — the "Patch U-Boot for SD
> boot" toggle below uses that method (safe on a raw/Holden-derived `uboot.bin`, avoiding the
> 52-byte compiled-in space limitation). If it doesn't work on your unit, toggle U-Boot patching
> off (or pass `--uboot PATH`) and rely on manual SD/USB boot instead (§6.0).

It uses the same interactive menu as `stock/build_update.sh` — arrow keys move the highlighted row,
Space/Enter toggles it, `a`/`n` select/deselect all, `g` builds, `q` quits:

```bash
sudo bash stock/build_bootable_sdcard.sh
```

```
  ARK1680 Limcet P306 — Bootable SD Card Builder
  ────────────────────────────────────────────────────────
  BUILD OPTIONS
  ▶ [X]  Patch U-Boot for SD boot
    [X]  Patch NAND env offset redirect
    [X]  Include userdata (p3)
    [X]  Redirect bootlogo/bootanimation/etc to SD

  SD IMAGE CONTENTS  → image/boot/sd_boot.img
       Part Item                   File             Status
       p1   U-Boot                 uboot.bin        found
       p1   Kernel                 zImage           found
       p2   Rootfs                 rootfs           found
       p3   Userdata               userdata         found
  ────────────────────────────────────────────────────────
```

U-Boot, Kernel, and Rootfs aren't independently toggleable — they're required for a bootable
image, and the build refuses to proceed if any is missing. Only the four **BUILD OPTIONS** are
selectable; Userdata's inclusion follows the "Include userdata (p3)" toggle above.

"Redirect bootlogo/bootanimation/etc to SD" controls the `/nanddata/` symlink patch: on (default)
symlinks mtd8–11 to files on the SD card, off leaves `/dev/mtd8`–`/dev/mtd11` reading whatever's
already in NAND — useful when testing a change without needing real dumps of those partitions.

## CLI flags

Paths and sizes stay CLI-flag-only (the menu doesn't do free-text editing):

| Flag | Effect |
|------|--------|
| `--image PATH` / `--device PATH` | Output target — `PATH` an image file (default `image/boot/sd_boot.img`) or a raw block device to write directly (SD card *or* USB drive — same image format works on either, see below) |
| `--size MB` | Image size when building to a file (default 512) |
| `--uboot PATH` | Use a prebuilt `UBOOT.BIN` as-is, skip patching |
| `--uboot-src` / `--kernel` / `--rootfs-dir` / `--userdata-dir` | Override auto-detected source paths |
| `--root DEVICE` | Root device baked into the generated boot script's `bootargs` (default `/dev/mmcblk0p2`) |
| `--no-mtd-redirect` | Equivalent to toggling the fourth menu option off |
| `--non-interactive` | Skip the menu, use flags/autodetected values as-is — needed for `--device` |
| `--dry-run` | Preview without writing anything |
| `--new-uboot` (default on) / `--no-new-uboot` | Use the freshly compiled `ark1668_limcet_p305` U-Boot instead of stock (§7.0) |
| `--new-kernel` (default on) / `--no-new-kernel` | Use the freshly compiled Limcet P305 kernel instead of the stock 3.4 kernel |
| `--stock-uboot PATH` / `--no-stock-uboot` | Copy a stock U-Boot binary to `p1/stock_uboot.bin` for `bootstock`. Defaults to the dump already in this repo (`firmware_dumps/Prado firmware dump/mtd1-mtd2_uboot/extracted/uboot.bin`) |
| `--bootlogo PATH` | Raw 800×480×32bpp framebuffer (see `build_tools/convert_bootlogo.py`) copied to `p1/bootlogo.raw` for the compiled U-Boot's boot logo |

Run with `--help` for the full list.

## SD card vs. USB drive

The script's name and default menu labels say "SD," but the image it produces is media-agnostic —
`dd`'d (or `--device`-written) to either an SD card or a USB drive, the resulting `UBOOT.BIN` and
partition layout work the same way on both. `bootusb` (§7.0's custom U-Boot command) specifically
expects this same layout on a USB stick. To write manually:

```sh
sudo dd if=image/boot/sd_boot.img of=/dev/sdX bs=4M status=progress && sync
```

(Windows: write the image with Etcher or Raspberry Pi Imager.) Confirm the target device (`/dev/sdX`)
carefully before running `dd` — it overwrites the entire device with no confirmation prompt.

Diagnostic tools are no longer a build-time install step — they ship as part of
`stock/firmware_overlay/prado/usr/bin/` (see that directory's `README.md`), unconditionally present on
every build. To skip one, delete it from `stock/firmware_overlay/prado/usr/bin/` directly.

## Requirements

`parted`, `mkfs.fat` (dosfstools), `mkfs.ext4` (e2fsprogs), `losetup` (util-linux), `rsync`,
`python3` — checked at startup, same as `stock/build_update.sh`'s requirements check (plus `mtd-utils`
if also building rootfs/userdata images via the [Build & Flash Tool](DEVICE_GUIDE.md#110-build--flash-tool)).

`mtd-utils`, `u-boot-tools`, `parted`, `dosfstools`, `e2fsprogs`, and `util-linux` all install
their binaries to `/usr/sbin` or `/sbin`, which isn't always on `$PATH` for non-root shells (WSL,
non-login shells). `stock/build_bootable_sdcard.sh`, `stock/build_update.sh`, `stock/build_rootfs.sh`, and
`stock/build_userdata.sh` all add `/usr/sbin:/sbin` to `$PATH` themselves, so this should be
transparent — but if you see "not found" for a tool `dpkg -l` shows as installed, check
`which mkfs.ubifs` / `which ubinize` / `which mkenvimage` / `which parted` / `which mkfs.fat` /
`which mkfs.ext4` / `which losetup` for the actual path.

## Env vars

All of `kernelfile`, `dtbfile`, `mmcroot`, `bootargs_common`, `stockubootfile`, `machid` are
U-Boot env vars with compiled-in defaults (see [§7.0's boot commands table](DEVICE_GUIDE.md#70-custom-u-boot-and-kernel))
— editable via `setenv` at the prompt or by dropping a `uEnv.txt` on the SD card's p1, without
recompiling U-Boot or rerunning the build script.

**Background:** [`docs/archive/HANDOFF_nand_ecc_uboot_vs_kernel.md`](../archive/HANDOFF_nand_ecc_uboot_vs_kernel.md)
(NAND ECC root cause), [`docs/reference/UBOOT_REVERSE_ENGINEERING.md`](../reference/UBOOT_REVERSE_ENGINEERING.md),
and [`docs/guide/UBOOT_BUILD_GUIDE.md`](UBOOT_BUILD_GUIDE.md) (build from source).
