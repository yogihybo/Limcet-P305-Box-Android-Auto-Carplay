# Custom U-Boot Build Guide

Background doc for [Device Guide §7.0 Custom U-Boot and Kernel](DEVICE_GUIDE.md#70-custom-u-boot-and-kernel).

**Status:** Reference
**Last Updated:** 2026-07-15

## Overview
Consolidated document containing: UBOOT_BUILD_PLAN.md, uboot_build.md

**The plan below was executed.** The custom `ark1668_limcet_p305` U-Boot board port it describes was built, boots on real hardware, and is now the confirmed-working path documented in Device Guide §7.0. Some details changed between the plan and the final build as real hardware testing corrected assumptions (e.g. `CONFIG_ENV_IS_NOWHERE` instead of `CONFIG_ENV_IS_IN_NAND`, no SPL) — see the "uboot_build.md" section below for the as-built record, including the actual source diffs and the first confirmed-boot serial log (2026-07-09). The section immediately below is kept for its original reasoning and config-delta table, which is still accurate background for anyone extending the build further.

## UBOOT_BUILD_PLAN.md

# U-Boot Build Plan — Compiling a Fresh U-Boot from `linux-arkmicro` Source

**Status: executed — see "uboot_build.md" below for the as-built record.** This section documents
the original plan and reasoning for building a real, source-compiled U-Boot for this board, using
the vendor source (see [`docs/reference/VENDOR_SOURCE.md`](../reference/VENDOR_SOURCE.md)).

## Why bother

Every U-Boot workaround so far (`patch_uboot.py`, the `sdscript` self-contained SD-boot patch in
`docs/reference/UBOOT_REVERSE_ENGINEERING.md` §8) exists solely because the Limcet P306's actual, deployed `uboot.bin`
is a raw NAND dump with no reserved `CONFIG_ENV_SIZE` buffer — only ~52 bytes of genuinely safe space
for the compiled-in env, which is why the `sdscript` patch had to get so clever (load a boot *script*
instead of trying to fit a full `bootcmd` in 52 bytes). A real source build sidesteps that class of
problem entirely: it has a real, intentional env partition (see deltas below), so `bootcmd` can just be
a normal, readable command line, no script indirection needed.

## What's confirmed and what isn't

**Confirmed:** `linux-arkmicro` (`RD_Software/linux-arkmicro`, see
[`docs/reference/VENDOR_SOURCE.md`](../reference/VENDOR_SOURCE.md) for the live URL,
commit, and toolchain) really does contain an `ark1668` U-Boot board target — `configs/ark1668_defconfig`,
`board/arkmicro/ark1668/`, `arch/arm/mach-arkmicro/` — for the same SoC family this project already
established the Limcet P306's ARK1680 tracks (`docs/reference/HARDWARE_AND_SOC_REFERENCE.md` §2).

**Not confirmed / real risk:** this is U-Boot **2018.07** with SPL+FDT boot, ~6 years newer than the
Limcet P306's actual **2012.10** stock bootloader, built with a materially different toolchain (Linaro
gcc 7.x / Buildroot 2021.02.2 vs. the Limcet P306 kernel's gcc 4.9.4 / Buildroot 2018.08). Building the
`ark1668_defconfig` as-is targets ArkMicro's own reference eval board, not the Limcet P306 — every value in
the deltas table below needs to be checked, and several things (DDR3 timing, NAND ECC layout, whether
the SPL this produces is even compatible with the Stepldr already burned into this board) are
**genuinely unverified**, not just unconfigured. Treat this as "buildable and worth testing via SD
card," not "known to work."

---

## 1. Prerequisites

- **Linux or WSL build environment.** This project already requires WSL for `u-boot-tools`
  (`mkimage`) elsewhere (`docs/reference/UBOOT_REVERSE_ENGINEERING.md` §8) — same requirement applies here, more so
  (a full kernel-style Kbuild needs a real Linux userland, not Git Bash on Windows).
- **Toolchain:** Linaro `gcc-linaro-7.3.1-2018.05` or `7.4.1-2019.02`, `arm-linux-gnueabihf-` target (see
  [`docs/reference/VENDOR_SOURCE.md`](../reference/VENDOR_SOURCE.md)). Any reasonably
  modern `arm-linux-gnueabihf-gcc` (Linaro or distro) should work; U-Boot is far less toolchain-sensitive
  than a kernel build. Sourcing the vendor's exact version first is the safer starting point.
- **Full source clone** (clone the upstream repository `https://github.com/yogihybo/linux-arkmicro` as documented in
  [`docs/reference/VENDOR_SOURCE.md`](../reference/VENDOR_SOURCE.md)):
  ```bash
  git clone http://121.15.164.102:3000/RD_Software/linux-arkmicro.git
  cd linux-arkmicro/u-boot
  ```
  (Plain HTTP — that's the server's own setup. ~75MB / 13,808 files for the full `u-boot/` tree alone;
  expect the initial clone to be slow, as it doesn't appear to honor partial-clone filters cleanly.)

## 2. Starting defconfig

```bash
source ../env.source   # sets PATH, CROSS_COMPILE=arm-linux-gnueabihf-, ARCH=arm
make ark1668_defconfig
```

This targets `board/arkmicro/ark1668/` — the same board directory referenced throughout, not
`ark1668e_*` (already ruled out as the wrong generation in `docs/reference/HARDWARE_AND_SOC_REFERENCE.md` §2) and not
one of the other customer variants (`ark1668_aofan`, `ark1668_ft`, `ark1668_tyw_zksw`,
`ark1668_dongle_sim` — kept for comparison only).

## 3. Config deltas needed — defconfig default vs. Limcet P306's real values

All real values below are from `docs/reference/PARTITION_LAYOUT.md` and `firmware_source/mtd3_env/uboot-env.txt` (the live device's
actual, captured environment) — not guesses.

| Setting | `ark1668_defconfig` default | Limcet P306's real value | Why it matters |
|---|---|---|---|
| `CONFIG_ENV_OFFSET` | `0x160000` | `0x120000` | Must point at the Limcet P306's actual `U-boot-Env` partition start (`docs/reference/PARTITION_LAYOUT.md`), not the reference board's offset. Same fix `docs/archive/SD_BOOT_PLAN.md` already identified before this source was actually located. |
| `CONFIG_ENV_SIZE` | `4096` | ≤ `0x40000` (256K partition) | Defconfig's 4096 bytes already gives ~80× the ~52 bytes the raw-dump patching has been squeezed into — no need to enlarge unless you want extra headroom; must not exceed the real 256K partition. |
| `CONFIG_MTDIDS_DEFAULT` | `nand0=ark-nand` | `nand0=ark1680-nand` | Cosmetic (env var default, overridable post-boot) but should match the Limcet P306's real env (`firmware_source/mtd3_env/uboot-env.txt`) for consistency with existing tooling/scripts. |
| `CONFIG_MTDPARTS_DEFAULT` | reference board's own layout (`bootstrap`/`bootloader`/`fdt`/... — see [`docs/reference/VENDOR_SOURCE.md`](../reference/VENDOR_SOURCE.md)) | `docs/reference/PARTITION_LAYOUT.md`'s full 12-partition table | Needed if anything reads the compiled-in default rather than the env-stored `mtdparts` (the live device already carries its own `mtdparts` string in its env either way, so this is a fallback/rescue-mode safety net, not a hard boot blocker). |
| `CONFIG_DEFAULT_FDT_FILE` | `"ark169.dtb"` | *(none — remove)* | The Limcet P306 kernel has **no devicetree support at all** — legacy ATAG boot, confirmed in `docs/reference/HARDWARE_AND_SOC_REFERENCE.md` §2. Leaving `CONFIG_OF_LIBFDT=y` compiled in is harmless; the boot command must not actually pass an fdt argument to `bootz`/`bootm`. |
| `CONFIG_BOOTCOMMAND` | loads and passes `ark169.dtb` | Custom — see below | See §4. |
| Kernel bootargs (via `CONFIG_EXTRA_ENV_SETTINGS` or just set at runtime) | reference board's own | `console=ttyS0,115200n8 mem=180M earlyprintk=serial ubi.mtd=6 root=ubi0:rootfs rootfstype=ubifs rootwait ro` (NAND boot) or the SD-specific variant (`root=/dev/mmcblk0pN rootfstype=ext4 rootwait rw`) — both already in `env/uboot-env.txt` / `env/sdboot_script.txt` | Baking in the *correct* bootargs (not the reference board's) is what actually gets a kernel to boot cleanly — wrong `root=`/`rootfstype`/`ubi.mtd` here is a guaranteed kernel panic even with perfect DRAM/NAND init. |

### `CONFIG_BOOTCOMMAND` — no-FDT, UBI-aware boot

The defconfig's default boot flow assumes FDT. Replace it with something matching the Limcet P306's actual
`nandboot`/`mmcboot` env logic (`env/uboot-env.txt`), 2-arg `bootz` (no fdt address):

```bash
disconfig 0
run nandargs
switchecc 2
setenv machid 1068
if fatload mmc 0:1 ${kerneladdr} zImage_stock; then
    echo Loaded zImage_stock from SD card
else
    nand read ${kerneladdr} kernel
fi
bootz ${kerneladdr}
```

For the initial SD-only test phase (§5), the simpler SD path is lower-risk and matches what
`env/sdboot_script.txt` already does — no NAND read at all:

```
setenv bootargs console=ttyS0,115200n8 mem=180M root=/dev/mmcblk0p2 rootfstype=ext4 rootwait rw
fatload mmc 0:1 ${loadaddr} zImage
bootz ${loadaddr}
```

## 4. Open risk items — verify, don't assume

These are things the source *could* answer but haven't been checked yet — do this before trusting a
build on real hardware:

1. **DDR3 timing/training** — `arch/arm/mach-arkmicro/ddr_ark1668.c` (`ddr3_sdramc_init()`,
   `ddr3_data_training()`) has real, board-specific DRAM controller parameters. `dram_init()` itself
   auto-probes *size* via `get_ram_size()` (reassuring — it's not hardcoded to the reference board's
   RAM size), but the DDR3 *timing/training* values are a separate, unverified concern: they're tuned
   for whatever RAM chip ArkMicro's reference eval board actually has, which may or may not match the
   Limcet P306's board. No way to confirm this without either a datasheet/chip-marking cross-check
   (`Limcet Hardware/BOARD_ANALYSIS.md` territory) or testing on hardware.
2. **NAND ECC/BBT layout** — `CONFIG_SYS_NAND_ONFI_DETECTION` is set (auto-detects geometry from the
   chip's ONFI parameter page rather than hardcoding it), which is a good sign given the Limcet P306's real
   NAND geometry (`nand_erasesize=0x20000`, `nand_oobsize=0x40`, `nand_writesize=0x800` — all in
   `env/uboot-env.txt`) isn't hardcoded anywhere in this defconfig to conflict with. Still worth a sanity
   check (`nand info`) at the first serial-console checkpoint below before trusting any NAND read/write.
3. **SPL size budget** — this defconfig produces an SPL (`CONFIG_SPL=y`) that must fit in the 128K
   `S-Loader` partition budget (`docs/reference/PARTITION_LAYOUT.md`) if it's ever flashed there. Not a concern
   for the SD-only test phase (SPL fit only matters for actual NAND placement), but worth measuring
   before this project ever considers a NAND-side promotion.
4. **Stepldr/SPL compatibility** — the Limcet P306's existing first-stage loader (`Nboot.bin`/Stepldr,
   `Limcet Hardware/BOARD_ANALYSIS.md`) already knows how to hand off to a raw U-Boot binary from SD
   (that's the entire existing SD-boot mechanism this project relies on). Whether it can also hand off
   correctly to *this* build's SPL entry point/header format is unverified — but doesn't need to be
   answered for the SD-boot test path below, since that path replaces `UBOOT.BIN` wholesale the same
   way the existing `sdscript` patch already does, and Stepldr's SD-boot handoff convention is already
   proven to work with a raw (non-SPL) U-Boot binary today. If this build's SPL output can't be made to
   match that same raw-binary handoff shape, that's a real blocker worth learning early via the SD test,
   not discovering after a NAND flash.

## 5. Build steps

```bash
git clone http://121.15.164.102:3000/RD_Software/linux-arkmicro.git
cd linux-arkmicro/u-boot
source ../env.source
make ark1668_defconfig
make menuconfig   # apply the CONFIG_ENV_OFFSET / CONFIG_MTDIDS_DEFAULT / CONFIG_MTDPARTS_DEFAULT
                   # deltas from §3, or edit configs/ark1668_defconfig + include/configs/ark1668.h
                   # directly and re-run `make ark1668_defconfig`
# edit CONFIG_BOOTCOMMAND per §3 (SD-boot variant first)
make -j$(nproc)
# Output: u-boot.bin (or u-boot-with-spl.bin if SPL is combined) — this is what gets tested as UBOOT.BIN
```

## 6. Test plan — SD card only, no NAND writes, until proven

Following this project's existing safety pattern (`docs/reference/UBOOT_REVERSE_ENGINEERING.md` §4, §7 — NAND
mistakes are JTAG-only to recover from, SD mistakes are "pull the card out"):

1. **Serial console first.** Flash nothing — boot with the new binary as `UBOOT.BIN` on an SD card's
   p1 partition (same mechanism already proven for the existing raw-dump SD-boot path,
   Device Guide §6.0), monitor via the existing serial console setup (Device Guide §2.0). **Go/no-go:** does a
   U-Boot banner appear at all, with the expected version string? If it hangs or resets before any
   banner, DDR3 init (§4.1) is the prime suspect.
2. **Peripheral sanity checks at the U-Boot prompt** (interrupt autoboot): `nand info` (does it detect
   the same geometry as `env/uboot-env.txt` records — erasesize/oobsize/writesize?), `mmc list` / `mmc info`
   (does it see the SD card?), `fatload mmc 0:1 <addr> zImage` (can it actually read a file off p1?).
   Don't proceed past this step until all three work.
3. **Boot the actual kernel** using the SD-variant `CONFIG_BOOTCOMMAND` from §3 — same `zImage` and
   `root=/dev/mmcblk0pN rootfstype=ext4` SD-rootfs setup already used by `stock/build_bootable_sdcard.sh`
   and `env/sdboot_script.txt`. **Go/no-go:** does the kernel banner appear and does it get as far as
   mounting rootfs, matching the same checkpoint this project already uses for the existing raw-dump
   SD-boot path?
4. **Only after step 3 succeeds repeatedly and reliably** does it become worth thinking about a NAND
   boot variant (§3's `nand read`/`ubi.mtd` `CONFIG_BOOTCOMMAND`) — still SD-tested first (the kernel
   and rootfs stay on SD; only the *bootcmd logic* being tested changes to the NAND-read form), never
   flashed to the live device's NAND directly.

**Explicitly out of scope for this plan:** flashing this build to the Limcet P306's actual `S-Loader`/
`U-Boot`/`U-Boot_back` NAND partitions. That's a separate, later decision to make only after every step
above is confirmed working on real hardware over SD — consistent with this project's existing stance
(`docs/reference/UBOOT_REVERSE_ENGINEERING.md` §7) that NAND-side U-Boot changes need real testing headroom
before being trusted at all.


## uboot_build.md

# U-Boot Build Guide — ARK1668 Limcet P306 (Limcet P305)

## Boot Chain Overview

```
ROM Boot (IRAM)
  └─► Nboot.bin   (NAND offset 0x000000)  — SoC ROM loads this
        └─► Stepldr.bin (NAND 0x20000)    — initializes DDR3
              └─► UBOOT.BIN (SD card p1)  — loaded to 0x30000, jumped to
                    └─► Kernel (NAND/SD)
```

**Critical constraint:** Stepldr fully initializes DDR3 *before* jumping to `UBOOT.BIN`.
U-Boot must **not** re-run DDR/CPU low-level init — doing so corrupts the memory controller
and hangs the system (the "Starting Uboot → no console" symptom).

---

## Stock Binary Structure (Reverse Engineered)

The stock `uboot.bin` has an ARK-proprietary header embedded in the exception vector table
area. Discovered by comparing all available firmware dumps (Prado, P306, Holden):

| Source           | Magic      | Load     | Entry Point  | File Size  |
|------------------|------------|----------|--------------|------------|
| Prado dump       | 0x12345678 | 0x30000  | 0x00054ef8   | 0x0005bc88 |
| P306 firmware    | 0x12345678 | 0x30000  | 0x00055120   | 0x0005bee8 |
| Holden firmware  | 0x12345678 | 0x30000  | 0x0005507c   | 0x0005be2c |

### Header Layout (offsets from start of file)

```
0x00–0x1f  ARM exception vector table (reset + 7 exception branches)
0x20–0x3b  Exception handler address table (7 words)
0x3c       0x12345678  ← ARK magic (must be present for valid image)
0x40       0x00030000  ← Load address (constant across all variants)
0x44       <ep>        ← Entry point (RAM address of board_init_r / _main)
0x48       <ep>        ← Entry point duplicate
0x4c       <bss_end>   ← BSS end address in RAM (for BSS zeroing)
0x50       <filesize>  ← Exact size of u-boot.bin
0x54–0x5c  0x0badc0de  ← Padding sentinels
0x60+      ...         ← Real startup code begins here
```

This header is **not produced by the open-source U-Boot build**. It must be injected
post-build using `inject_ark_header.py`.

---

## Problems Found in Previous Compiled Binary

### Problem 1 — Missing ARK magic ❌
```
Compiled offset 0x3c = 0xdeadbeef   (balignl padding from vectors.S)
Stock    offset 0x3c = 0x12345678   (required ARK magic)
```

### Problem 2 — Exception stubs bloat the header ❌
```
Stock:    _start at file offset 0x060  (96 bytes of header, then code)
Compiled: _start at file offset 0x2e8  (744 bytes — full exception stubs included)
```
Without `CONFIG_SPL_BUILD`, `vectors.S` generates full exception handler stubs
(7 × `.align 5` = 32-byte stubs). The ARK header injection handles this — the EP
field in the header points to the actual entry point regardless of offset.

### Problem 3 — DDR re-initialization hangs the system ❌
`start.S` calls `cpu_init_cp15` → `cpu_init_crit` → `lowlevel_init` → DDR init.
Since Stepldr already initialized DDR, re-running this corrupts the memory controller.
**Fix:** `#define CONFIG_SKIP_LOWLEVEL_INIT` and `CONFIG_SKIP_LOWLEVEL_INIT_ONLY`.

### Problem 4 — Init stack pointer inside the binary ❌
```c
// OLD: resolves to 0x3c00, which is INSIDE the binary at 0x30000!
#define CONFIG_SYS_INIT_SP_ADDR \
    (CONFIG_SYS_SDRAM_BASE + 16*1024 - GENERATED_GBL_DATA_SIZE)
// = 0x00000000 + 0x4000 - ~256 = ~0x3c00  ← overlaps loaded image

// NEW: safely above the binary (~370KB loaded from 0x30000)
#define CONFIG_SYS_INIT_SP_ADDR  0x80000
```

---

## Source Code Changes Made

### `configs/ark1668_limcet_p305_defconfig`

Produces a **single flat binary** — no SPL, no split image:

```diff
 CONFIG_ARM=y
 CONFIG_SYS_L2CACHE_OFF=y
-CONFIG_SPL_LDSCRIPT="arch/arm/mach-arkmicro/armv7/u-boot-spl.lds"
 CONFIG_ARCH_ARKMICRO=y
 CONFIG_SYS_TEXT_BASE=0x30000
-CONFIG_SPL_GPIO_SUPPORT=y
-CONFIG_SPL_LIBCOMMON_SUPPORT=y
-CONFIG_SPL_LIBGENERIC_SUPPORT=y
-CONFIG_SPL_SERIAL_SUPPORT=y
-CONFIG_SPL=y
+CONFIG_SKIP_LOWLEVEL_INIT=y
 CONFIG_DEBUG_UART_BASE=0xe4200000
 ...
-# CONFIG_SPL_RAW_IMAGE_SUPPORT is not set
-CONFIG_SPL_NAND_SUPPORT=y
+# CONFIG_SPL_NAND_SUPPORT is not set
 ...
-CONFIG_ENV_IS_IN_NAND=y
+CONFIG_ENV_IS_NOWHERE=y
+# CONFIG_ENV_IS_IN_NAND is not set
```

**Why `CONFIG_ENV_IS_NOWHERE`?** The NAND env partition (`0x120000`) was written by the
stock binary with different BCH ECC parameters. Every boot printed 8× ECC errors before
falling back to defaults anyway. Since `uEnv.txt` on the SD card overrides everything
needed, there is no benefit to reading from NAND. `ENV_IS_NOWHERE` uses compiled-in
defaults immediately with no NAND access, no error spam.


> **Note:** `CONFIG_SKIP_LOWLEVEL_INIT` is a `#define`, not a Kconfig option in this
> U-Boot version. It is set directly in the `.h` config below. The defconfig entry
> serves as documentation only.

### `include/configs/ark1668_limcet_p305.h`

**Change 1 — Skip low-level init** (added near top of file):
```c
/* Skip low-level CPU/DDR init — Stepldr initializes DDR before jumping to
 * UBOOT.BIN at 0x30000. Re-running cpu_init_crit here would corrupt the
 * already-configured memory controller and hang the system. */
#define CONFIG_SKIP_LOWLEVEL_INIT
#define CONFIG_SKIP_LOWLEVEL_INIT_ONLY
```

**Change 2 — Fix init stack pointer** (replaced the ifdef block):
```diff
-#ifdef CONFIG_SPL_BUILD
-#define CONFIG_SYS_INIT_SP_ADDR   0xc0008000
-#else
-#define CONFIG_SYS_INIT_SP_ADDR \
-    (CONFIG_SYS_SDRAM_BASE + 16 * 1024 - GENERATED_GBL_DATA_SIZE)
-#endif
+/* Init stack — placed above the U-Boot binary (loaded at 0x30000, ~370KB).
+ * Previously was (SDRAM_BASE + 16K) = 0x3c00 which is INSIDE the binary! */
+#define CONFIG_SYS_INIT_SP_ADDR   0x80000
```

---

## Build Instructions

### Prerequisites

```bash
# Cross compiler (ARM hard-float)
sudo apt install gcc-arm-linux-gnueabihf binutils-arm-linux-gnueabihf

# Python 3 (for header injection)
python3 --version  # must be 3.6+
```

### Full Build Procedure

```bash
cd /home/osboxes/Downloads/linux-arkmicro/u-boot

# Step 1: Clean everything
make ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf- mrproper

# Step 2: Apply configuration (no-SPL flat binary)
make ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf- ark1668_limcet_p305_defconfig

# Step 3: Verify key settings
grep -E "^CONFIG_SPL\b|CONFIG_SKIP|CONFIG_SYS_TEXT_BASE" .config
# Expected:
#   # CONFIG_SPL is not set
#   CONFIG_SYS_TEXT_BASE=0x30000

# Step 4: Build
make ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf- -j$(nproc) 2>&1 | tee build.log

# Step 5: Confirm success
echo $?        # should be 0
ls -lh u-boot.bin u-boot
```

**Expected build outputs:**
- `u-boot` — ELF file (needed by injection script for EP + BSS addresses)
- `u-boot.bin` — Flat binary (no ARK header yet, ~370KB)
- `u-boot.map` — Link map (useful for debugging)

### Step 6: Automated SD Card Population (Recommended)

The main build script `stock/build_bootable_sdcard.sh` has been updated to fully automate U-Boot installation. When the `--new-uboot` flag is passed, it will:
1. Detect your freshly compiled `u-boot.bin` and the DTB file `ark1668_limcet_p305.dtb`.
2. Automatically run `inject_ark_header.py` on the raw `u-boot.bin` to produce a correctly formatted `UBOOT.BIN` in the `image/boot/` directory.
3. Mount the target device/image and copy `UBOOT.BIN` and `ark1668_limcet_p305.dtb` to Partition 1 (BOOT).
4. Auto-generate the correct `uEnv.txt` pointing to both the kernel and DTB.

To write directly to an SD card (e.g. `/dev/sdb`):
```bash
sudo stock/build_bootable_sdcard.sh --device /dev/sdb --new-uboot --new-kernel
```

To build a raw image file (`image/boot/sd_boot.img`):
```bash
stock/build_bootable_sdcard.sh --image image/boot/sd_boot.img --new-uboot --new-kernel
```

---

### Step 7: Manual Copy to SD Card (Fallback)

If copying manually, you must perform the header injection first to generate `UBOOT.BIN`:

```bash
# 1. Inject header (run from the u-boot build directory)
python3 /media/sf_GitHub/prado-firmware-reconstruction/inject_ark_header.py \
    u-boot.bin \
    UBOOT.BIN

# 2. Copy the three required boot files to SD card FAT partition (p1)
sudo cp UBOOT.BIN /mnt/sd/UBOOT.BIN
sudo cp /media/sf_GitHub/prado-firmware-reconstruction/image/boot/ark1668_limcet_p305.dtb /mnt/sd/ark1668_limcet_p305.dtb
sudo cp /media/sf_GitHub/prado-firmware-reconstruction/image/boot/uEnv.txt /mnt/sd/uEnv.txt
sudo sync && sudo umount /mnt/sd
```

---

## What `inject_ark_header.py` Does

Reads the companion ELF (`u-boot`) for entry point and BSS end, then writes
the ARK header fields into the flat binary at fixed offsets:

```
Binary offset 0x3c ← 0x12345678           (ARK magic)
Binary offset 0x40 ← 0x00030000           (load address, constant)
Binary offset 0x44 ← <ELF entry point>    (where _main lives in RAM)
Binary offset 0x48 ← <ELF entry point>    (duplicate)
Binary offset 0x4c ← <ELF BSS end addr>   (end of zero-init data in RAM)
Binary offset 0x50 ← <u-boot.bin size>    (exact file size)
```

The bytes at these offsets in the unpatched binary are `0xdeadbeef` / `0x0badc0de`
padding words from `arch/arm/lib/vectors.S` — safe to overwrite.

---

## Boot Verification

### ✅ Confirmed First Boot — 2026-07-09

```
Ark1680 SoC Remapped And DDR Init End . . .
Launch Stepldr...
NandStepLoader...
change_clk enable clock successful
SD get card RCA:0x%x
change_clk enable clock successful
Launch UBOOT rom sd...

U-Boot 2018.07-linux4ark_1.0 (Jul 09 2026 - 17:52:10 +1000)

DRAM:  64 MiB
NAND:  128 MiB
MMC:   ARK_MMC0: 0
Loading Environment from NAND...
!!Read Data err more than 8 bit and Group = 0 status:0x4
...
NAND read from offset 120000 failed -74
*** Warning - readenv() failed, using default environment

Failed (-5)
In:    serial
Out:   serial
Err:   serial
Hit space to stop autoboot:  0
=>
```

**All hardware detected correctly:**
- DRAM: 64 MiB ✓
- NAND: 128 MiB ✓
- MMC (SD card): ARK_MMC0 ✓
- UART console: In/Out/Err = serial ✓
- Full U-Boot shell available ✓

### NAND Environment ECC Error (non-fatal)

```
!!Read Data err more than 8 bit and Group = 0 status:0x4
NAND read from offset 120000 failed -74
*** Warning - readenv() failed, using default environment
```

**Root cause:** The U-Boot environment partition at NAND offset `0x120000` either:
- Was previously written with different BCH ECC parameters (from the stock binary)
- Is blank/erased (ECC returns all-0xFF which fails ECC decode)

**Impact:** None for now — default environment is sufficient to boot. U-Boot starts
and operates normally. The NAND env will need to be re-written (`saveenv`) once kernel
boot is confirmed working.

**NAND partition layout** (from `CONFIG_MTDPARTS_DEFAULT`):
```
0x0000000 - 0x0020000  (S-Loader,    128K)
0x0020000 - 0x00a0000  (U-boot,      512K)
0x00a0000 - 0x0120000  (U-boot_back, 512K)
0x0120000 - 0x0160000  (U-boot-Env,  256K)  ← env offset, ECC error here
0x0160000 - 0x01a0000  (arkdata,     256K)
0x01a0000 - 0x05a0000  (kernel,        4M)
0x05a0000 - ...        (rootfs,      106M)
```

### Troubleshooting — hanging after "Starting Uboot"

| Symptom | Likely Cause | Action |
|---------|-------------|--------|
| Hangs immediately | Wrong UART port | UART0 = `0xe4200000`, 115200 8N1 |
| Prints a few chars then hangs | Stack corruption | Raise SP addr to `0x100000` |
| Hangs at NAND init | NAND driver issue | Ignore NAND, check SD boot path |
| No output at all | `SKIP_LOWLEVEL_INIT` not active | Check: `xxd UBOOT.BIN \| head -6` — offset 0x3c must be `78 56 34 12` |

**Quick binary check:**
```bash
python3 -c "
import struct
with open('UBOOT.BIN','rb') as f:
    d = f.read(0x54)
print('magic   :', hex(struct.unpack_from('<I',d,0x3c)[0]))
print('load    :', hex(struct.unpack_from('<I',d,0x40)[0]))
print('ep      :', hex(struct.unpack_from('<I',d,0x44)[0]))
print('filesize:', hex(struct.unpack_from('<I',d,0x50)[0]))
"
```

---

## File Reference

| File | Location | Purpose |
|------|----------|---------|
| `ark1668_limcet_p305_defconfig` | `u-boot/configs/` | Build config (no-SPL, flat binary) |
| `ark1668_limcet_p305.h` | `u-boot/include/configs/` | Board config (SP addr, skip lowlevel) |
| `vectors.S` | `u-boot/arch/arm/lib/` | ARM vector table + exception stubs |
| `start.S` | `u-boot/arch/arm/cpu/armv7/` | CPU startup (lowlevel init — now skipped) |
| `spl_ark1668.c` | `u-boot/arch/arm/mach-arkmicro/` | SPL DDR init (NOT used in this build) |
| `inject_ark_header.py` | repo root | Post-build ARK header injection |
| `patch_uboot.py` | repo root | U-Boot environment variable patching |

---

## Build History / Attempt Log

| Date | Config | Result | Notes |
|------|--------|--------|-------|
| Earlier | SPL enabled, placed `u-boot.bin` | ❌ Hung after "Starting Uboot" | SPL not loaded; DDR re-init failed |
| 2026-07-09 | SPL removed, SKIP_LOWLEVEL_INIT, SP=0x80000, ARK header injected | ✅ **U-Boot console confirmed** | Full boot to prompt, DRAM/NAND/MMC detected |


### Build Output Comparison

| Field | Stock Prado | Our Build |
|-------|-------------|-----------|
| magic | `0x12345678` ✓ | `0x12345678` ✓ |
| load  | `0x00030000` | `0x00030000` |
| ep (board_init_r) | `0x00054ef8` | `0x0003fdd8` |
| bss_end | `0x001d6a78` | `0x00096498` |
| filesize | `0x0005bc88` (375,944 B) | `0x0005a840` (370,752 B) |
| _start offset | `0x60` (96 B header) | `0x2e8` (full stubs) |

The `_start` offset difference (0x60 vs 0x2e8) is expected — our build includes full
exception handler stubs because we're not building with `CONFIG_SPL_BUILD`. This is
harmless: Stepldr jumps to `0x30000` which hits the reset vector, which branches forward
to the actual startup code at `0x2e8`.

---

## Detailed Stock vs. Compiled U-Boot Subsystem Audit & Display Register Map

### 1. Stock Display Register Map & Ground-Truth Values

All display controller registers are mapped at `LCD_BASE` (`0xE0500000`), system clocks at `SYS_BASE` (`0xE4900000`), and backlight PWM registers at `PWM_BASE` (`0xE4B00000`).

#### Master Control & Timings (`LCD_BASE = 0xE0500000`)

| Register Offset | Name | Stock Ground-Truth Value | Purpose & Function |
| :--- | :--- | :--- | :--- |
| `0x00` | `rLCD_CONTROL` | `0x03600181` | Master LCD enable, interface format (RGB888 = 7), sync polarities, and layer enables (**Bit 8 = OSD2 enable**, **Bit 7 = OSD1 enable**). |
| `0x04` | `rLCD_TIMING1` | `0x001d0019` | Vertical timings: `VBP = 29` (`0x1d`), `VFP = 25` (`0x19`). |
| `0x08` | `rLCD_TIMING2` | `0x00100020` | Sync widths: `VSW = 16` (`0x10`), `HBP = 32` (`0x20`). |
| `0x0c` | `rLCD_TIMING3` | `0x00190036` | Horizontal timings: `HFP = 25` (`0x19`), `HSW = 54` (`0x36`). |
| `0x10` | `rLCD_TIMING4` | `0x00000001` | Active sync polarities (`IHS = 1`, `IVS = 1`, `IOE = 0`). |
| `0x2b0` | `rLCD_TV_CONTROL` | `0x0000000c` | TV Encoder & ITU656 matrix output mode (`TvoutType = 12`). |

#### OSD Layer Framebuffers (`LCD_BASE = 0xE0500000`)

Stock U-Boot pre-populates two OSD layers at fixed physical RAM locations **above the kernel's `mem=180M` ceiling** (`0x0b400000` = 180MB):

| Layer | Register Offsets | Stock Config Values | Physical Address & Resolution |
| :--- | :--- | :--- | :--- |
| **OSD1** (Boot Splash) | `0x18` (CTL)<br>`0x1c` (SIZE)<br>`0x20` (ADDR) | `CTL = 0x002320ff`<br>`SIZE = 0x001e0320`<br>`ADDR = 0x0b400000` | Address: **`0x0b400000`** (180 MB)<br>Resolution: 800 × 480 (`0x0320` × `0x01e0`) |
| **OSD2** (DirectFB UI) | `0x28` (CTL)<br>`0x2c` (SIZE)<br>`0x30` (ADDR) | `CTL = 0x002320ff`<br>`SIZE = 0x001e0320`<br>`ADDR = 0x0be00000` | Address: **`0x0be00000`** (190 MB)<br>Resolution: 800 × 480 (`0x0320` × `0x01e0`) |

*Note: Unpatched compiled U-Boot left OSD2 disabled (`0x00000000`), causing the stock kernel's `open /dev/ark_display` to crash on direct boot because the vendor kernel driver expects OSD2 to be pre-initialized by U-Boot.*

#### System Clocking & Gating (`SYS_BASE = 0xE4900000`)

| Register Offset | Name | Stock Value | Function |
| :--- | :--- | :--- | :--- |
| `0x54` | `rSYS_LCD_CLK_CFG` | `0x00000b01` | LCD Pixel Clock Config: Source = `SYSPLL` (330 MHz), `CLKDIV1 = 11` (`0x0b`), `CLKDIV2 = 1`. |
| `0x40`–`0x7c` | `CLK_EN` blocks | `0xffffffff` | Unconditional clock gating enables for AHB, APB, AXI, and LCD DMA channels. |

#### PWM Backlight Control (`PWM_BASE = 0xE4B00000`)

| Register Offset | Name | Stock Value | Function |
| :--- | :--- | :--- | :--- |
| `0x10` | `rPWM_ENA1` | `0x00000001` | Enables PWM Channel 1 for LCD Backlight. |
| `0x14` | `rPWM_DUTY1` | `0x0000001e` | Duty cycle value (`30` / `0x1e`, matching `backlight=30` env var). |
| `0x18` | `rPWM_CNTR1` | `0x000000ff` | PWM counter period (`255`). |

---

### 2. C Implementation in Compiled U-Boot Source

The display pre-initialization is implemented in `board/arkmicro/ark1668_limcet_p305/ark1668_display_cfg.c` under `ark_display_init()`:

```c
/* Location: linux-arkmicro/u-boot/board/arkmicro/ark1668_limcet_p305/ark1668_display_cfg.c */

void ark_display_init(int screen_id)
{
	struct screen_info *screen = &screens[screen_id];
	int interlace;
	
	/* Enable AHB/AXI/PER clocks for display pipeline */
	rSYS_AHB_CLK_EN |= 1 << 8;
	rSYS_AXI_CLK_EN |= 1 << 1;
	rSYS_PER_CLK_EN |= 1 << 4;

	/* Apply arkdata.ini LCD timing overrides from SD FAT partition if present */
	arkdata_apply_lcd_timing(screen);
	screen_info_show(screen);

	g_screen_info = screen;
	memset(&g_display_para, 0, sizeof(g_display_para));
	memcpy(&g_display_para.screeninfo, screen, sizeof(struct screen_info));
	
	ark_backlight_config_f(screen->screen_id);
	ark_display_initialize_port(screen);
	interlace = is_interlace_tvenc(screen);        

	/* Pre-configure OSD1 Layer (Boot Splash) */
	ark_osd_en_layer(OSD1_LAYER, 0);

	/* Pre-configure OSD2 Layer (DirectFB UI Framebuffer @ 0x0be00000 / 190MB) */
	rLCD_OSD2_SIZE = 0x001e0320;   /* 800x480 */
	rLCD_OSD2_ADDR = 0x0be00000;   /* Fixed physical address outside kernel RAM */
	rLCD_OSD2_CTL  = 0x002320ff;   /* Enabled + format/order matching stock */
	ark_osd_en_layer(OSD2_LAYER, 1);

	if (IS_TVENC_SCREEN(screen) && interlace) {
		ark_set_osd_frame_mode(OSD2_LAYER, 1);
	} 

	/* Set TV Encoder / ITU656 matrix output mode (TvoutType = 12) */
	rLCD_TV_CONTROL = 0x0000000c;

	/* Configure PWM Backlight (Duty = 30) */
	ark_backlight_config(screen->screen_id);
}
```

---

### 3. Comprehensive Subsystem Comparison Table

| Subsystem | Stock U-Boot 2012.10 | Compiled U-Boot 2018.07 | Status / Resolution |
| :--- | :--- | :--- | :--- |
| **OSD1 Framebuffer** | `0x0b400000` (180 MB) | `0x0b400000` (180 MB) | **Identical** |
| **OSD2 Framebuffer** | `0x0be00000` (190 MB) | `0x0be00000` (190 MB) | **Identical** (Pre-initialized in `ark_display_init`) |
| **LCD Master Control** | `rLCD_CONTROL = 0x03600181` | `rLCD_CONTROL = 0x03600181` | **Identical** |
| **TV Encoder Output** | `TvoutType = 12` (`rLCD_TV_CONTROL = 0x0c`) | `TvoutType = 12` (`rLCD_TV_CONTROL = 0x0c`) | **Identical** |
| **Pixel Clock Frequency** | 330 MHz (`CLKDIV1 = 11`) | 330 MHz (`CLKDIV1 = 11`) | **Identical** |
| **NAND Sector / ECC Mode** | 1024-byte sector, 7-bit BCH (13 bytes of code) (`switchecc 2`) | `switchecc 2` command implemented | **Identical** |
| **ARM Boot ATAGS Pointer** | Valid pointer at `bi_boot_params` | `#define CONFIG_SYS_BOOTPARAMS_LEN SZ_4K` set | **Identical** (Resolved vector table crash at `0x0`) |
| **Scratch RAM Window** | Fixed physical addresses (`> 180 MB`) | Constrained to U-Boot SDRAM window (`< 64 MB`) | **Resolved** (Prevents RAM corruption) |
| **ARK Header Injection** | 96-byte Stepldr header (`0x12345678`) | Injected via `build_tools/inject_ark_header.py` | **Identical** |

---

### 4. USB Boot & Splash Safeguards (2026-09-30)

Occasional hangs on the "Booting USB" splash screen were investigated and resolved:

1. **Defensive USB Mass Storage Check before Splash Change**:
   - *Problem*: `do_bootusb()` unconditionally swapped the screen to `bootlogofile bootlogo_usb.raw` even when `usb start` scanned 0 storage devices. If no USB stick was connected, the system remained permanently displaying "Booting USB" while falling through or wedging.
   - *Fix*: Added `blk_get_devnum_by_type(IF_TYPE_USB, 0)` validation in `board/arkmicro/ark1668_limcet_p305/ark1668_boot_cmds.c`. If no valid block device descriptor exists (`!usb_desc || usb_desc->type == DEV_TYPE_UNKNOWN`), `do_bootusb()` immediately bails out with an informative message without altering the current display logo.

2. **SD Card Latency Fallback**:
   - *Problem*: On cold power-on, initial SD card read latency could cause a transient failure of `fatload mmc 0:1 ${loadaddr} uEnv.txt`. When this occurred, U-Boot fell past `uenvcmd` into `bootusb`.
   - *Fix*: In `include/configs/ark1668_limcet_p305.h`, `CONFIG_BOOTCOMMAND` now defensively retries `fatload mmc 0:1 ${loadaddr} uEnv.txt || fatload mmc 0:1 ${loadaddr} uEnv.txt`.

3. **Orderly Boot Medium Fallback**:
   - *Problem*: The previous autoboot fallback chain was `if bootusb; then true; else run nandboot; fi;`. If `uenvcmd` was absent or bypassed, it attempted USB boot, and on failure skipped straight to `nandboot` (ignoring the SD card kernel).
   - *Fix*: Updated fallback to `if bootusb; then true; elif bootmmc; then true; else run nandboot; fi;`, ensuring an unbootable/missing USB stick falls back to SD card boot (`bootmmc`) before falling back to stock NAND.

4. **Kconfig Choice Default Resolution**:
   - *Problem*: `drivers/video/arkmicro/Kconfig` had an invalid `default y` within a choice item (`config VIDEO_ARKMICRO_ARK1668E`), causing `syncconfig` to abort in newer Kconfig tools.
   - *Fix*: Moved the default selection to the `choice` block (`default VIDEO_ARKMICRO_ARK1668E`) and removed the item-level default.

5. **USB Controller Left Running After a Failed `bootusb`** (2026-11-13, linux-arkmicro `fc5ea5af6`):
   - *Problem*: `do_bootusb()`'s failure returns (USB start failed, no mass-storage device, kernel/DTB load failed) left U-Boot's musb driver active, then autoboot booted a kernel via `bootmmc`/`nandboot` in that state -- the condition `boot_from_block_dev()`'s own comment documents as hanging the kernel's musb-hdrc probe. Most likely with a non-storage device such as a wired-CarPlay phone in the port.
   - *Fix*: `usb stop` before every failure return (the success path already stopped USB before `bootz`).

### Boot-loop fallback and kernel-handoff watchdog (2026-11-13, linux-arkmicro `4b973489e`)

Previously both were dead: `bootcheck` stored its counter with `env_save()` under `CONFIG_ENV_IS_NOWHERE` (nothing persisted), and vendor `announce_and_cleanup()` (`arch/arm/lib/bootm.c`) stopped the watchdog at "Starting kernel". The SD card's generated `uEnv.txt` also booted with a raw `bootz` from `uenvcmd`, bypassing `bootcheck` entirely.

- **Boot counter in DRAM**: a `{magic, count, ~count}` record at physical `0x0EFFF000` (just under 240MB -- outside kernel `mem=180M`, U-Boot's relocation, the OSD1/OSD2 carve-outs, JPEG/reversingtrack buffers and stock's 240-256MB LCDC carve-out). It survives watchdog (warm) resets and is lost on power-cycle. An invalid record reads as zero attempts, so a retention problem can only disable the fallback, never trigger it spuriously.
- **Clearing**: rcS (`image/rootfs/etc/rc.d/rcS`) writes 0 there with `devmem` 30s after boot if `custom_ui` is running; `bootnand` clears it too. After `bootlimit` (default 3) consecutive unconfirmed attempts, autoboot goes straight to `nandboot` (stock).
- **Watchdog into our kernel**: `bootmmc`/`bootusb` re-arm a fresh 20s before `bootz` and keep it running into the kernel; the built-in `ark_wdt` driver reprograms it at probe (~1s) and rcS's `watchdog -t 5 -T 15` feeds it. The stock kernel (`nandboot`) and any raw `bootz` keep the original stop-at-handoff behavior.
- **`uEnv.txt`** (generated by `image/build.sh`): now `bootargs_common=... ro ...`, `mmcroot=/dev/mmcblk0p2`, `uenvcmd=bootcheck && bootmmc` (dropped on 2026-12-24, so the built-in USB, SD, stock order applies). **Existing SD cards keep their old `uEnv.txt` (raw `bootz`, no fallback) until the card is rebuilt or the file is edited by hand.** The old static-rootfs script (`stock/build_bootable_sdcard.sh`) is deliberately unchanged -- its rcS doesn't clear the counter.

**Not hardware-tested yet.** Suggested test, on the bench or with serial console access:
1. Normal boot: serial shows `[bootcheck] bootcount=1`, and ~30s after boot `rcS: boot confirmed ...` appears in the console log.
2. Warm-reset retention: within 30s of boot run `reboot` -- the next boot should show `bootcount=2` (if it shows 1, DRAM isn't retained across that reset and the fallback can't work).
3. Fallback: boot with a deliberately broken rootfs/kernel on a spare card (or `reboot` three times inside 30s) -- the 4th attempt should print `bootlimit exceeded -- going straight to nandboot` and boot stock.
4. Early-kernel-hang coverage: a kernel that hangs before `ark_wdt` probes should now reset after ~20s instead of hanging.




