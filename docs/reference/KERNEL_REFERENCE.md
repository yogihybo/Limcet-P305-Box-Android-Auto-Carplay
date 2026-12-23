# Kernel Reference

Background doc for [Device Guide §1.0 Hardware](../guide/DEVICE_GUIDE.md#10-hardware) — Kernel row of the Software table.

**Status:** Reference
**Last Updated:** 2026-07-15

## Overview
Consolidated document containing: KERNEL.md, KERNEL_BUILD_REFERENCE.md



## KERNEL.md

# Kernel Analysis — `mtd5_kernel/zImage`

Source: `Limcet P306 firmware reconstructed/mtd5_kernel/zImage`  
Analysed by: binwalk + manual LZO decompression of vmlinux payload.

---

## File Identification

| Field | Value |
|---|---|
| Path | `Limcet P306 firmware reconstructed/mtd5_kernel/zImage` |
| Type | Linux kernel ARM boot executable zImage (little-endian) |
| Size (on disk) | 3,255,536 bytes (3.10 MB) |
| MD5 | `78782daea22d5e22ad90c6e660da75e1` |
| NAND partition | mtd5 — `kernel`, flash offset `0x1A0000`, slot size 4 MB |
| `kernel_size` (uboot-env) | `0x305130` = 3,166,512 bytes — ~89 KB less than repo file |

---

## Kernel Build Information

| Field | Value |
|---|---|
| **Kernel version** | Linux 3.4.0 |
| **Build number** | `#383` |
| **Build timestamp** | Tue Dec 5 10:50:38 CST 2023 |
| **LZO stream mtime** | 2023-12-04 21:50:40 UTC |
| **Compiler** | GCC 4.9.4 (Buildroot 2018.08-rc1-00026-gaeef2a9) |
| **Build host** | `root@build-server` |
| **Architecture** | ARMv7 (little-endian) |
| **Target SoC** | **ARK1680** (`mtdids=nand0=ark1680-nand`) |

Full version string extracted from vmlinux:
```
Linux version 3.4.0 (root@build-server) (gcc version 4.9.4 (Buildroot 2018.08-rc1-00026-gaeef2a9) ) #383 Tue Dec 5 10:50:38 CST 2023
```

---

## zImage Structure (binwalk annotated)

| Offset | Hex | Binwalk hit | Reality |
|---|---|---|---|
| `0x000000` | `e1a00000`… | ARM zImage header | **Real** — 6.3 KB ARM decompressor stub. Prints `"Uncompressing Linux... done, booting the kernel."`. Contains `ARMv7 Processor` string at `0xA93D`. |
| `0x001914` | `89 4c 5a...` | LZO compressed data (v0.000) | **Artifact** — malformed 340-byte LZO fragment with invalid version 0.000. Padding/stub artefact. |
| `0x001A68` | `89 4c 5a 4f...` | LZO compressed data (v1.030, LZO1X-999) | **Real — main kernel payload.** Valid LZO1X-999 stream. |
| `0x04D21A` | `30 82...` | X.509 DER certificate (x509 v3) | **False positive** — offset falls inside the LZO compressed data stream. Compressed binary data matching the DER pattern. |
| `0x20DC85` | — | mcrypt 2.5 encrypted data | **False positive** — also inside the LZO stream. No real encryption. |
| `0x31ACB2` | `00 00 00 00` | (end sentinel) | LZO stream terminator + 62-byte ARM load-address metadata tail. |

### LZO Payload Detail

| Property | Value |
|---|---|
| Compression | LZO1X-999 (maximum compression, level 9) |
| Integrity | Per-block Adler32 checksums |
| Block count | 25 blocks × 256 KB uncompressed each |
| Total uncompressed size | **6,384,420 bytes (6.09 MB vmlinux)** |
| Compressed size | ~3,172 KB |
| Compression ratio | ~1.96:1 |

---

## Compiled-in Drivers — Complete ARK1680 BSP Inventory

Most of the driver set is **monolithic**; `kallsyms` is present, no module
signing enforced. **Correction (2026-07-29): not everything is built-in.**
The shipped `mtd6_rootfs`'s `lib/modules/3.4.0/` contains real `.ko` files
for both MMC (`kernel/drivers/ark/sdmmc/ark_dw_mmc.ko`, 29KB) and USB
(`kernel/drivers/usb/musb/{musb_hdrc,ark1680_musb}.ko` plus the gadget
drivers `g_ncm.ko`/`g_eap.ko`/`g_webcam.ko`/`g_zero.ko`) — both were
loadable modules in stock, not compiled in. This resolves the
contradiction flagged in `docs/reference/UBOOT_REVERSE_ENGINEERING.md` §6 (that
doc's zImage-symbol-string search couldn't confirm it either way; the
direct rootfs module listing settles it). The "Key Findings" #4 below
("no loadable modules") is stale/wrong and kept only for history.

### Serial / UART

| Driver | Notes |
|---|---|
| `ark1680-uart` | 4 standard UARTs (`uart0`–`uart3`); UART0 = boot console (`ttyS0,115200n8`) |
| `ark1680-hsuart` | 2 high-speed UARTs (`hsuart0`, `hsuart1`); used for MCU arktool protocol |
| `serial8250` | Also compiled in as fallback |

Boot console enabled with: `<6>enable uart0 rx to open console.`

### Display / Video Pipeline

The kernel has a multi-stage hardware video pipeline all built in:

| Driver | Function |
|---|---|
| `ark_display` | Top-level display controller, multi-layer compositor |
| `ark_fb` | Linux framebuffer (`/dev/fb0`) — GUI layer |
| `ark_prescal` | Pre-scaler — hardware resize engine for video layers |
| `ark_deinterlace` | Hardware de-interlacer for interlaced camera input |
| `ark_itu656` | ITU-R BT.656 parallel video input decoder |
| `ark_carback` | Reverse camera + parking track overlay driver |
| `ark_pwm` | Backlight PWM controller (PWM0 and PWM1 pads) |

**LCD panel types supported:**

| Constant | Description |
|---|---|
| `ARKDISP_LCD_PANEL_PARALLEL_16BIT` | Direct 16-bit parallel RGB |
| `ARKDISP_LCD_PANEL_PARALLEL_18BIT` | Direct 18-bit parallel RGB |
| `ARKDISP_LCD_PANEL_PARALLEL_24BIT` | Direct 24-bit parallel RGB |
| `ARKDISP_LCD_PANEL_CPU_SCREEN` | CPU-interface (MCU-style) LCD |
| `ARKDISP_LCD_PANEL_SRGB` | Serial-RGB |

**TV encoder / video output modes:**

| Mode | Resolutions |
|---|---|
| CVBS | NTSC, PAL |
| ITU-656 | NTSC, PAL |
| YPbPr component | 480i/60, 576i/50, 480p/60, 576p/50, 720p/50, 720p/60, 1080i/50, 1080i/60, 1080p/50, 1080p/60 |
| VGA | 640×480@60, 800×600@60, 1024×768@60, 1280×720@60, 1280×960@85, 1280×1024@60, 1280×1024@75, 1900×1200@60 |

### Reverse Camera / AHD Video Decoder

- **RN6752** (Richwave Technology) — AHD (Analog HD) video decoder IC
- Detected variants at runtime: `RN6752`, `RN6752M`, `RN6752V1`
- Connected via **ITU-656** bus; kernel probes for signal via `rn6752_detect_signal()`
- DVR restart/mode switching via `dvr_restart` callback
- Signal routed through: ITU-656 input → prescaler → de-interlacer → display compositor

**Carback kernel driver ioctls (`/dev/ark_carback`):**

| IOCTL | Function |
|---|---|
| `CARBACK_IOCTL_GET_STATUS` | Is reverse signal active? |
| `CARBACK_IOCTL_DETECT_SIGNAL` | Poll for signal presence |
| `CARBACK_IOCTL_GET_HASTRACK` | Does device have a reversing track overlay? |
| `CARBACK_IOCTL_SET_STRACKID` | Set active steering track ID |
| `CARBACK_IOCTL_STRACK_GET_PARAM` | Read track geometry parameters |
| `CARBACK_IOCTL_STRACK_SET_PARAM` | Write track geometry parameters |
| `CARBACK_IOCTL_STRACK_GET_FILETYPE` | Get track overlay file type |
| `CARBACK_IOCTL_STRACK_SETTING` | Apply track settings |
| `CARBACK_IOCTL_MRADAR_SET_ID` | Assign multi-radar (PDC sensor) channel ID |

Multi-radar (PDC/parking sensor) support is compiled into the carback driver — sensor IDs assigned per-channel via `CARBACK_IOCTL_MRADAR_SET_ID` / `set_disp_mradar_id`.

### Audio

| Driver | IC / Function |
|---|---|
| `ark_i2s` | I²S audio bus interface (2 instances: `.0` and `.1`) |
| `ark_sddac` | Internal Sigma-Delta DAC; params: `input_channel`, `input_gain` |
| `ark_cs4334_dev` | CS4334 (Cirrus Logic) external I²S audio DAC |
| `bd37033_drv` | **BD37033** (ROHM) — audio processor / tone controller with LPF and mixer |
| `ark_audio_mute` | Software audio mute function |
| ALSA ASoC | Version 1.0.25 |

### MCU UART Protocol (`arktool`)

The kernel has a custom binary serial framing protocol for communicating with a companion MCU over HS-UART:

- Function: `DealCommData()` — parses `CUSTOMER_ARK_FLAG`-prefixed packets with checksum validation
- Commands carried: animation start ACK, backcar enable/disable, MCU init status, display register init/deinit
- Errors logged: `CUSTOMER_ARK_FLAG Error!`, `CheckSum Error! iCommandId=%0x length=%d`
- MCU init failure: `uart%d init mcu failed.`
- Enable/disable via `/proc`: `0:disable arktool, 1:enable arktool`

### USB

| Driver | Notes |
|---|---|
| `musb-ark1680` | Mentor Graphics USB OTG controller (ARK1680 custom variant) |
| `ipheth` | Apple iPhone USB Ethernet tethering driver (compiled in) |
| USB Mass Storage | Host-side mass storage |
| File-backed Storage Gadget | Device-side gadget |
| Prolific Storage Gadget | Device-side gadget |
| `nop_usb_xceiv` | USB PHY stub (no external HSIC/UTMI PHY chip) |

### JPEG Hardware Decoder

- `ark_jpeg` — hardware JPEG decode engine, character device `/dev/ark_jpeg`
- Used for: boot logo decode, boot animation frame decode, bootanimation playback
- Error conditions: `jpeg decode error!`, `JpegFileSeek timeout`, `Wait jpeg int timeout`

### Flash / Filesystems

| Filesystem | Use |
|---|---|
| **UBIFS** | Root filesystem on mtd6 (`ubi0:rootfs`) — primary |
| **JFFS2** | Compiled in (legacy / other partitions) |
| **YAFFS2** | Compiled in |
| **ext4** | USB drives / SD card |
| **FAT/VFAT** | USB drives / SD card |
| **NTFS** | USB drives (read-only) |
| **FUSE** | Compiled in for userspace filesystems |

UBI volume table corruption is handled gracefully: `UBI warning: volume table copy #1/#2 is corrupted`.

### Other Peripherals

| Driver | Notes |
|---|---|
| `ark_gpio` | GPIO controller; `/proc/ark_gpio` debug interface |
| `ark_dw_dmac` | DesignWare DMA controller (Arkmicro variant); N channels logged at boot |
| `ark1680-spi` + `ark_ecspi` | SPI bus controller + eCSPI clock divider |
| `ark1680-rtc` | Real-time clock |
| `ark_wdt` (ArkMicro Watchdog) | Hardware watchdog; heartbeat via `arkwdt.heartbeat` param |
| `ark1680-ts` | ARK1680 touchscreen controller |
| ILI210x | ILI210x capacitive touchscreen controller (also compiled in) |
| L2x0 cache | ARM L2 cache controller (PL310 / L2x0 series) — base address logged at boot |
| `ark_sys_pad_config_gpio_mode` | Pad multiplexer / pinmux configuration |
| `ark1680-nand` | NAND flash controller (MTD layer) |

### Interrupt Controller

- ARK1680 VIC (Vectored Interrupt Controller) — dual bank: `VICL` + `VICH`
- Boot message: `ARK interrupt controller virtual address VICL %x VICH %x`

### Media Tuners (optional hardware variants)

These drivers are compiled in to support TV-tuner accessory variants:

| Driver | IC | Standard |
|---|---|---|
| `xc5000` | Xceive XC5000 | Multi-standard TV/FM |
| `xc4000` | Xceive XC4000 | Multi-standard |
| `tda18271` | NXP TDA18271 | RF tuner with tracking filter |

### Networking / Wireless

- IPv4 + IPv6 full stack
- `mac80211` + `cfg80211` + `nl80211` + `rfkill` — compiled in for optional WiFi module (SDIO or USB)
- No wired Ethernet driver (automotive head unit, no LAN port)
- `ipheth` for iPhone USB tethering

---

## Build Workspace Structure

```
/workspace/ark0618system/kernels/linux-3.4/
├── arch/arm/mach-ark1680/
│   └── clock.c                  ← PLL / clock tree
├── drivers/ark/
│   ├── dma/ark_dw_dmac.c        ← DMA controller
│   ├── serial/ark_uart.c        ← standard UART
│   ├── serial/ark_hsuart.c      ← high-speed UART
│   └── spi/spi-ark.c            ← SPI controller
├── drivers/media/               ← xc5000, tda18271, gspca, uvcvideo
├── drivers/mmc/                 ← MMC/SDIO stack
├── drivers/mtd/                 ← NAND, UBI, MTD
├── drivers/usb/                 ← musb, ipheth, gadget
├── fs/{ubifs,jffs2,yaffs2,ext4,fat,ntfs,fuse}
├── net/{mac80211,cfg80211,rfkill,ipv4,ipv6}
└── sound/soc/                   ← ASoC ark_i2s, ark_sddac
```

---

## Key Findings

1. **ARK1680 SoC** — Chinese automotive-grade ARMv7 processor. No public datasheet available. All BSP drivers are vendor-proprietary, built into the kernel monolithically.

2. **Linux 3.4.0 build #383** — kernel version dates from 2012 but this build is from December 2023, indicating 11+ years of accumulated ARK1680 vendor patches against the upstream 3.4 LTS base.

3. **No kernel module signing** — no `module.sig`, `verify_module`, or PKCS#7 signature verification references found. Kernel accepts unsigned modules (though none are loaded — everything is built-in).

4. ~~**No loadable modules** — the entire driver set is compiled monolithically.~~ **STALE, CORRECTED 2026-07-29** — real `.ko` files for both MMC (`ark_dw_mmc.ko`) and USB (`musb_hdrc.ko`, `ark1680_musb.ko`, gadget drivers) exist in the shipped rootfs; see the note above the driver inventory table. `kallsyms` is present for symbol resolution.

5. **RN6752 AHD decoder** is the reverse camera interface IC — probed via I²C, streams ITU-656 video to the hardware prescaler → de-interlacer → display compositor chain.

6. **BD37033** (ROHM) is the audio DSP/tone processor; **CS4334** (Cirrus Logic) is an external I²S DAC. The internal `ark_sddac` sigma-delta DAC is also available.

7. **MCU bridge via HS-UART** — `arktool` binary protocol handles boot animation synchronisation, backcar signal enable/disable, and MCU health monitoring. Protocol uses `CUSTOMER_ARK_FLAG` framing with checksum.

8. **Multi-radar (PDC) compiled in** — parking distance sensor IDs are managed kernel-side through the carback ioctl interface.

9. **iPhone USB tethering (`ipheth`)** compiled in — likely for optional CarPlay or internet-sharing scenarios.

10. **TV tuner drivers compiled in** (XC5000, TDA18271) — these are optional hardware add-ons; the drivers are present in all builds regardless of whether the hardware is fitted.

11. **Size discrepancy** — `uboot-env` records `kernel_size=0x305130` (3,166,512 bytes) but the repo file is 3,255,536 bytes (~89 KB larger). The env variable was not updated after a kernel rebuild, or the repo carries a newer build than what was originally flashed.

12. **No kernel suspend/resume path — by design, confirmed 2026-07-30.** Neither stock's `vmlinux.elf` nor our 4.19.192 port has `CONFIG_SUSPEND`/`pm_suspend`/suspend-ops symbols, and there's no ACC/power-key GPIO node in either device tree. This is not a gap: ACC/ignition power handling is done entirely by the companion MCU cutting the supply rail (see the MCU/ACC findings in `HARDWARE_AND_SOC_REFERENCE.md`), not kernel-level suspend/resume. Watchdog/RTC/PWM drivers (`ark_wdt`/`rtc-ark`/`pwm-ark`) are all present and correctly DTS-wired in our port, matching stock's own driver family — the watchdog device exists but is dormant (no feed daemon) in both stock's real rootfs and ours, also not a regression. Documented here so future audits don't re-flag this cluster as an open question (see `docs/archive/DEVICE_TEST_CHECKLIST_2026-07-18.md` §77 for the full review this came from).


## KERNEL_BUILD_REFERENCE.md

# Limcet P305/P306 Kernel Compilation Reference

**Device:** Limcet P305 / P306 Toyota Prado Dashboard Head Unit  
**SoC:** ARKMicro ARK1668 (ARM Cortex-A7, 32-bit)  
**Kernel:** Linux 4.19.192  
**Last successful build:** 2026-07-08

---

## Table of Contents

1. [Build Environment](#1-build-environment)
2. [Quick Build Commands](#2-quick-build-commands)
3. [Output Artifacts](#3-output-artifacts)
4. [Device Tree — Limcet P305](#4-device-tree--limcet-p305)
5. [Key Kernel Config Settings](#5-key-kernel-config-settings)
6. [Source Code Fixes Required](#6-source-code-fixes-required)
7. [Known Gotchas & Driver Conflicts](#7-known-gotchas--driver-conflicts)
8. [Hardware Pin Reference](#8-hardware-pin-reference)
9. [Boot Log Analysis — Missing Config Findings](#9-boot-log-analysis--missing-config-findings)

---

## 1. Build Environment

### Source Tree Location
```
/home/osboxes/Downloads/linux-arkmicro/
├── linux/              ← Kernel source
├── u-boot/             ← Bootloader source
├── buildroot/          ← Root filesystem
├── buildroot-2021.02.2/
├── buildroot-external/
│   └── toolchain/      ← Cross-compiler lives here
├── compiled_modules/   ← Module install output (INSTALL_MOD_PATH)
├── zImage.w_dtb        ← Final boot image (zImage + DTB appended)
├── env.source          ← Build environment setup script
└── tools/
```

### Toolchain
```
Linaro GCC arm-linux-gnueabihf 7.3.1 / 7.4.1
Located: buildroot-external/toolchain/gcc-linaro-*/bin/
```

### Environment Setup
Always source this before any build command:
```bash
source env.source
```

This sets:
```bash
export CROSS_COMPILE=arm-linux-gnueabihf-
export ARCH=arm
export PATH=.../toolchain/gcc-linaro-*/bin:$PATH
```

### Prerequisites (host packages)
```bash
sudo apt install gcc make bc bison flex libssl-dev libelf-dev \
  python3 rsync u-boot-tools device-tree-compiler lzop
```

> **Note:** The kernel uses `scripts/extract-cert` which requires `libssl-dev`.
> If OpenSSL 3.x is installed, you will see deprecation warnings about
> `ENGINE_ctrl_cmd` — these are **warnings only** and do not break the build.

---

## 2. Quick Build Commands

### Full clean build
```bash
source env.source
cd linux

# Apply default config for ARK1668
make ark1668_defconfig

# Apply all required config options (see Section 5), then:
make olddefconfig

# Build kernel image
make -j$(nproc) zImage

# Build and install kernel modules
make -j$(nproc) modules
make modules_install INSTALL_MOD_PATH=../compiled_modules
```

### Build device tree blobs only
```bash
source env.source && cd linux
make dtbs
```

### Incremental rebuild (after config or source changes)
```bash
source env.source && cd linux
make -j$(nproc) zImage modules && make modules_install INSTALL_MOD_PATH=../compiled_modules
```

### Create the appended boot image (zImage + DTB)
```bash
cat arch/arm/boot/zImage arch/arm/boot/dts/ark1668_limcet_p305.dtb > ../zImage.w_dtb
```

> **Important:** The ARK1668 bootloader expects a kernel image with the DTB appended
> directly to the end of the compressed zImage. The combined file `zImage.w_dtb` is
> the correct image to flash to the boot partition.

---

## 3. Output Artifacts

| File | Path | Description |
|---|---|---|
| `zImage` | `linux/arch/arm/boot/zImage` | Compressed kernel (~4.7 MB) |
| `ark1668_limcet_p305.dtb` | `linux/arch/arm/boot/dts/ark1668_limcet_p305.dtb` | Compiled device tree (~18 KB) |
| `zImage.w_dtb` | `linux-arkmicro/zImage.w_dtb` | **Boot image** — kernel + DTB appended |
| `compiled_modules/` | `linux-arkmicro/compiled_modules/` | 152 kernel modules for rootfs |
| `System.map` | `linux/System.map` | Kernel symbol table (for debugging) |

### Key loadable modules (`.ko` files)

| Module | Path in compiled_modules | Purpose |
|---|---|---|
| `rtl8821cs.ko` | `kernel/drivers/net/wireless/realtek/rtl8821cs/` | WiFi SDIO — internal AP chip |
| `rtl8811cu.ko` | `kernel/drivers/net/wireless/realtek/rtl8811cu/` | WiFi USB dongle support |
| `rtl8192cu.ko` | `kernel/drivers/net/wireless/realtek/rtlwifi/rtl8192cu/` | WiFi older USB chipsets |
| `musb_hdrc.ko` | `kernel/drivers/usb/musb/` | USB OTG core |
| `musb_ark.ko` | `kernel/drivers/usb/musb/` | ARK1668 USB OTG glue |

---

## 4. Device Tree — Limcet P305

**DTS Source:** `linux/arch/arm/boot/dts/ark1668_limcet_p305.dts`

This file was authored based on reverse engineering of the stock Limcet P306 firmware
binaries. The reference config used was `ark1668_tyw_zksw.dts`, with all pin
assignments verified against the dumped kernel and drivers.

### Hardware Map

| Peripheral | Interface | GPIO / Detail |
|---|---|---|
| **Goodix GT911 Touchscreen** | Hardware I2C (`&i2c0`) | IRQ: GPIO 4, Reset: GPIO 80 (GPIO2\[16\]) |
| **ROHM BD37033 Audio Proc** | Bit-bang I2C bus 1 | SDA: GPIO 9, SCL: GPIO 121 (GPIO3\[25\]) |
| **RN6752 AHD Camera Decoder** ⚠️ (not ARK7116 — see note below) | Bit-bang I2C, 7-bit addr **0x2c** | Reset + reverse-detect GPIOs via `dvr_rn6752_probe`/`rn6752_reset` |
| **LCD Panel** | TTL RGB888 | 800x480, 33 MHz pixel clock |
| **LCD Power Enable** | GPIO | GPIO 81 (GPIO2\[17\]), active-high |
| **LCD Backlight PWM** | PWM | `pwm0` channel 1, 50 kHz, 20% default |
| **Reverse Camera Detect** | GPIO | GPIO 5, edge-both interrupt |
| **MCU UART** | `&uart3` | `/dev/ttyS2` — STM32 companion MCU |
| **Debug/Tool UART** | `&uart0` | `/dev/ttyS0` — console |
| **USB OTG** | `&usb0` / `&usb1` | Both enabled, NOP PHY |

> #### ⚠️ Camera decoder chip — RESOLVED: it is **RN6752**, not ARK7116 (2026-07-11)
>
> This doc, the reconstruction DTS (`dvr_ark7116@B2`, `compatible = "arkmicro,ark1668_ark7116"`,
> `reg = <0x59>`), and `HANDOFF_touch_and_bootargs_fix.md` all assumed an **ARK7116**
> camera decoder. Disassembly of the **stock 3.4.0 kernel** proves the real board uses a
> **Richwave RN6752** AHD/CVBS decoder instead — this **contradicts the ARK7116 config
> here and matches [`KERNEL.md`](#reverse-camera--ahd-video-decoder)**, which
> already had it right. Evidence:
> - Active driver is **`dvr_rn6752_probe`** (+ `rn6752_init`, `rn6752_reset`,
>   `rn6752_detect_signal`, `rn6752_irq`); there is **no** `dvr_ark7116_probe`. The lone
>   `ARK7116H` string is one entry in the DVR driver's supported-decoder enum
>   (`RN6752 / RN6752M / RN6752V1 / ARK7116H`) — this board populates the RN6752 path.
> - Userspace confirms the address/bus: `libSetting` →
>   `/sys/.../i2c-gpio.1/i2c-1/**1-002c**/dvr` = 7-bit **0x2c** (RN6752's 0x58 8-bit),
>   **not** the DTS's `0x59`. Wrong chip **and** wrong address.
> - **Good news — no driver port is required.** The 4.19 build config
>   (`Limcet Hardware/kernel_dot_config`, Linux 4.19.192) already lists the RN6752
>   driver as a Kconfig option — it's just switched off:
>   ```
>   CONFIG_VIDEO_ARK7116=y             # wrong chip, currently ENABLED
>   # CONFIG_VIDEO_RN6752 is not set   # right driver, AVAILABLE but disabled
>   CONFIG_VIDEO_ARK1668_VIN=y         # VIN capture — keep
>   CONFIG_ARK_CARBACK=y               # reverse-gear detect — keep
>   ```
>   (`# … is not set` is only emitted for symbols the BSP's Kconfig defines, so
>   `drivers/media/i2c/rn6752.c` exists in the full ArkMicro 4.19 tree — see
>   [`docs/reference/VENDOR_SOURCE.md`](VENDOR_SOURCE.md) for BSP tree details.)
>
> **Impact:** the reversing camera will not work on the 4.19 reconstruction as configured.
> **Fix — config swap + DTS retarget (no code port):**
> 1. Kernel config: `CONFIG_VIDEO_RN6752=y` and `# CONFIG_VIDEO_ARK7116 is not set`
>    (swap the two). Keep `CONFIG_VIDEO_ARK1668_VIN=y` and `CONFIG_ARK_CARBACK=y`.
> 2. DTS: replace the `dvr_ark7116@B2` node (`reg = <0x59>`) with an RN6752 node at
>    **7-bit `reg = <0x2c>`** and the RN6752 compatible string. The error's likely origin:
>    the DTS inherited the `&ark7116` node from the generic `ark1668.dtsi`.
>
> *GPIO note:* the RN6752 driver reads its **reset** (`ctx+0x8`) and **reverse-detect**
> (`ctx+0x4`) GPIOs from **board platform data**, not hardcoded — detect uses **20 µs
> debounce + falling-edge threaded IRQ**. The pin numbers live in a runtime `.bss` struct
> (not in the static image), so they must be supplied via the DTS. The earlier
> "reset GPIO 0 / detect GPIO 5" values in this doc were **ARK7116 guesses — do not trust
> them** for the RN6752; confirm against the working stock unit or the board schematic.

### Display Timings
```
Resolution:    800 x 480
Pixel Clock:   33 MHz
HFP / HBP:    210 / 16
HSW:           30
VFP / VBP:    22 / 12
VSW:           13
HSYNC active:  high
VSYNC active:  high
LCD wiring:    BGR
```

### Audio Configuration
```
simple-audio-card with two DAI links:
  Link 0 (ADC):  i2s_adc → sdadc
  Link 1 (DAC):  i2s_dac (master) → sddac
BD37033 I2C address: 0x40
Gain: FL/FR/RL/RR all = 65
```

### Adding the DTS to the Build System
The DTS is registered in `arch/arm/boot/dts/Makefile`:
```makefile
dtb-$(CONFIG_ARCH_ARKMICRO) += \
    ark1668_tyw_zksw.dtb \
    ark1668_limcet_p305.dtb \   # added here
    ...
```

---

## 5. Key Kernel Config Settings

These settings must be **enabled** beyond the default ARK1668 defconfig.
Use `scripts/config` to set them, then run `make olddefconfig`.

### Complete set of required config commands

```bash
cd linux

# --- Android Auto & CarPlay USB gadget stack ---
scripts/config --enable CONFIG_USB_CONFIGFS_F_EAP          # Android Auto bridge /dev/eap
scripts/config --enable CONFIG_USB_CONFIGFS_F_IAP2         # Apple CarPlay iAP2 protocol
scripts/config --enable CONFIG_USB_CONFIGFS_F_ACC           # Android Open Accessory (AOA)
scripts/config --enable CONFIG_USB_CONFIGFS_F_ADB           # Android Debug Bridge
scripts/config --enable CONFIG_USB_CONFIGFS_F_APPLE_MUX_SIM # Apple Mux simulator
scripts/config --enable CONFIG_USB_CONFIGFS_F_APPLE_PTP_SIM # Apple PTP simulator
scripts/config --enable CONFIG_USB_CONFIGFS_F_APPLE_VSC_SIM # Apple VSC simulator
scripts/config --enable CONFIG_USB_CONFIGFS_F_APPLE_HID_SIM # Apple HID simulator
scripts/config --enable CONFIG_USB_CONFIGFS_RNDIS           # Wired AA/CP (Windows)
scripts/config --enable CONFIG_USB_CONFIGFS_NCM             # Wired AA/CP (Mac/iOS)
scripts/config --enable CONFIG_USB_CONFIGFS_MASS_STORAGE    # SD card over USB

# --- Networking ---
scripts/config --enable CONFIG_INET            # TCP/IP stack (needed by WiFi drivers)
scripts/config --enable CONFIG_IP_MULTICAST    # mDNS for wireless CarPlay discovery
scripts/config --enable CONFIG_CFG80211_WEXT   # Wireless Extensions for hostapd + RTL

# --- Camera & Video (V4L2 — disable legacy equivalents!) ---
# NOTE (2026-07-11): the board's decoder is RN6752, NOT ARK7116 — see the
# "Camera decoder chip" callout above. Enable RN6752, disable ARK7116.
scripts/config --enable  CONFIG_VIDEO_RN6752       # V4L2 RN6752 AHD decoder (CORRECT chip)
scripts/config --disable CONFIG_VIDEO_ARK7116      # wrong chip — was enabled by mistake
scripts/config --enable  CONFIG_VIDEO_ARK1668_VIN  # V4L2 Video Input Node
scripts/config --enable  CONFIG_ARK_CARBACK        # reverse-gear detect
scripts/config --disable CONFIG_ARK7116            # DISABLE — legacy conflict
scripts/config --disable CONFIG_ARK1668_ITU656     # DISABLE — conflicts with VIDEO_ARK1668_VIN

# --- Audio ---
scripts/config --enable CONFIG_SND_USB_AUDIO   # USB audio for Android Auto sessions

# --- Bluetooth ---
scripts/config --enable CONFIG_BT_HCIUART_BCM  # Feasycom FSC-BT8251 (Broadcom chipset)

# --- Display ---
scripts/config --enable CONFIG_BACKLIGHT_PWM   # PWM backlight (DTS uses pwm0)

# --- I2C ---
# The P305 DTS #includes ark1668.dtsi, whose i2c0 (i2c@e4300000) is a
# "snps,designware-i2c" controller — so the Goodix touchscreen's hardware bus
# needs the DesignWare driver, NOT CONFIG_I2C_ARK (that matches ark1668e.dtsi's
# "arkmicro,ark-i2c", a different SoC file). See §7 "Touchscreen I2C bus" and
# docs/archive/HANDOFF_touch_and_bootargs_fix.md.
scripts/config --enable CONFIG_I2C_DESIGNWARE_PLATFORM  # Hardware I2C (i2c0) for Goodix GT911
scripts/config --enable CONFIG_TOUCHSCREEN_GOODIX       # GT911 touch driver

# --- WiFi: must be modules (=m) not built-in (=y) ---
scripts/config --module CONFIG_RTL8821CS
scripts/config --module CONFIG_RTL8821CU
scripts/config --module CONFIG_RTL8192CU
scripts/config --module CONFIG_RTLWIFI
scripts/config --module CONFIG_RTLWIFI_USB
scripts/config --module CONFIG_RTL8XXXU

# Apply changes (non-interactive)
make olddefconfig
```

---

## 6. Source Code Fixes Required

These patches must be applied to the ARK1668 kernel source before it will compile
successfully with a modern GCC (12.x) cross-compiler.

### Fix 1 — `sound/soc/arkmicro/BD37033.c`
**Problem:** `bd37033_remove` is a `void` function but has `return 0;`

```diff
 static void bd37033_remove(struct snd_soc_component *component)
 {
-    return 0;
 }
```

**Reason:** The upstream kernel changed `snd_soc_component_driver.remove` from
`int (*remove)()` to `void (*remove)()`. The ARK driver was not updated.

---

### Fix 2 — `drivers/soc/arkmicro/itu656/ark1668_vin.c` (line ~1990)
**Problem:** `vin_driver_init` is `void` but returns `-ENOMEM`

```diff
 static void vin_driver_init(struct device *dev)
 {
     if (g_ark168_vin->dvr_dev == NULL) {
-        return -ENOMEM;
+        return;
     }
```

---

### Fix 3 — `drivers/soc/arkmicro/itu656/ark1668_vin.c` (line ~2069)
**Problem:** Incorrect nested struct access for `fwnode`

```diff
-    subdev_entity->asd->match.fwnode.fwnode = of_fwnode_handle(rem);
+    subdev_entity->asd->match.fwnode = of_fwnode_handle(rem);
```

**Reason:** In kernel 4.19, `v4l2_async_subdev.match.fwnode` is directly a
`struct fwnode_handle *`. An older kernel version had it nested differently.

---

### Fix 4 — `drivers/soc/arkmicro/itu656/ark1668_vin.c` (line ~2120)
**Problem:** Old `v4l2_async_notifier` API — callbacks were direct struct members

```diff
+    static const struct v4l2_async_notifier_operations vin_async_ops = {
+        .bound    = vin_async_bound,
+        .unbind   = vin_async_unbind,
+        .complete = vin_async_complete,
+    };
     list_for_each_entry(subdev_entity, ...) {
         subdev_entity->notifier.subdevs = &subdev_entity->asd;
         subdev_entity->notifier.num_subdevs = 1;
-        subdev_entity->notifier.bound    = vin_async_bound;
-        subdev_entity->notifier.unbind   = vin_async_unbind;
-        subdev_entity->notifier.complete = vin_async_complete;
+        subdev_entity->notifier.ops = &vin_async_ops;
```

**Reason:** Kernel 4.19 moved async notifier callbacks from direct struct members
into a separate `v4l2_async_notifier_operations` struct pointed to by `.ops`.

---

### Fix 5 — `drivers/soc/arkmicro/hx170dec/hx170dec.c` (line ~625)
**Problem:** `vdec_probe` crashes with a NULL pointer dereference if the animation memory resource (index 1) is missing from the device tree.

```diff
 //MFC jpeg decode
 	animres = platform_get_resource(pdev, IORESOURCE_MEM, 1);
-	if (IS_ERR(animres)) {
-		return PTR_ERR(animres);
-	}
-
 	p->context.dev = p->dev;
 	p->context.anmation_stats = 0;
-	p->context.animation_data_phyaddr = animres->start;
-	p->context.animation_data_size = resource_size(animres);
-	p->context.animation_data_virtaddr =
-	    (unsigned int)ioremap(p->context.animation_data_phyaddr, resource_size(animres));
-	if (p->context.animation_data_virtaddr) {
...
-	} else
-		p->context.animation_end = true;
+	if (animres) {
+		p->context.animation_data_phyaddr = animres->start;
+		p->context.animation_data_size = resource_size(animres);
+		p->context.animation_data_virtaddr =
+		    (unsigned int)ioremap(p->context.animation_data_phyaddr, resource_size(animres));
+		if (p->context.animation_data_virtaddr) {
...
+		} else {
+			p->context.animation_end = true;
+		}
+	} else {
+		p->context.animation_data_phyaddr = 0;
+		p->context.animation_data_size = 0;
+		p->context.animation_data_virtaddr = 0;
+		p->context.animation_end = true;
+	}
```

**Reason:** `platform_get_resource` returns `NULL` (not an `IS_ERR` pointer) if the requested resource index does not exist. Checking it with `IS_ERR()` fails to catch the missing resource, causing a kernel crash when `animres` is dereferenced.

---

## 7. Known Gotchas & Driver Conflicts

### RTL WiFi drivers must be modules, not built-in
`rtl8821cs` and `rtl8811cu` share dozens of global function names such as
`SetTxPower`, `rtw_mp_mode_check`, `HwRateToMPTRate`. If both are compiled as
built-in (`=y`), the linker fails with "multiple definition" errors.
**Always use `=m`.**

### Legacy ITU656 and new V4L2 camera drivers are mutually exclusive

| Old (Legacy) | New (V4L2) | Action |
|---|---|---|
| `CONFIG_ARK7116` → `ark7116_ark169.o` | `CONFIG_VIDEO_ARK7116` → `drivers/media/i2c/ark7116.c` | Disable old |
| `CONFIG_ARK1668_ITU656` → `ark1668_itu656.o` | `CONFIG_VIDEO_ARK1668_VIN` → `ark1668_vin.c` | Disable old |

Enabling both simultaneously causes linker symbol conflicts (e.g.
`AMT_PadMuxStaticPara`, `ark_itu656_stop`, `dvr_set_sys_clk`).

### `CONFIG_INET` must be enabled before WiFi modules will load
`rtl8821cs` and `rtl8811cu` reference `register_inetaddr_notifier` which lives
in the TCP/IP stack. Without `CONFIG_INET=y`, modpost fails at build time.

### Always use `make olddefconfig` not `make oldconfig`
After using `scripts/config` to change settings, `make oldconfig` is interactive
and will block waiting for user input on newly exposed options. Use
`make olddefconfig` which automatically accepts defaults for all new symbols.

### Touchscreen I2C bus — must be hardware `&i2c0`, not the camera's bit-bang bus
**Symptom (all `docs/new kernel bootlog*.txt`):** `Goodix-TS …-005d: I2C
communication failure: -6` (or `-121`), no touch input, and no hardware I2C
controller in the log. **Cause:** the P305 DTS put the `gt911` node on the
bit-banged `i2c-gpio-0` bus (GPIO 3 SDA / GPIO 2 SCL) — which is the **ARK7116
camera** bus (see §8) — while the GT911 is physically wired to the hardware I2C
controller `&i2c0` (`i2c@e4300000`). The kernel drove touch out the camera's
pins, so the panel never answered. **Fix:** enable
`CONFIG_I2C_DESIGNWARE_PLATFORM` (§5) and move the `gt911` node onto `&i2c0`,
leaving the ARK7116 alone on `i2c-gpio-0`. Full before/after DTS diff, build
commands, and boot-log PASS/FAIL criteria are in
[`historical/HANDOFF_touch_and_bootargs_fix.md`](../archive/HANDOFF_touch_and_bootargs_fix.md) (Fix A);
cross-log analysis is in [`historical/boot_experiment_log.md`](../archive/boot_experiment_log.md).

---

## 8. Hardware Pin Reference

### GPIO Reference

| GPIO # | GPIO Bank/Bit | Function |
|---|---|---|
| GPIO 0 | GPIO0\[0\] | ARK7116 AHD decoder reset (active-low) |
| GPIO 2 | GPIO0\[2\] | I2C bus 0 SCL (bit-bang, for ARK7116) |
| GPIO 3 | GPIO0\[3\] | I2C bus 0 SDA (bit-bang, for ARK7116) |
| GPIO 4 | GPIO0\[4\] | Goodix GT911 touch IRQ |
| GPIO 5 | GPIO0\[5\] | Reverse camera detection (edge interrupt) |
| GPIO 9 | GPIO0\[9\] | I2C bus 1 SDA (bit-bang, for BD37033) |
| GPIO 80 | GPIO2\[16\] | Goodix GT911 touch reset |
| GPIO 81 | GPIO2\[17\] | LCD panel power enable |
| GPIO 91 | GPIO2\[27\] | Bluetooth module enable (FSC-BT8251) |
| GPIO 95 | GPIO2\[31\] | Apple MFi chip reset (`apple_encpy_ic_rst`) |
| GPIO 121 | GPIO3\[25\] | I2C bus 1 SCL (bit-bang, for BD37033) |

### UART Reference

| UART | Device Node | Purpose |
|---|---|---|
| UART0 | `/dev/ttyS0` | Console / debug / firmware update tool |
| UART1 | Disabled | — |
| UART3 | `/dev/ttyS2` | STM32 companion MCU (vehicle CAN bus bridge) |

### Bluetooth Module
- **Module:** Feasycom FSC-BT8251 (Broadcom BCM chipset, firmware V5.5.0)
- **Interface:** UART AT command protocol via `/usr/bin/blueware`
- **Enable GPIO:** GPIO 91
- **MAC address:** `DC:0D:30:14:FC:9F` (observed in boot log)
- **Protocol:** BlueWare AT commands (not raw HCI over UART)

### Apple MFi Authentication Chip
- **Reset GPIO:** GPIO 95
- **Interface:** I2C (address TBD from firmware RE)

---

## 9. Boot Log Analysis — Missing Config Findings

Cross-referencing `boot log.txt` (stock firmware boot) against the kernel `.config`
revealed settings needed for full functionality. All items below were added to
the config and verified to build successfully.

| Setting | Evidence from Boot Log |
|---|---|
| `CONFIG_IP_MULTICAST=y` | `mDNSResponder` starts for wireless CarPlay discovery |
| `CONFIG_CFG80211_WEXT=y` | `hostapd` uses WEXT ioctls for WiFi AP mode |
| `CONFIG_VIDEO_ARK7116=y` | `libCarReversing.so` loaded + `arkapi_open_dvr()` called |
| `CONFIG_VIDEO_ARK1668_VIN=y` | `VideoDecoder::video_init` pipeline in Android Auto |
| `CONFIG_USB_CONFIGFS_RNDIS=y` | Wired Android Auto (Windows RNDIS ethernet) |
| `CONFIG_USB_CONFIGFS_NCM=y` | Wired CarPlay (Mac/iOS CDC-NCM ethernet) |
| `CONFIG_BACKLIGHT_PWM=y` | *"Open backlight pwm: true"* at 9.9s |
| `CONFIG_I2C_DESIGNWARE_PLATFORM=y` | Hardware I2C controller (`i2c@e4300000`, `snps,designware-i2c`) for Goodix GT911 on `&i2c0` — **not** `CONFIG_I2C_ARK`, see §7 |
| `CONFIG_USB_CONFIGFS_MASS_STORAGE=y` | SD card partitions mounted, exposed over USB |
| `CONFIG_SND_USB_AUDIO=y` | Three ALSA PCM streams opened: 48kHz stereo + 2x 16kHz mono |
| `CONFIG_BT_HCIUART_BCM=y` | Feasycom FSC-BT8251 is a Broadcom BCM-family chipset |

### Observed Android Auto Connect Sequence (from boot log)
```
~23s  BT phone detected (Pixel 9 Pro, 04:00:6E:AF:29:C4)
      libMsnCarAuto.so loaded → CarAutoWindow shown
      com.arkmicro.auto DBus service registered
      BtRfcommController RFCOMM link established
      Device serial: 56171FDAP001TE
      WiFi AP: ssid=carplay_fc9f, pass=88888888, wlan0=192.168.43.1
      Phone DHCP: 192.168.43.20
~30s  Wireless transport connected (status=9)
      SSL: TLSv1.2 / ECDHE-RSA-AES128-GCM-SHA256
      Android Auto session active (status=4)
      Video: 800x480, H.264 decode pipeline open
      Audio: plug:softvol1 (16kHz mono), softvol2 (48kHz stereo)
~45s  Session disconnected (LinuxController ping timeout 5s)
```

---

## 10. U-Boot Compilation Reference

U-Boot can be built directly from the `u-boot/` subdirectory inside `linux-arkmicro`. The build targets the `ark1668_tyw_zksw` board, matching the Limcet P306's SoC family and LCD screen timings.

### Quick Build Commands
```bash
source env.source
cd u-boot

# Clean previous build
make mrproper

# Apply Limcet P306 defconfig
make ark1668_tyw_zksw_defconfig

# Compile
make -j$(nproc)
```

### Output Binaries
- **Main U-Boot Image:** `u-boot.bin` (~567 KB)
- **First Stage Bootloader (SPL):** `spl/u-boot-spl.bin` (~17 KB)

### Required Compilation Fixes

#### Fix 1: Compiler `-march` Mismatch (early cc-option checks)
**File:** `u-boot/arch/arm/Makefile` (lines 17-18)
- **Problem:** Debian's `arm-linux-gnueabihf-gcc` defaults to HardFP, which causes early `cc-option` compiler checks to fail without an FPU, falling back to `-march=armv5` (which is unsupported by the compiler).
- **Fix:** Set the V7A architecture compiler flag directly without the cc-option check:
```diff
-arch-$(CONFIG_CPU_V7A)        =$(call cc-option, -march=armv7-a, \
-                                $(call cc-option, -march=armv7, -march=armv5))
+arch-$(CONFIG_CPU_V7A)        =-march=armv7-a
```

#### Fix 2: Linker Error on `burn_data_to_partition`
- **Problem:** Enabling the custom flashing command compiles `cmd/update_cmd.c`, which makes calls to `burn_data_to_partition()`. This function is only defined in reference boards (`ark1668e_devb`), causing a linker error on our custom board.
- **Fix:** Disable `CONFIG_CMD_FLASH_UPDATE` in the defconfig:
```diff
# configs/ark1668_tyw_zksw_defconfig
+# CONFIG_CMD_FLASH_UPDATE is not set
```

### Key Configuration Settings (Limcet P306 NAND-Aligned)

These parameters are configured in the board definition files to match the stock Holden firmware environment:

#### 1. NAND Environment Offsets (`u-boot/include/configs/ark1668_tyw_zksw.h`)
- **CONFIG_ENV_OFFSET:** `0x120000` (1152 KB) — Points directly to the start of the `U-boot-Env` partition (aligned to the end of `bootstrap` + `U-boot` + `U-boot_back`).
- **CONFIG_ENV_SIZE:** `0x40000` (256 KB) — Matches the size of the Limcet P306 environment partition (2 erase blocks).

#### 2. Default MTD Partitions (`u-boot/configs/ark1668_tyw_zksw_defconfig`)
- **CONFIG_MTDIDS_DEFAULT:** `"nand0=ark1680-nand"`
- **CONFIG_MTDPARTS_DEFAULT:**
  `"mtdparts=ark1680-nand:128k(S-Loader),512k(U-boot),512k(U-boot_back),256K(U-boot-Env),256K(arkdata),4m(kernel),106m(rootfs),6m(userdata),512K(bootlogo),3m(bootanimation),3m(reversingtrack),256K(Unicode)"`

#### 3. Custom Commands & Delay (`u-boot/configs/ark1668_tyw_zksw_defconfig`)
- **CONFIG_CMD_SOURCE=y** — Enabled to allow executing SD card boot scripts (`s`) directly.
- **CONFIG_BOOTDELAY=9** — Sets a 9-second delay for console interruption during boot.

#### 4. ATAG Boot Command (`u-boot/include/configs/ark1668_tyw_zksw.h`)
The Limcet P306 kernel uses legacy ATAGs (no device tree). The bootcommand is configured to read the kernel and boot without an FDT parameter:
```c
"nandargs=setenv bootargs console=ttyS0,115200n8 mem=180M earlyprintk=serial ubi.mtd=6 root=ubi0:rootfs rootfstype=ubifs rootwait ro ${mtdparts} screen=${screen}\0"
"nandboot=echo Booting from nand ...; run nandargs; nand read ${kerneladdr} kernel; bootz ${kerneladdr}\0"
```

---

*Document generated: 2026-07-08*  
*Kernel: linux-arkmicro/linux (4.19.192)*  
*U-Boot: linux-arkmicro/u-boot (2018.07)*  
*Device tree: ark1668_limcet_p305.dts*  
*Project: prado-firmware-reconstruction*
