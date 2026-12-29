# tools/

Diagnostic and on-device utility tools — background doc for [Device Guide §12.0 Device
Access](../docs/guide/DEVICE_GUIDE.md#120-device-access).

Two kinds of thing live here:

- **On-device tools**, one directory each with its own `README.md`: static ARM binaries and shell
  wrappers with no dependency on the rest of the root filesystem, so they work even while something
  else is broken. Both image builders install them into `/usr/bin`.
- **Host-side scripts**, listed at the end: for the companion microcontroller and for analysing
  stock binaries. They never go into an image.

## I2C / GPIO / pinmux

| Tool | Purpose |
|------|---------|
| `build-bluez.sh` | Builds the image's Bluetooth programs (BlueZ 5.88) |
| `build-busybox.sh` | Builds the image's BusyBox (1.38.0) |
| `cpu-report.py` | Shows what used the processor, from a development image's recording |
| `i2c-scan` | Scan I2C buses for ACKing devices |
| `i2c-dump` | Dump registers off a specific I2C address |
| `apple-chip` | Checks that Apple's authentication chip answers (bus 0, `0x11`), which CarPlay needs. Reads its version only. `carplay-sidecar --check` also signs with it |
| `i2c-write` | Raw single-register I2C write, bypassing any kernel driver bound to that address |
| `i2c-read-raw` | Plain multi-byte I2C read — no register-address write phase, no repeated start |
| `i2c-gpio-bruteforce` | Bit-bangs every candidate pin pair as SCL/SDA to find a chip's real wiring when the DTS assignment is wrong |
| `gpio-i2c-probe` | Bit-bang GPIO/I2C probing, independent of the kernel's own i2c-gpio driver |
| `pin-dump` | Live SoC pinmux register dump, cross-checked against the pinctrl driver's table |
| `pin-force` | Forces an ARK1668 LCD RGB888 data pin into GPIO mode at a specific level (or restores it), via raw register writes |
| `pinmux-watch` | Tight-loop poller for the LCD RGB888 pad-mux registers, to catch a live function-select change in the act |

## Display / video

| Tool | Purpose |
|------|---------|
| `ui-screenshot` | On a PC: draws the System Information page for the README, with the interface's own code |
| `lcd-test` | Raw `/dev/fb0` framebuffer test — info dump, then cycles fills/bars/gradient |
| `fb-scan` | Locates solid-color rectangles in the live framebuffer and predicts the correct color for near-black cells |
| `fb-alpha-test` | Paints labeled bands into `/dev/fb0` to determine the LCDC OSD1 layer's real alpha-blend/channel-order behavior |
| `lcdc-regdump` | Dumps every named ARK1668 LCDC register by name, for stock-vs-build diffing |
| `mem-dump` | Hex-dumps physical memory via `mmap()`'d `/dev/mem` — reaches DMA carve-out regions `dd`/`/dev/mem` reads can't |
| `mem-fill` | Write-side companion to `mem-dump` — fills a physical memory range with a repeating pattern |

## Touch / MCU / misc hardware

| Tool | Purpose |
|------|---------|
| `ark1680-ts-test` | ARK1680 resistive-ADC touchscreen driver diagnostic — register dump + evdev event watcher |
| `check_loader_reads_image.py` | Runs the factory loader's own code against an image: would the box start from this card? Needs the `unicorn` Python package |
| `mcu-handshake` | Native C reimplementation of the MCU UART handshake protocol |
| `dmesg` | Static util-linux `dmesg` — timestamps/facility-decoding/color that BusyBox's built-in applet lacks |
| `e2fsprogs-static` | Static `e2fsck`/`mke2fs` (+ `fsck.ext4`/`mkfs.ext4` symlinks) — real ext2/3/4 fsck/format, absent from both Buildroot's defconfig and BusyBox's own applets; backs the `/data` (p3) resilience plan |
| `strace` | Upstream syscall tracer (static build) |
| `audio-test` / `touch-selftest` / `uart-test` / `bt-test` / `usb-test` / `mmc-test` | Automated pass/fail wrapper scripts, one per subsystem |
| `rtk-hciattach-test` | The old Bluetooth loader, `rtk_hciattach`. Not in the image: the kernel's `hci_uart` does this now |
| `hci-updown` | Turns `hci0` on or off and shows its state. Used by `bluetooth-chip` |

## General shell utilities

Not diagnostic-specific, but this rootfs's busybox lacks them:

| Tool | Purpose |
|------|---------|
| `nano` | Text editor, for editing config/log files directly on the device |
| `less` | Proper pager (busybox only has a bare `more`) |
| `htop` | Interactive process/CPU/memory viewer |
| `tmux` | Terminal multiplexer — sessions survive a dropped serial/telnet connection |
| `gdbserver` | Live remote debugging — attach a host `gdb`/`gdb-multiarch` over TCP for real register/stack/memory state, instead of reconstructing it from a post-mortem minidump and disassembly (see `docs/reference/AUDIO_SUBSYSTEM_INVESTIGATION.md` for exactly the kind of investigation this replaces) |
| `nss-stub` | Static-linkage NSS stub object linked into `nano`/`htop`/`tmux`/`gdbserver` and busybox itself — see [Static ARM+glibc NSS crash workaround](nss-stub/README.md) |

`nano`/`less`/`htop`/`tmux` are linked against a static `ncurses` build with
`vt100`/`linux`/`xterm`/`ansi` terminal descriptions compiled directly in, since this rootfs has
no terminfo database — the serial console's `TERM=vt100` (`/etc/inittab`) is covered. `tmux`
additionally links a static `libevent`. Both persisted in the separate `linux-arkmicro` repo
(`buildroot-external/arm-static-libs/`) so future tool builds don't need to rebuild them from
source.

## Host-side scripts

Run on a dev machine, not on the device:

| Tool | Purpose |
|------|---------|
| `msncore_analyze.py` | Deconstructs the `MsnCoreApp` Qt UI binary using its unstripped sibling build's symbol table, for targeted patching |
| `rcc_extract.py` | Extracts a Qt binary resource bundle (`.rcc`) to a directory |

### Microcontroller (STM32F105)

Most of these drive a **bench board** through a Pico debug probe and OpenOCD. Read
[`docs/mcu/`](../docs/README.md#microcontroller-stm32f105) before pointing any of them at a car.

| Script | Purpose |
|------|---------|
| `run_mcu_in_ram.py` | Bench board: run our MCU firmware, or the factory app (`--factory`), from the chip's memory, leaving its flash alone |
| `compare_mcu_firmware.py` | Bench board: run both from memory with the same events and compare every pin and chip setting (`--power`: power saving) |
| `vehicle_snapshot_readonly.py` | **Car, read-only.** One-attach snapshot of CAN filters, peripherals and SRAM |
| `flash_live_vehicle.sh` | **Car, erases the chip.** Guarded RDP-unlock reflash (uses `flash_live_safe.tcl`) |
| `run_bench_end_to_end_test.py` | Bench: factory boot, UART update to the clean-room app, restore, park |
| `mcu_update_sender.py` | Sends a firmware image over UART with the factory update protocol |
| `test_mcu_update_interrupted.py` | Bench board: cuts updates off at different points and checks that a new one always works |
| `mcu_bench_power_cut.sh` | Bench board: switches the MCU off for 2 s over the probe, also when read-protected |
| `mcu_ymodem_sender.py` | Sends a firmware image over UART with YMODEM |
| `verify_mcu_reconstruction.py` | Offline audit of the reconstructed factory images |
| `patch_factory_app_live.py` | Rebuilds the factory application from the raw car dump |
| `patch_factory_bootloader_live.py` | Rebuilds the factory bootloader from the raw car dump |
| `patch_factory_dump.py`, `patch_silicon_dump.py` | Earlier-generation dump reconstruction |
| `stm32f1_extractor_fixed.py`, `stm32f1_dma_dump.py` | Flash read-out experiments on a read-protected chip |
| `openocd.py`, `pico_stm32.cfg` | OpenOCD control library and probe configuration |
| `pico_stm32_vehicle_readonly.cfg` | Probe configuration for a chip in the car |
| `test_*.py`, `rigorous_factory_test.py` | Bench hardware-in-the-loop, protocol, failure-mode and soak tests |
| `diagnose_bootloader_hang.py`, `inspect_block.py` | One-off diagnostics from the bootloader-hang investigation |
| `test_bd37033_*.tcl`, `run_rigorous_tests.tcl` | OpenOCD scripts used by the bench tests |
| `mcu_builder/` | Disassemble, patch and package `can_app.bin` images |
| `can-sniffer/` | Records the car's CAN messages through the MCU, listening only, without flashing. Works on the bench board, not tried in the car yet |
| `stm32f1-firmware-extractor/` | Exception-vector flash extraction |
