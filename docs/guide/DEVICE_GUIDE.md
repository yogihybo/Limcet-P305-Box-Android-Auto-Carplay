# Device guide

Working with the Limcet P305/P306 hardware and its **stock** firmware: hardware
reference, serial console, boot sequence, NAND, and the ways to update it. To run
the replacement UI, start with [INSTALL.md](INSTALL.md) instead.

## Choose Your Path

Four independent ways to reach the device, from lowest to highest risk/commitment. Pick the branch that matches what you're trying to do — you don't need to follow the whole chart, and the first three don't touch NAND at all. Notably, running the **full custom stack — new U-Boot, new 4.19.192 kernel, optionally the new UI** — is itself a zero-NAND-write option: it boots entirely from a USB stick or SD card (§7.0), the same way as booting stock unmodified.

```mermaid
flowchart TD
    Start(["Stock Limcet P306 device"]) --> Q1{"What do you need?"}

    Q1 -->|"Recovery / monitoring,<br/>interrupt boot"| Serial["Solder to serial header -- §2.0"]
    Q1 -->|"Root shell, no soldering,<br/>keep stock firmware"| Telnet["USB Telnet Payload -- §3.0<br/>stock/payloads/msn_autocopy"]
    Q1 -->|"Run stock OR the full custom firmware,<br/>zero NAND writes"| SDBoot["Boot from SD/USB -- §6.0 / §7.0<br/>reverts to stock if card removed"]
    Q1 -->|"Commit to new firmware<br/>permanently"| Flash["Flash via SD Update Package -- §11.0 / §10.0<br/>permanently alters NAND"]

    Serial --> USBAdapter["Connect serial to USB adapter<br/>(read-only once Linux boots)"]
    USBAdapter --> Diagnose(["Diagnose / recover a bricked unit,<br/>or drop to U-Boot prompt"])
    Telnet --> Connect["Join carplay_wifi AP,<br/>telnet device-ip 23"]
    Connect --> Poke(["Root shell -- poke around on stock firmware<br/>tools/* diagnostics over carplay_wifi"])

    SDBoot --> Q2{"Which firmware on the card?"}
    Q2 -->|"Stock U-Boot 2012.10, patched for SD"| StockPath["Stock kernel + stock Qt UI"]
    Q2 -->|"Custom U-Boot 2018.07,<br/>boots stock kernel directly from NAND (bootnand)"| StockPath
    Q2 -->|"Custom U-Boot 2018.07 + new kernel,<br/>booted from a USB stick (bootusb) -- §7.0"| NewKernel["New Linux 6.18 kernel<br/>+ reconstructed rootfs"]

    Flash --> Recon["Reconstructed Limcet P306 firmware on NAND<br/>stock-generation kernel, SSH + WiFi AP built in -- §12.0"]

    NewKernel --> Q3{"Which UI?"}
    Q3 -->|"Keep it"| StockUI["Stock Qt 4.7.4 UI"]
    Q3 -->|"Replace it"| CustomUI["custom_ui/ -- LVGL replacement UI<br/>see custom_ui/README.md"]

    classDef lowrisk fill:#d4edda,stroke:#28a745,color:#155724
    classDef medrisk fill:#fff3cd,stroke:#e0a800,color:#856404
    classDef highrisk fill:#f8d7da,stroke:#dc3545,color:#721c24
    class Serial,USBAdapter,SDBoot,Diagnose,StockPath,StockUI,NewKernel,CustomUI lowrisk
    class Telnet,Connect,Poke medrisk
    class Flash,Recon highrisk
```

**Legend:** 🟢 no NAND writes, reversible · 🟡 stock firmware modified via USB payload · 🔴 permanently alters NAND.

## Table of Contents

