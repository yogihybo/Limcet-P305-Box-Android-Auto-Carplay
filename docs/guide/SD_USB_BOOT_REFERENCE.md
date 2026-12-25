# Booting Stock Kernel from SD Card or USB — Reference

Background doc for [Device Guide §6.0 Booting Stock Kernel from SD Card or USB](DEVICE_GUIDE.md#60-booting-stock-kernel-from-sd-card-or-usb-non-destructive).

**Status:** Reference — full command sequences and file layouts behind §6.0's summary table. All
three methods below are hardware-confirmed for kernel loading; see the table in Device Guide §6.0 for
the current per-method status. 

> **The scripts named here (`build_bootable_sdcard.sh`, `patch_uboot_env.py`) were removed in December 2026.** To run
> the factory interface from a card or stick, use `stock/build_factory_image.sh`. See
> [`stock/README.md`](../../stock/README.md).

## SD card layout

| Partition | Filesystem | Contents |
|-----------|-----------|---------|
| p1 | FAT32 | `zImage`, plus `UBOOT.BIN` if using [Self-contained SD auto-boot](#self-contained-sd-auto-boot-env-relocation--hybrid-boot) |
| p2 | ext4 | rootfs (`/`), plus `/nanddata/` — see below |
| p3 | ext4 | userdata (`/data`) |

## ext4 filesystem constraints (3.4 kernel / U-Boot 2012.10)

The target's ext4 drivers (Linux 3.4.0, U-Boot 2012.10) predate two features modern `mkfs.ext4` (e2fsprogs ≥ 1.43, ~2016) enables by default — `64bit` and `metadata_csum` — and will refuse to mount or read a partition formatted with either left on.

**Fix — format the Linux partitions with those two features stripped:**

```sh
mkfs.ext4 -O ^64bit,^metadata_csum -L rootfs   /dev/sdX2
mkfs.ext4 -O ^64bit,^metadata_csum -L userdata /dev/sdX3
```

`stock/build_bootable_sdcard.sh` applies this automatically (both at format time and in
the on-device factory-reset reformat). To audit an existing card or image, check
the superblock with `dumpe2fs -h /dev/sdX2 | grep 'Filesystem features'` — neither
`64bit` nor `metadata_csum` should be listed.

## Manual SD Card Boot

Manually booting from an SD card is possible but limited: the stock 3.4 kernel doesn't have the MMC drivers compiled in (they're external modules only), so a filesystem can't be mounted from MMC during early boot, and initramfs support is also disabled. Booting the kernel itself from the SD FAT partition works fine — it's the rootfs that can't load from MMC.

At the `ark#` prompt, with an SD card containing `zImage` on a FAT32 partition (p1) and an ext4 rootfs on a second partition (p2) — formatted without `64bit`/`metadata_csum`, see above:

```
setenv bootargs console=ttyS0,115200n8 console=tty0 mem=180M root=/dev/mmcblk0p2 rootfstype=ext4 rootwait rw
fatload mmc ${mmcdev}:1 ${loadaddr} ${bootfile}
bootz ${loadaddr}
```

`${mmcdev}`, `${loadaddr}`, and `${bootfile}` are already defined in the device's real NAND env (`mmcdev=1`, `loadaddr=0x1000000`, `bootfile=zImage` — see `firmware_source/env/uboot-env.txt`), so nothing needs to be `setenv`'d for those. This has to be re-typed every boot — it isn't saved to NAND env (no `saveenv` is run), so the stock boot behavior is unaffected.

## Self-contained SD auto-boot (env relocation & hybrid boot)

**Confirmed working end-to-end on real hardware.** See [`docs/reference/UBOOT_REVERSE_ENGINEERING.md`](../reference/UBOOT_REVERSE_ENGINEERING.md) §10 for the full RE writeup.

Auto-boots from SD with **zero NAND writes of any kind**, preserving stock NAND fallback if the SD card is removed. The technique relocates the stock `uboot.bin`'s tiny (~52-byte) compiled-in env into free image space, so custom boot commands fit without any NAND writes — all bootloader modifications live safely on the SD card.

Generated via guided interactive tool:

```bash
python3 build_tools/patch_uboot_env.py
```

The interactive menu features:
- Single-keypress default path acceptance (`firmware_source/mtd1-mtd2_uboot/uboot.bin`)
- Preset selection: Hybrid Boot (`hybrid`), Drop to Console Prompt (`ubootconsole`), or Pure SD Boot (`sdboot`)
- Pre-flight confirmation box reviewing all parameters prior to patching
- Header banner version string patching (`U-Boot 2012.10 (hybrid YYYY-MM-DD HH:MM:SS)`)
- Automatic copying of stock kernel (`zImage`) to `image/boot/zImage_stock`

**SD card contents for Hybrid Boot:**

| Source file | Filename required on SD card | Partition | Notes |
|-------------|-------------------------------|-----------|-------|
| `image/boot/uboot_hybrid.bin` | `uboot_hybrid.bin` (or `UBOOT.BIN`) | p1 (FAT32) | Patched U-Boot (relocated env + NAND CRC invalidation) |
| `firmware_source/mtd5_kernel/zImage` | `zImage_stock` | p1 (FAT32) | Stock 3.4 kernel loaded by hybrid U-Boot |
| NAND partition 6 | — | NAND MTD 6 (`ubi0:rootfs`) | Stock NAND rootfs mounted by hybrid U-Boot |
| rootfs tree | — (copied as the partition's directory contents, not a single file) | p2 (ext4) |

## `/data` mount on SD boot

The rootfs `rcS` copy on p2 is patched to try SD userdata first, falling back to the original NAND paths so the same rootfs image still boots correctly from NAND:

1. Try `mount -t ext4 /dev/mmcblk0p3 /data` (SD userdata)
2. Fall back to NAND UBIFS (`ubiattach` mtd7), then NAND yaffs2, matching the original stock `rcS` logic
3. `factory_reset=1` reformats whichever `/data` is currently active (SD ext4 or NAND UBI) and clears the flag

## Runtime NAND partition data (`/nanddata/`)

Four MTD partitions (bootlogo, bootanimation, reversingtrack, Unicode) are read by the running app via `/dev/mtdN` character devices but are not part of the rootfs or userdata images. Access to them is plain `open()`/`read()`, not MTD ioctls, so a regular file works as a transparent replacement for the character device.

`stock/build_bootable_sdcard.sh` copies these into `/nanddata/` on p2 when the "Redirect bootlogo/bootanimation/etc to SD" build option is on (default; `--no-mtd-redirect` or toggling it off in the menu leaves `/dev/mtdN` reading whatever's already in NAND instead, and skips populating `/nanddata/` entirely):

| MTD | Partition | Source file | Status |
|-----|-----------|--------------|--------|
| 8 | bootlogo | `mtd8_bootlogo/bootlogo` | Dumped (31 KB used of 512 KB) |
| 9 | bootanimation | `mtd9_bootanimation/bootanimation` | Placeholder — erased during Holden flash, no dump yet |
| 10 | reversingtrack | `mtd10_reversingtrack/reversingtrack` | Dumped (1.2 MB, RSTK format — see [`docs/reference/PARTITION_LAYOUT.md`](../reference/PARTITION_LAYOUT.md)) |
| 11 | Unicode | `mtd11_unicode/unicode` | Placeholder — no dump yet |

The patched `rcS` replaces each `/dev/mtdN` node unconditionally after `mdev -s`:

```sh
for mtdmap in "8:bootlogo" "9:bootanimation" "10:reversingtrack" "11:unicode"; do
    num="${mtdmap%%:*}"; name="${mtdmap##*:}"
    rm -f /dev/mtd${num}
    ln -sf /nanddata/${name} /dev/mtd${num}
done
```

To replace a placeholder once a real dump is obtained (via serial console: `dd if=/dev/mtd9 of=/tmp/bootanimation`), drop the file into the matching `mtd*_*/` folder under `firmware_source/` and rebuild the image. The `reversingtrack` partition's own binary format (RSTK) is documented in [`docs/reference/PARTITION_LAYOUT.md`](../reference/PARTITION_LAYOUT.md).

## USB boot

`usb start`/`fatload usb` use U-Boot's own USB stack, unrelated to what the Linux kernel it then
boots supports — **unverified on Limcet P306 hardware** whether the host controller and GPIO
assignments even work at the U-Boot level on this unit; confirm with `usb start` before relying on
this for kernel loading.

The `root=/dev/sda2` bootarg below **will not work** on the stock 3.4 kernel — see Device Guide §6.0:
the USB host controller driver (`musb_hdrc.ko`/`ark1680_musb.ko`) is a loadable module the rootfs's
own `/etc/all.sh` inserts *after* a rootfs is already mounted, so the kernel has no way to see a
USB stick at the point it needs to mount root. This command sequence is kept here only as the
literal U-Boot syntax for loading the kernel image itself from USB (which does work); don't expect
the rootfs mount to succeed.

At the U-Boot prompt:

```
usb start
fatload usb 0:1 0x1000000 zImage
setenv bootargs "console=ttyS0,115200n8 console=tty0 mem=180M root=/dev/sda2 rootfstype=ext4 rootwait rw"
bootz 0x1000000
```

**USB drive layout:**

| Partition | Filesystem | Contents |
|-----------|-----------|---------|
| p1 | FAT32 | `zImage` |
| p2 | ext4 | rootfs |

The kernel sees the USB drive as `/dev/sda`. The ARK1668 uses MUSB (not EHCI) — USB 2.0 drives work; USB 3.0 drives that require USB 3.0 speeds will not enumerate.