- [Choose Your Path](#choose-your-path)
- [1.0 Hardware](#10-hardware)
- [2.0 Serial Console (recovery / monitoring)](#20-serial-console-recovery--monitoring)
- [3.0 USB Auto-Update (`stock/payloads/msn_autocopy`)](#30-usb-auto-update-stockpayloadsmsn_autocopy)
- [4.0 Boot Sequence (stock NAND)](#40-boot-sequence-stock-nand)
- [5.0 U-Boot Prompt](#50-u-boot-prompt)
- [6.0 Booting Stock Kernel from SD Card or USB (non-destructive)](#60-booting-stock-kernel-from-sd-card-or-usb-non-destructive)
- [7.0 Custom U-Boot and Kernel](#70-custom-u-boot-and-kernel)
- [8.0 Building a Bootable SD Card or USB Drive](#80-building-a-bootable-sd-card-or-usb-drive)
- [9.0 NAND Partition Layout](#90-nand-partition-layout)
- [10.0 Update Mechanisms](#100-update-mechanisms)
- [11.0 Build & Flash Tool](#110-build--flash-tool)
- [12.0 Device Access](#120-device-access)
  - [WiFi Access Point](#wifi-access-point)
  - [SSH Access](#ssh-access)
  - [USB Networking](#usb-networking)
  - [12.1 Diagnostic & On-Device Utility Tools](#121-diagnostic--on-device-utility-tools)

## 1.0 Hardware

What's on the board, how it's wired, and what the stock software consists of is in the
[technical reference](../TECHNICAL.md). For the jobs in this guide you need:

- **Serial console:** the header near the SD slot ([section 2.0](#20-serial-console-recovery--monitoring)).
- **microSD card slot:** the box starts from the card if it finds a valid `UBOOT.BIN`.
- **External USB port:** USB sticks, phones and wired networking.
- **Internal flash:** 128 MB. Nothing here writes to it unless it says so.

## 2.0 Serial Console (recovery / monitoring)

**You rarely need this.** To install or use `custom_ui`, see [INSTALL.md](INSTALL.md), and use SSH for
logs. The console is for U-Boot and kernel work, or a box that won't start at all.

Connect via the UART header near the SD card slot (see the photos in `hardware/`). Serial settings: **115200 8N1**.
For a shell in our Linux, type `console` and press Enter. What you type isn't shown until then.

Colours of the attached wires and corresponding pin:
| Pin | Color |
|-----|--------|
| TX | Yellow |
| RX | Blue |
| GND | Black |

A generic USB-serial adapter (e.g. PL2303) or Raspberry Pi GPIO UART can be used to read the serial lines. A header or wiring can be soldered to the used pins on the board. The solder mask may need scraping to expose the metal for solder to adhere.

In stock configuration, both U-Boot and the Linux kernel write their output to this serial line (boot log, `dmesg`, kernel messages), but keystroke input only works at the U-Boot prompt — once Linux has booted, the line is receive-only, since the stock rootfs doesn't run a console on it. For an interactive shell instead, see the [USB Auto-Update telnet payload](#30-usb-auto-update-stockpayloadsmsn_autocopy), which enables telnet over the existing WiFi AP.

**Connecting via USB-serial adapter (Windows / PuTTY):**

1. Plug in the USB-serial adapter (e.g. PL2303) and note its COM port from Device Manager (Ports (COM & LPT)) — install the adapter's driver first if it doesn't show up.
2. Open PuTTY, set **Connection type** to `Serial`.
3. **Serial line**: the COM port from step 1 (e.g. `COM5`).
4. **Speed**: `115200`.
5. Under Connection → Serial, confirm **Data bits** `8`, **Stop bits** `1`, **Parity** `None`, **Flow control** `None`.
6. Click **Open**.

**Connecting via Raspberry Pi:**
```
minicom -D /dev/ttyS0 -b 115200
```
or 

```
picocom -D /dev/ttyS0 -b 115200
```

### U-Boot Console

To interrupt U-Boot and drop to the prompt: hold the spacebar continuously from the moment power is applied, until you see the `ark#` prompt.

`bootdelay=9` is read from the NAND env and printed in the message, but there is no countdown or sleep — the `%2d` is cosmetic. After the printf, there is one `tstc()` poll and then Linux boots immediately. You must already be holding space when that poll fires.

The U-Boot console lets you dump firmware, read env config, or manually load a different kernel.

### Kernel Console

Once U-Boot hands off, the same serial UART carries the Linux kernel's boot log and `dmesg` output — enabled via the `console=ttyS0,115200n8` kernel bootarg (see [Boot Sequence](#40-boot-sequence-stock-nand) below). This is receive-only, as noted above: there is no login shell or interactive input on this console once Linux is running. It's still the fastest way to see what's happening early in boot — e.g. checking which WiFi driver bound to `wlan0` (see [WiFi module detection](#wifi-module-detection)) or diagnosing a hang before userspace and SSH come up.

The same serial console stays active during SD/USB boot, and can be made interactive if the rootfs is modified accordingly. A framebuffer console on the LCD (via `console=tty0`) was attempted but never produced visible output.

## 3.0 USB Auto-Update (`stock/payloads/msn_autocopy`)

`MsnCoreApp` (the main head-unit application) has a built-in, **unauthenticated** file-drop mechanism —
almost certainly meant for factory/dealer servicing (patch the device without a full firmware reflash).
No password, PIN, or confirmation dialog gates it — just physically inserting the media.

| | |
|---|---|
| **Copies from** | `stock/payloads/msn_autocopy/` at the root of the inserted USB drive or SD card |
| **Copies to** | `/` — the live root filesystem (the `rootfs` UBIFS partition, see [§9.0 NAND Partition Layout](#90-nand-partition-layout)), remounted read-write for the operation |
| **Trigger** | Automatic, on normal disk auto-mount — no button press, no menu, no confirmation prompt |
| **Runs as** | root (the whole userspace already runs as root on this device) |

**Practical use:** put a folder named `stock/payloads/msn_autocopy` at the root of a USB drive or SD card, with any
files inside it laid out exactly as they should land under `/` (e.g. `stock/payloads/msn_autocopy/usr/bin/whatever`
lands at `/usr/bin/whatever`), insert it, and the device copies them in on its own the moment it
auto-mounts the media. No SSH, no serial console, no U-Boot interrupt needed.

**Ready-to-use payload:** [`stock/payloads/msn_autocopy/`](../../stock/payloads/msn_autocopy/) contains a pre-built `stock/payloads/msn_autocopy/etc/rc.d/rcS`
— stock's own dumped `rcS` with `busybox telnetd -l /bin/sh` (already compiled into stock's busybox,
no binary transplant needed) added as a passwordless root telnet listener on port 23. **Confirmed
working on real hardware, 2026-07-13.** Copy the folder to the root of a FAT32 USB drive/SD card,
insert into the head unit, reboot, then `telnet <device-ip> 23` over the `carplay_wifi` AP for an
immediate root shell — no login prompt. See [`stock/payloads/msn_autocopy/README.md`](../../stock/payloads/msn_autocopy/README.md) for
full deployment steps, the debugging history (why the first attempt silently failed —
`/dev/pts` wasn't mounted), and the diagnostic-log-to-USB fallback for retrieving logs without a
working shell.

**Background:** for the full disassembly trace of `DiskDeviceWatcher::mountDiskPartition()` and how it was found, see [`docs/reference/UI_AND_APP_ANALYSIS.md`](../reference/UI_AND_APP_ANALYSIS.md); for this project's broader credential/access-path review, see [`docs/reference/SECURITY_REVIEW.md`](../reference/SECURITY_REVIEW.md).

## 4.0 Boot Sequence (stock NAND)

This is the default factory boot sequence:
1. **S-Loader (Nboot / Stepldr)** — executes from ROM; checks the SD card FAT32 partition (p1) for a `UBOOT.BIN` file and loads that in preference if present, otherwise loads U-Boot from NAND `0x020000` (see [Booting from SD Card or USB](#60-booting-stock-kernel-from-sd-card-or-usb-non-destructive))
2. **U-Boot** — initialises hardware; loads NAND env from `0x120000` (CRC valid — `bootdelay=9`, `bootcmd=run nandboot`, `nandboot`, `setbootargs` etc. all active)
3. **SD update check** — inspects the SD card FAT32 partition for `UpConfig`; if present, runs `arkupdate` to flash partitions listed in the `update` script
4. **Single keypress poll** — prints `Press space key to stop autoboot:  9`, then one `tstc()` check with no delay; if spacebar already held, drops to `ark#` interactive shell; otherwise boots immediately
5. **`runs nandboot`** — executes `nandboot` from NAND env: `run setbootargs; bootnand`
   - `setbootargs` → `setenv bootargs console=ttyS0,115200n8 mem=180M ubi.mtd=6 root=ubi0:rootfs rootfstype=ubifs rootwait ro`
   - `bootnand` → custom compiled-in command: `nand read 0x1000000 <kernel_offset> <kernel_size>; bootz 0x1000000`
6. **Linux 3.4.0** hands off to kernel and starts Linux loading process.

**Background:** [`docs/reference/UBOOT_REVERSE_ENGINEERING.md`](../reference/UBOOT_REVERSE_ENGINEERING.md) — the stock boot loop's actual disassembly.

## 5.0 U-Boot Prompt

Holding the interrupt key (see [Boot Sequence](#40-boot-sequence-stock-nand) above) drops you into `ark#`, U-Boot's interactive shell.

### Boot commands

Two commands are especially useful — type `help` at the `ark#` prompt for the full list built into this U-Boot:

| Command | Effect |
|---------|--------|
| `run nandboot` | Boots the stock NAND firmware_source/kernel/rootfs — `run setbootargs; bootnand` (default `bootcmd` on stock NAND, see [Boot Sequence](#40-boot-sequence-stock-nand)) |
| `usb start` | Initialises the USB host controller — run this first to confirm USB works before attempting to boot from USB |

The stock U-Boot has a custom boot loop, not a standard countdown — this is why interrupting boot requires holding the spacebar continuously from power-on rather than reacting to a countdown (see background link below for the disassembly).

### Manual partition flash

> [!WARNING]
> **Flashing can permanently disable the box.** Installing `custom_ui` never needs this.
>
> - Never write to the S-Loader partition at `0x000000`. Damage there needs JTAG to repair.
> - Check every offset and size before pressing Enter. There is no undo.
> - `nand scrub` also erases the chip's record of its bad blocks, which can't be recovered.
> - Don't let the power drop while it's writing.

At the `ark#` prompt you can manually flash any partition — this example loads a kernel image from the SD card and writes it to the kernel partition (see [NAND Partition Layout](#90-nand-partition-layout) for the offsets of other partitions):

```
fatload mmc 0 4000000 zImage
nand scrub 0x1a0000 0x400000 0x1a0000 0x400000
nand write 0x4000000 0x1a0000 ${filesize}
```

The built-in update function (§10.0) uses this same manual-flash mechanism to deploy SD update packages to each NAND partition.

**Background:** for the full stock boot-loop disassembly, see [`docs/reference/UBOOT_REVERSE_ENGINEERING.md`](../reference/UBOOT_REVERSE_ENGINEERING.md).

## 6.0 Booting Stock Kernel from SD Card or USB (non-destructive)

U-Boot can always load a kernel image from an SD card or USB stick — it has its own MMC and USB
drivers, independent of what's compiled into the Linux kernel it then boots. **The rootfs is a
different story, and it rules out both media, not just one**: on the stock 3.4 kernel, neither the
MMC controller driver (`ark_dw_mmc.ko`) nor the USB host controller driver (`musb_hdrc.ko`/
`ark1680_musb.ko`) is built into the kernel image — both are loadable modules, `insmod`'d by the
rootfs's own `/etc/all.sh` **after** NAND rootfs is already mounted (confirmed in
`firmware_source/mtd6_rootfs/etc/all.sh`). With no initramfs either, there's no path for the
kernel to see an SD card or a USB stick at the point it needs to mount root — so a root filesystem
can never come from removable media on this kernel, only from NAND (or, as below, from being
avoided entirely). None of the methods below write to NAND, so a bad image just fails to boot
rather than bricking the device (reflashing NAND for every change is also slow, see
[§10.0](#100-update-mechanisms)).

| Method | Auto or manual | Kernel load | Rootfs |
|--------|----------------|--------------|--------|
| Manual SD card boot | Manual — retyped every boot | **Confirmed working** | **Can't work** — MMC controller driver isn't available until after a rootfs is already mounted (see above) |
| Self-contained SD auto-boot (env relocation & hybrid boot) | Automatic | **Confirmed working** | **Confirmed working** — sidesteps the problem entirely by mounting the existing **stock NAND rootfs** (UBI), not a filesystem on the SD card |
| Manual USB boot | Manual — retyped every boot | **Confirmed working** | **Can't work** — same reason as SD: the USB host controller driver isn't available until after a rootfs is already mounted |

**What "env relocation" actually does:** the stock `uboot.bin`'s factory-compiled-in default
environment is only ~73 bytes — too small to fit a full SD auto-boot command (bootargs + fatload +
bootz) in place. `patch_uboot_env.py` (**confirmed working on real hardware**) doesn't grow that
buffer; it writes a longer environment into unused, verified-zero space elsewhere in the same
image, repoints the binary's internal pointer literals that reference the environment, and widens
two hardcoded size constants that would otherwise truncate the import back to 73 bytes on load —
no code injection, just a handful of data patches to an existing binary. Because this only touches
the stock `uboot.bin`'s data, its factory 96-byte ARK header (magic `0x12345678`, checked by
`Stepldr` before accepting *any* U-Boot binary — see [§1.0](#10-hardware)) is never touched and
stays valid automatically. This is different from the ground-up custom build in
[§7.0](#70-custom-u-boot-and-kernel), which compiles a fresh, header-less
binary from source and needs an explicit post-build step (`build_tools/inject_ark_header.py`) to
add a valid header before `Stepldr` will accept it.

The target's 3.4-kernel/2012.10-U-Boot ext4 drivers predate `64bit`/`metadata_csum` (modern
`mkfs.ext4` defaults) and won't mount a partition formatted with either on — building the image
via [§8.0](#80-building-a-bootable-sd-card-or-usb-drive) strips both automatically.

**Background:** full command sequences for all three methods (manual SD/USB `bootz` commands,
the `build_tools/patch_uboot_env.py` env-relocation technique, `/data` mount fallback order, and
the `/nanddata/` MTD-redirect mechanism) live in [`docs/guide/SD_USB_BOOT_REFERENCE.md`](SD_USB_BOOT_REFERENCE.md);
for the env-relocation technique's own RE writeup, ext4 constraint rationale, and `/nanddata/`
MTD-ioctl audit, see [`docs/reference/UBOOT_REVERSE_ENGINEERING.md`](../reference/UBOOT_REVERSE_ENGINEERING.md).

## 7.0 Custom U-Boot and Kernel

Everything in §4.0–§6.0 above describes the stock U-Boot binary, patched or not. Since then, a full custom board port (`ark1668_limcet_p305`, U-Boot 2018.07, compiled from `linux-arkmicro` source rather than patched from the stock binary) has been built up and is now the actively developed path. This section documents its current, confirmed-working state. Full technical/RE detail: [`docs/archive/HANDOFF_nand_ecc_uboot_vs_kernel.md`](../archive/HANDOFF_nand_ecc_uboot_vs_kernel.md), [`docs/reference/UBOOT_REVERSE_ENGINEERING.md`](../reference/UBOOT_REVERSE_ENGINEERING.md), and [`docs/guide/UBOOT_BUILD_GUIDE.md`](UBOOT_BUILD_GUIDE.md).

**Building U-Boot from source:** the custom build replicates the stock binary's functionality and adds extra commands/boot options. It boots the stock kernel directly and reliably — `bootnand` reads the real stock `kernel`/`rootfs` straight from NAND with this fork's own driver, sets the same UBI-rootfs bootargs stock itself uses, and jumps straight to it, no chainload involved (**hardware-confirmed working end-to-end**, see the command table below). `bootstock`/`bootstockusb`/`boothybrid` chainload the real stock U-Boot binary instead, for a separate reason — the NAND partition holding *stock's own U-Boot binary* uses an undocumented raw read path only `Stepldr` can use (see below), not because this custom build is unable to boot the stock kernel itself.

**Boot chain constraints:** the boot sequence is `ROM → Nboot → Stepldr → UBOOT.BIN`. `Stepldr` initializes DDR3, so the custom U-Boot must set `CONFIG_SKIP_LOWLEVEL_INIT` to avoid re-initializing DDR and hanging the system. The stock binary format also requires a proprietary 96-byte header with magic value `0x12345678`; `build_tools/inject_ark_header.py` injects this post-build so `Stepldr` accepts the custom binary.

**Bootlogo:** the original bootlogo used a hardware JPEG decoder (`jpeghw`), which isn't ported to the open-source U-Boot — the custom build instead displays a raw framebuffer (`bootlogo.raw`) via `ark_show_bootlogo()`, loaded from the SD card.

**Build tree:** the [`linux-arkmicro`](https://github.com/yogihybo/linux-arkmicro) repo, `u-boot/` — a separate git repo from this one; see its own history for board-port commits.

| Command | Effect | Status |
|---------|--------|--------|
| `bootmmc` | Kernel+DTB from SD (`kernelfile`/`dtbfile` env vars), rootfs on SD (`mmcroot`, default `/dev/mmcblk0p2`) | **Confirmed working** |
| `bootusb` | Kernel+DTB+rootfs all from USB (`usbroot`, default `/dev/sda2`) — needs a two-partition USB stick, FAT (p1, `zImage`+DTB) + ext4 (p2, rootfs), same layout as the SD card. `rcS`'s userdata mount also follows the actual root device (see [§8.0](#80-building-a-bootable-sd-card-or-usb-drive)), so `/data` lands on `/dev/sda3` too | Kernel-load-from-USB confirmed working; the `root=`/userdata device-following fix is newly built, not yet hardware-tested |
| `boothybrid` | Chainloads `uboot_hybrid.bin` from SD card (`hybridubootfile` env var, default `uboot_hybrid.bin`), which loads custom kernel `zImage_stock` from SD FAT partition 1 and mounts stock NAND rootfs (`ubi0:rootfs`) | **Confirmed working end-to-end** — manual command only, not part of automatic boot (see below) |
| `bootstock` | Chainloads the real stock U-Boot 2012.10 binary from an SD file (`stockubootfile`, default `uboot_stock.bin`), which then boots the stock kernel+rootfs+**full UI** from NAND with its own driver | **Confirmed working end-to-end** — manual command only, not part of automatic boot (see below) |
| `bootstockusb` | Same as `bootstock`, stock U-Boot binary sourced from USB instead of SD — NAND is still where the firmware_source/kernel/rootfs come from either way, USB/SD only supplies the stock U-Boot binary itself for that one handoff | Same code path as `bootstock`, not independently hardware-tested; manual command only |
| `bootnand` | Direct kernel boot from NAND using *this* fork's own NAND driver (`run nandboot`) | **Confirmed working end-to-end** — NAND reads and the kernel-entry hang are both fixed |
| `nandoobcheck <offset-hex>` | Diagnostic: raw OOB dump of a NAND page, bypassing ECC/BBT interpretation | Diagnostic tool, not a boot path |
| `switchecc <0\|1\|2>` | Switch the NAND driver's ECC scheme (0=normal, 1=bootstrap, 2=this chip's real firmware_source/kernel/rootfs/bootloader format) | `switchecc 2` is what fixed `bootnand`'s NAND reads |

**Default (non-interrupted) autoboot order**, unless `uEnv.txt` on the card sets `uenvcmd`: `bootusb` → `bootmmc` → `run nandboot`, gated by a `bootcheck` bootcount limit (default 3 unconfirmed attempts) that skips straight to `nandboot` if exceeded. `boothybrid`/`bootstock`/`bootstockusb` are **not** part of the automatic chain — they remain available as manual commands at the prompt. Import of `uEnv.txt` from the SD card happens first and can override any of this (including `bootcmd` itself) without recompiling. `bootmmc`/`bootusb`/`bootnand` are all hardware-confirmed working; watchdog-arm-before-jump + the bootcount fallback (see [`docs/reference/UBOOT_REVERSE_ENGINEERING.md`](../reference/UBOOT_REVERSE_ENGINEERING.md)) protect the automatic chain against a hung/failed jump.

**Why `bootstock`/`bootstockusb` load the U-Boot *binary* from SD/USB instead of NAND:** the NAND
partition that stores the stock U-Boot binary itself uses a different, undocumented raw read path
(only `Stepldr`, the earlier-stage loader, can read it — confirmed by disassembly) — not even
stock's own U-Boot tooling can read that partition from NAND. This is unrelated to the *kernel*
NAND partition, which is a separate partition with normal ECC and reads fine (that's what
`bootnand` and stock's own kernel boot both rely on). So `bootstock`/`bootstockusb` supply the
U-Boot binary externally (SD/USB file) to work around the unreadable U-Boot partition, and once
that binary is running, it loads the kernel from NAND normally, same as stock always did. Full
NAND ECC root-cause writeup: [`docs/archive/HANDOFF_nand_ecc_uboot_vs_kernel.md`](../archive/HANDOFF_nand_ecc_uboot_vs_kernel.md).

Building a bootable SD card or USB drive image for this custom U-Boot/kernel path (including the
`--new-uboot`/`--new-kernel`/`--stock-uboot`/`--bootlogo` flags specific to it) is covered in
[§8.0](#80-building-a-bootable-sd-card-or-usb-drive).

**Background:** [`docs/archive/HANDOFF_nand_ecc_uboot_vs_kernel.md`](../archive/HANDOFF_nand_ecc_uboot_vs_kernel.md) (NAND ECC root cause), [`docs/reference/UBOOT_REVERSE_ENGINEERING.md`](../reference/UBOOT_REVERSE_ENGINEERING.md), and [`docs/guide/UBOOT_BUILD_GUIDE.md`](UBOOT_BUILD_GUIDE.md) (build from source).

## 8.0 Building a Bootable SD Card or USB Drive

One tool, `stock/build_bootable_sdcard.sh`, builds the image used by both the stock env-relocated
auto-boot path ([§6.0](#60-booting-stock-kernel-from-sd-card-or-usb-non-destructive)) and the
custom U-Boot/kernel path ([§7.0](#70-custom-u-boot-and-kernel)) — despite the script's name, the
image it produces works the same way whether written to an SD card or a USB drive; only the
target device differs.

**Image layout:**

| Partition | Filesystem | Contents |
|-----------|-----------|---------|
| p1 | FAT32 | `zImage` (+ DTB for the custom kernel path) and `UBOOT.BIN` |
| p2 | ext4 | rootfs |
| p3 | ext4 | userdata |

ext4 partitions are formatted without `64bit`/`metadata_csum` automatically (see
[§6.0](#60-booting-stock-kernel-from-sd-card-or-usb-non-destructive) for why that matters on this
target).

Build (recommended path — zero NAND writes, falls back to stock if the card/drive is removed):

```bash
sudo bash stock/build_bootable_sdcard.sh
```

Then write the resulting image to either an SD card or a USB drive:

```sh
sudo dd if=image/boot/sd_boot.img of=/dev/sdX bs=4M status=progress && sync
```

**Background:** full interactive menu, CLI-flag reference (including the custom-board-port flags
`--new-uboot`/`--new-kernel`/`--stock-uboot`/`--bootlogo`), and build requirements:
[`docs/guide/BUILD_BOOTABLE_IMAGE.md`](BUILD_BOOTABLE_IMAGE.md).

## 9.0 NAND Partition Layout

| Partition | Start | Size | Contents |
|-----------|-------|------|----------|
| S-Loader | `0x000000` | 128 KB | Nboot (do NOT update via SD) |
| U-Boot | `0x020000` | 512 KB | 2nd-stage bootloader |
| U-Boot_back | `0x0A0000` | 512 KB | U-Boot backup slot |
| U-Boot-Env | `0x120000` | 256 KB | U-Boot environment variables |
| arkdata | `0x160000` | 256 KB | Display / TvoutType config |
| kernel | `0x1A0000` | 4 MB | Linux 3.4.0 zImage |
| rootfs | `0x5A0000` | 106 MB | Root filesystem (UBIFS/UBI) |
| userdata | `0x6FA0000` | 6 MB | User settings / BT pairs (UBI) |
| bootlogo | `0x75A0000` | 512 KB | Boot splash screen |
| bootanimation | `0x7620000` | 3 MB | Boot animation |
| reversingtrack | `0x7920000` | 3 MB | Reversing-camera guide-line overlay |
| Unicode | `0x7C20000` | 256 KB | Unicode font data |

**Known bad block at 0x5FA0000** — inside the rootfs partition. `nand scrub` handles this automatically.

**Background:** [`docs/reference/PARTITION_LAYOUT.md`](../reference/PARTITION_LAYOUT.md) — same data plus flash commands and the `reversingtrack` RSTK format.

## 10.0 Update Mechanisms

On power-on, U-Boot checks for a FAT32 SD card. If a file named `UpConfig` is present in the SD root, U-Boot runs `arkupdate`, which reads the `update` script and flashes each listed NAND partition in sequence, then reboots — remove the SD card afterward so it doesn't re-flash. See [§9.0 NAND Partition Layout](#90-nand-partition-layout) for offsets/sizes.

**Quick start:** build `rootfs.img`/`userdata.img` (`stock/build_rootfs.sh`/`stock/build_userdata.sh`), use `stock/build_update.sh` (§11.0) to select partitions and generate the SD package, copy `firmware_source/sd_update_template/output/` to a FAT32 SD card (max 32 GB), then power-cycle the head unit with the card inserted and wait for the automatic reboot before removing it.

> [!WARNING]
> Never flash S-Loader (Nboot) via SD — corruption bricks the board and needs JTAG to recover. userdata flash erases all paired BT devices/call history/settings (recreated on first boot); rootfs flash replaces the entire filesystem (a known bad block is handled automatically).

**Background:** the `update` script's keyword list, why `uboot-env`/`unicode` aren't independently flashable, and full safety notes: [`docs/guide/UPDATE_MECHANISMS.md`](UPDATE_MECHANISMS.md).

## 11.0 Build & Flash Tool

> [!WARNING]
> This process permanently changes the box's internal flash.

`stock/build_update.sh` is an interactive terminal tool that combines building firmware images and generating a NAND flash update package staged on an SD card into a single workflow. This flashes internal NAND — it is **not** the non-destructive SD-boot image described in [§6.0](#60-booting-stock-kernel-from-sd-card-or-usb-non-destructive) (that's `stock/build_bootable_sdcard.sh`). Run it under Linux or WSL:

```bash
bash stock/build_update.sh
```

An arrow-key menu selects which images to build (rootfs, userdata, U-Boot env) and which NAND partitions to include in the generated SD update package; rootfs and userdata are selected by default, early-boot partitions (kernel, U-Boot, arkdata) default to off to avoid accidental reflash. Output lands in `firmware_source/sd_update_template/output/` — copy to a FAT32 SD card to flash. Requires `mtd-utils` and `u-boot-tools` (`sudo apt install mtd-utils u-boot-tools`).

**Background:** full menu layout, the standalone `stock/build_rootfs.sh`/`stock/build_userdata.sh` scripts, and dependency/`$PATH` detail: [`docs/guide/BUILD_FLASH_TOOL.md`](BUILD_FLASH_TOOL.md).

## 12.0 Device Access

### WiFi Access Point

A WPA2 access point starts automatically on boot via `/etc/wifi_ap.sh`, providing network access for SSH without needing a physical connection.

> **Note:** joining `carplay_wifi` only gets you an IP address on `192.168.43.0/24` — the AP itself doesn't expose any open ports. It's only useful for reaching SSH once the [SSH](#ssh-access)-patched reconstructed rootfs is the one actually running on the device; on stock/Holden firmware (or before flashing) there's nothing listening at `192.168.43.1`.

| Item | Value |
|------|-------|
| SSID | `carplay_wifi` |
| Password | `88888888` |
| AP IP | `192.168.43.1` |
| DHCP range | `192.168.43.20 – 192.168.43.254` |
| Config | `/etc/hostapd/hostapd.conf`, `/etc/udhcpd.conf` |

**To connect:**

```sh
# Connect to carplay_wifi (WPA2, password: 88888888)
ssh root@192.168.43.1
```

#### WiFi module detection

Five Realtek drivers are bundled in `/lib/modules/3.4.0/`. At early boot, `wifi_ap.sh` probes them in order until one loads successfully:

| Priority | Module | Chip | Interface |
|----------|--------|------|-----------|
| 1 | `wlan_rtl8821cs.ko` | RTL8821CS | SDIO |
| 2 | `wlan_rtl8822cs.ko` | RTL8822CS | SDIO |
| 3 | `wlan_rtl8189fs.ko` | RTL8189FS | SDIO |
| 4 | `wlan_rtl8821cu.ko` | RTL8821CU | USB |
| 5 | `wlan_rtl8811cu.ko` | RTL8811CU | USB — **the confirmed chip on this hardware**, see [§1.0 Hardware](#10-hardware) |

The other four modules are kept for other board variants — this project's own unit has the RTL8811CU confirmed (onboard, internally wired to `usb1`), so `wlan_rtl8811cu.ko` is what actually loads. If the main app (`MsnCoreApp`) has already placed the correct driver at `/tmp/wlan.ko`, that is used instead. On a different unit where `wlan0` doesn't come up, check `dmesg` on the serial console to identify which chip is present and adjust the probe order in `wifi_ap.sh`.

### SSH Access

SSH is enabled in the reconstructed rootfs and starts automatically on boot.

| Item | Value |
|------|-------|
| Binary | `/usr/bin/sshd` (OpenSSH 4.6p1) |
| Config | `/etc/ssh/sshd_config` |
| Host keys | `/etc/ssh/ssh_host_rsa_key` (RSA 2048), `/etc/ssh/ssh_host_dsa_key` |
| Login | `root` with existing password hash from `/etc/shadow` |

**To connect:**

```sh
ssh root@192.168.7.1
```

### SSH Access (`custom_ui` image)

Covered in [INSTALL.md](INSTALL.md#ssh-access). It differs from the above: SSH is
off by default, and the network is `Limcet Auto`.

### USB Networking

The ARK1680 USB gadget stack is configured to use CDC-NCM (`g_ncm.ko`), which creates a `usb0` network interface when connected to a host PC.

| Item | Value |
|------|-------|
| Device IP | `192.168.7.1` |
| Subnet | `255.255.255.0` |
| Set PC address to | `192.168.7.2` (static) |

**Platform notes:**
- **macOS / Linux** — CDC-NCM supported natively; interface appears automatically
- **Windows** — may require the CDC-NCM host driver from Windows Update

`g_zero.ko` has been removed from `firmware_source/mtd6_rootfs/rootfs/etc/all.sh` — it was overriding the NCM gadget registration and breaking both USB host mode and the network interface.

### 12.1 Diagnostic & On-Device Utility Tools

`tools/` holds static ARM binaries (and a few POSIX shell wrappers), each with its own `README.md`. Synced into `stock/firmware_overlay/prado/usr/bin/`, so they're unconditionally part of every build's rootfs (see that directory's `README.md`) — no separate install step or toggle. All statically linked, no dependency on anything else in the rootfs — they work even while chasing a boot/crash problem elsewhere in the system.

Full tool-by-tool breakdown (I2C/GPIO/pinmux, display/video, touch/MCU, general shell utilities, host-side scripts): [`tools/README.md`](../../tools/README.md).
