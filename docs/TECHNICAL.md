# Technical reference

What this project has found out about the Limcet P305/P306 box: the hardware, the stock software,
and why our version is built the way it is.

This page holds the **conclusions**. Each section ends with links to the investigations behind it,
which are long, partly historical, and sometimes wrong in their early parts. **If one of them
disagrees with this page, check the date and the code before trusting either.**

To use, build or change the software you don't need this page. Start with
[How it works](HOW_IT_WORKS.md).

**Contents:** [Hardware](#1-hardware) · [Memory and addresses](#2-memory-and-addresses) ·
[Pins](#3-pins) · [Boot chain](#4-boot-chain) · [Internal flash](#5-internal-flash) ·
[Display and video](#6-display-and-video) · [Reversing camera](#7-reversing-camera) ·
[Sound](#8-sound) · [Bluetooth, Wi-Fi and USB](#9-bluetooth-wi-fi-and-usb) ·
[Microcontroller](#10-microcontroller) · [CAN bus](#11-can-bus) · [Kernel](#12-kernel) ·
[Stock software](#13-stock-software) · [Disproved theories](#14-disproved-theories) ·
[Open questions](#15-open-questions)

## 1. Hardware

The box fits between the factory head unit and its screen, and taps the car's wiring. Board
`DC_LIMCET_MB_REV_003`.

| Part | What it is | Notes |
|---|---|---|
| Main processor (SoC) | ArkMicro ARK1668, ARM Cortex-A5 | Stock software calls it ARK1680. Same chip |
| Memory | 256 MB DDR3 | Linux gets 180 MB; see [section 2](#2-memory-and-addresses) |
| Internal flash | Toshiba TC58BVG0S3HTA00, 128 MB NAND | On a soldered module |
| Microcontroller (MCU) | STM32F105RBT6, Cortex-M3, 128 KB flash, 64 KB RAM | Firmware `Limcet-V1.0-1302` |
| CAN transceiver | NXP TJA1042 | Wired to the MCU, not the SoC |
| Bluetooth | Feasycom module (marked FSC-BT8251 V1.1, configured as BW121) with a Realtek RTL8761B | On UART5 |
| Wi-Fi | Realtek RTL8811CU | On internal USB, not SDIO |
| Camera decoder | RN6752 | Analogue camera to ITU-656 digital video |
| Sound processor | Rohm BD37033FV | Controlled by the MCU only |
| Video decoder | Hantro `hx170dec`, inside the SoC | Used by `video-decoder`, through the kernel's open Hantro driver |
| Graphics processor | Vivante, inside the SoC | Not used, and our kernel has no driver for it |
| Panel | 800×480, 24-bit RGB, through adapter `DC_FUJITSU_CON96P_REV_002` | Belongs to the factory head unit |

Evidence: [component details and block diagrams](reference/HARDWARE_ARCHITECTURE.md) ·
[board analysis and photos](../hardware/BOARD_ANALYSIS.md) ·
[SoC identity](reference/HARDWARE_AND_SOC_REFERENCE.md)

## 2. Memory and addresses

### RAM

| Physical address | Used for |
|---|---|
| `0x00000000`–`0x0B3FFFFF` (0–180 MB) | Linux. Set by `mem=180M` in the kernel command line |
| `0x0B400000` (180 MB) | Menu layer (OSD1). U-Boot's logo uses the same buffer, so the handover doesn't flicker |
| `0x0BE00000` (190 MB) | Second menu layer (OSD2) |
| `0x0EFFF000` (just under 240 MB) | U-Boot's start counter |

The device tree says 128 MB. That's wrong but harmless, because `mem=180M` overrides it: the
kernel reports 184320K. U-Boot prints `DRAM: 180 MiB` because it hides the top 76 MB.

### Peripherals

24 of the 26 addresses in the vendor's device tree were also found in the stock kernel binary.
That's the main evidence that ARK1668 and ARK1680 are the same chip.

| Block | Address | Block | Address |
|---|---|---|---|
| DMA | `0xe0000000` | Pin control, system registers | `0xe4900000` |
| USB0 / USB1 | `0xe0100000` / `0xe0400000` | Timer / watchdog / RTC | `0xe4a00000` / `0xe4b00000` / `0xe4c00000` |
| JPEG / video decoder | `0xe0200000` / `0xe0900000` | PWM | `0xe4d00000` |
| Display controller | `0xe0500000` | GPIO banks 0–3 | `0xe4600000`, then every `0x20` |
| Interrupt controllers | `0xe0b00000`, `0xe0c00000` | I²C0 (DesignWare) | `0xe4300000` |
| GPU (IRQ 32) | `0xe0f00000` | Touch ADC (unused here) | `0xe4500000` |
| Audio out / in | `0xe4000000` / `0xe8200000` | SD card / second MMC | `0xec400000` / `0xec800000` |
| L2 cache | `0x70000000` | NAND | `0xec000000` |

### Serial ports

| Port | Address | Linux device | Connected to |
|---|---|---|---|
| UART0 | `0xe4200000` | `ttyS0` | Console header, 115200 8N1 |
| UART4 | `0xe4f00000` | `ttyHS0` | Microcontroller, **38400** 8N1 |
| UART5 | `0xe4800000` | none (`ttyHS1` before) | Bluetooth, 1.5 Mbps, H5 protocol |
| UART1–3 | `0xe4e00000`, `0xe8000000`, `0xe8100000` | | Not used by `custom_ui` |

Evidence: [HARDWARE_AND_SOC_REFERENCE](reference/HARDWARE_AND_SOC_REFERENCE.md)

## 3. Pins

GPIO and pin numbers are the same: bank × 32 + offset.

| Pins | Function |
|---|---|
| 2–25 | LCD colour: r0–r7, g0–g7, b0–b7 |
| 26–29 | LCD enable, clock, vsync, hsync |
| 39–52 | NAND |
| 62–63 | Console |
| 64–69 | UART1–3 |
| 70–71 | I²C0 |
| 72–75, 77–78, 128–129 | LVDS, inactive on this board |
| 79, 80 | PWM1 (backlight), PWM2 |
| 81 | LCD power |
| 82–84, 127, 130 | I²S audio |
| 91 | Bluetooth enable |
| 97–99 | SPI |
| 119–120, 123–124 | UART4 (microcontroller), UART5 (Bluetooth) |

Other GPIOs in use: 0 resets the camera decoder, 1 and 76 are USB ID, 117 and 126 are USB power.

**The conflict to know about.** The camera decoder's I²C bus is on GPIO 2 and 3, which are also
LCD r0 and r1. A second I²C bus on GPIO 9 and 121 took LCD r7. Using either one turned the screen
red. The fix has two parts: the second bus is disabled in the device tree, and the display driver
takes its pins back about a second after start. The cost is that Linux can't talk to the camera
decoder after that.

**Don't probe pins blindly.** `MUX UNCLAIMED` in debugfs doesn't mean a pin is free: the console,
NAND and SD card never show up there. Pins 85–90, 92–96, 100–116, 118, 121–122 and 125 are
unidentified. The SD card was corrupted during a scan of this range in July 2026, and the cause was
never found.

Evidence: [pin list](reference/HARDWARE_AND_SOC_REFERENCE.md) ·
[LCD and I²C conflict](reference/DISPLAY_SUBSYSTEM.md)

## 4. Boot chain

```mermaid
flowchart LR
    ROM["Boot ROM<br/>in the SoC"] --> N["Nboot<br/>NAND 0x0"] --> S["Stepldr<br/>starts the RAM"]
    S -->|"UBOOT.BIN on the card"| U["Our U-Boot<br/>2018.07"]
    S -->|"no card"| F["Stock U-Boot<br/>2012.10, from NAND"]
    U --> K["Linux 6.18.71"]
    U -->|"3 failed starts"| F2["Stock kernel, from NAND"]
    F --> F2
```

- **Nboot must never be overwritten.** Damage there needs JTAG to repair.
- **Stepldr** looks for `UBOOT.BIN` on the card's first FAT partition. It only accepts a file with
  a 96-byte ARK header (magic `0x12345678`), which `build_tools/inject_ark_header.py` adds. This is
  what makes a normal install possible without touching internal flash.
- **`UBOOT.BIN` must be the first file written to that partition.** Stepldr compares only the first two entries of the
  root folder, and the volume name takes the first. Images 1.0.0 and 1.0.1 had it at entry 18, so the box ignored the card.
- **Three programs choose what to start, each with its own order:**

  | Program | Order | USB? |
  |---|---|---|
  | Factory loader (Stepldr) | microSD, then internal flash | No |
  | Stock U-Boot | internal flash (`bootcmd=run nandboot`) | Has the commands, doesn't start from it by itself |
  | Our U-Boot | USB, then microSD, then internal flash | Yes. A `uenvcmd=` line in `uEnv.txt` on the card overrides it |

- **Stepldr contains a routine to load U-Boot from USB, but nothing calls it.** Its messages, such as
  `Launch UBOOT from usb...`, are in the file and have never appeared in a log.
- **Our U-Boot** corrects the device tree's panel settings from `arkdata.ini` before starting Linux.
- **ext4 must be made without `64bit` and `metadata_csum`.** Stock U-Boot and the stock kernel
  can't read it otherwise.
- The watchdog's prescaler must be a power of two. The vendor driver got this wrong, in both U-Boot
  and Linux, and so never reset the box.

Evidence: [U-Boot reverse engineering](reference/UBOOT_REVERSE_ENGINEERING.md) ·
[U-Boot guide](guide/UBOOT_BUILD_GUIDE.md) · how it works now: [Startup](system/startup.md)

**The serial console picks up noise.** In three of six recordings from the car (December 2026), the port had 68,000 to 146,000
interrupts in the first 75 seconds or so, against 5,000 to 9,000 in the others. The root shell there answered
each character, and in the worst one used 10 seconds of processor time. It isn't known yet whether it's electrical noise or the box
hearing its own output. `serial-shell` now sends nothing back, and gives a shell only after the word `console`.

## 5. Internal flash

`custom_ui` never writes it. Layout, from a live box:

| # | Name | Offset | Size |
|---|---|---|---|
| 0 | S-Loader (Nboot, Stepldr) | `0x0000000` | 128 KB |
| 1, 2 | U-Boot, and a second copy | `0x0020000`, `0x00A0000` | 512 KB each |
| 3 | U-Boot environment | `0x0120000` | 256 KB |
| 4 | arkdata (panel settings) | `0x0160000` | 256 KB |
| 5 | Kernel | `0x01A0000` | 4 MB |
| 6 | Root filesystem (UBIFS) | `0x05A0000` | 106 MB |
| 7 | User data | `0x6FA0000` | 6 MB |
| 8, 9 | Boot logo, boot animation | `0x75A0000`, `0x7620000` | 512 KB, 3 MB |
| 10 | Reversing guide lines (`RSTK` format, 100 steering positions) | `0x7920000` | 3 MB |
| 11 | Unicode tables | `0x7C20000` | 256 KB |

Error correction is 7-bit BCH over 1024-byte sectors, 13 bytes of code each. A wrong error-correction layout in the
vendor's Linux driver made it report 417 good blocks as bad. That's fixed, and the driver no longer
writes a bad-block table to flash by itself.

Evidence: [PARTITION_LAYOUT](reference/PARTITION_LAYOUT.md)

## 6. Display and video

**Panel timing** (`image/boot/arkdata.ini`):

| | Active | Front porch | Sync | Back porch |
|---|---|---|---|---|
| Horizontal | 800 | 25 | 54 | 32 |
| Vertical | 480 | 25 | 16 | 29 |

Pixel clock: 330 MHz ÷ 11 = 30 MHz.

**Layers.** The controller has five, numbered the same as their framebuffer devices:

| Layer | Device | Used for |
|---|---|---|
| 0, OSD1 | `/dev/fb0` | `custom_ui` menus |
| 1–2, OSD2 and OSD3 | `/dev/fb1`, `/dev/fb2` | Not used by `custom_ui` |
| 3, Video 1 | `/dev/fb3` | TV output in the vendor's camera driver |
| 4, Video 2 | `/dev/fb4` | Android Auto video **and** the reversing camera |

**Android Auto video** is H.264, decoded by the Hantro block. The decoded picture's physical
address goes straight to the display controller, so no pixels are copied. The two calls that matter
on `/dev/fb4` are `0x403c4f27` (set the window) and `0x40104f2a` (show this address). The format is
`0x11`, YUV420 with the two colour channels interleaved.

**What was wrong in the vendor's kernel:** those calls were missing or incomplete, Video 2's pixel
format was never set (green tint), the scaler ran when it shouldn't (crosshatch pattern), and the
transparent colour on OSD1 was off (black screen).

Evidence: [DISPLAY_SUBSYSTEM](reference/DISPLAY_SUBSYSTEM.md) ·
[stock driver, decompiled](reference/ARK_DISP_STOCK_DECOMPILATION.md) · how it works now:
[Screen](system/screen.md)

### Decoding H.264

`video-decoder` uses the kernel's own Hantro driver (`verisilicon`, GPL), to which our kernel patches add this
chip. That driver decodes one picture at a time and must be told everything about it, so `video-decoder` reads
the H.264 headers and tracks the reference pictures itself. Nothing closed is involved. Until December 2026 it
used the vendor's `libmfc.so`.

**It works in the car** (25 December 2026, short sessions). On a PC, its header reading and reference tracking
match FFmpeg's ([tests](../custom_ui/video_decoder/test/Makefile)). Pictures are shown in the order they arrive,
which suits the Baseline video phones send but not B pictures.

**The chip sometimes ignores a register write.** In the car, registers 18, 20, 22, 24 and 26 (reference pictures) once kept
their old values, in about 80 seconds of video. The driver reads every register back before each picture and
writes it again if needed, so the picture was right. [OpenP2000](https://github.com/gozmanyoni/OpenP2000), for another
ARK1668 head unit, had seen up to two thirds of the pictures go wrong with the plain driver, and cured it by
recording the writes and pausing before each start.

By their notes, this chip also lacks the reset register the standard driver uses on a decoder that hangs. Ours sends the
decoder's abort bit instead, as the chip maker's GPL driver does (`VDEC_DIR_ABORT`). That bit is the only thing taken
from it. A real hang hasn't been seen or tested.

## 7. Reversing camera

There are two arrangements, chosen by MCU setting `0xA0` ID `0x00`:

| | Factory camera (the Prado's normal setup) | Aftermarket camera |
|---|---|---|
| Who shows the picture | The MCU, by switching a relay | Linux, through the RN6752 and Video 2 |
| Does the MCU report reverse? | No | Yes: message `0x01`, bit 2 |

- **`/dev/carback` doesn't exist on this box.** The vendor driver expects reverse on a SoC pin, but
  here that signal goes to the MCU. The pin named in the old device tree was really LCD r3, so the
  entry was removed in July 2026. `custom_ui` still tries to open the device, logs a warning, and
  carries on with the MCU's report.
- That also means the driver's 500 ms fallback, which shows the camera if the app doesn't answer,
  never runs here.
- `ARK_DVR_GETFRAME` does nothing. Camera frames can't be read by a program.
- An aftermarket camera hasn't been confirmed working. The pin conflict in [section 3](#3-pins)
  stops Linux from adjusting the decoder once the box has started.

Evidence: [verified findings](mcu/MCU_FIRMWARE_VERIFIED_FINDINGS.md) (entry on `/dev/carback`,
2026-09-02) · [HARDWARE_AND_SOC_REFERENCE](reference/HARDWARE_AND_SOC_REFERENCE.md)

## 8. Sound

Linux plays through the converter inside the SoC (ALSA card `ARK-SDDAC`). From there it's analogue.

**Silence** had several causes, one hiding the next:

1. Kernel options for the sound driver were missing.
2. The I²S block's DMA requests weren't switched back on after a stop.
3. Continuous (cyclic) DMA wasn't connected, and then reported its position backwards.
4. Debug messages inside the interrupt handler slowed it so much that playback never kept up.
5. The converter and its voltage reference were left powered down (bits 22 and 21 of
   `ARK_I2SSDDAC_SACR0`).

**Stutter in Android Auto** was fixed in the kernel in August 2026: audio DMA has priority over
storage, its handler runs in the high-priority queue, a vendor USB change was reverted, and a
direct DMA driver replaced the generic one. Changing process priorities didn't fix it, and those
changes were removed.

**BD37033 sound processor.** At I²C address `0x40`, on the **MCU's** bus (PB6 and PB7). The factory
firmware sets 19 registers, only when the DIP switch selects variant 3. The SoC can't reach the
chip, and trying is what caused the red screen.

**Microphone.** Only the external 3.5 mm jack. The Prado's MCU has no way to select the factory one.

Evidence: [audio investigation](reference/AUDIO_SUBSYSTEM_INVESTIGATION.md) ·
[BD37033](reference/BD37033.md) · how it works now: [Sound](system/sound.md)

## 9. Bluetooth, Wi-Fi and USB

**Bluetooth**
- The chip has no firmware of its own after power-up or a reset, so it's sent on every start.
  Linux's `hci_uart` driver (`hci_h5`, `btrtl`) does that: it resets the chip through GPIO 91,
  talks at 115200 baud, switches to 1.5 Mbps, sends `/lib/firmware/rtl_bt/rtl8761b_fw.bin`, and
  the chip appears as `hci0`. The speed and flow control come from `rtl8761b_config.bin`.
- One 100 ms reset isn't always enough. After a restart that kept the power on, the chip was still
  sending at its old 1.5 Mbps (the serial port logged thousands of parity errors) and didn't answer
  for three minutes. Our kernel patch uses the factory software's sequence: low for about a second,
  high, low, high. `bluetooth-chip` also tries three times. With both in place, the phone reconnected after two out of two
  such restarts in the car (26 December 2026).
- The firmware is Realtek's own, 9DC6_D922, from Linux's firmware collection. Until December 2026 it was the
  factory's, 6CA9_434D, which is kept in `tools/rtk-hciattach-test/device-firmware/`. Both work in the car;
  Realtek doesn't say what differs. The settings file, `rtl8761b_config.bin`, is still the factory's: it has
  the same speed and flow control as Realtek's, and two more entries.
- `hci_uart` is a module because the files are on the root filesystem. `bluetooth-chip start`
  loads it; `bluetooth-chip reset` makes it reset the chip.
- Until December 2026 a separate program, `rtk_hciattach`, did this over `/dev/ttyHS1`. That
  device no longer exists: the kernel keeps the port for the chip.
- Wireless Android Auto needs BlueZ to hand an open connection to `custom_ui` through D-Bus. The
  stock D-Bus daemon is too old for that, so the image has a newer one.
- The Android Auto service is `4de17a00-52cb-11e6-bdf4-0800200c9a66`.
- **No Bluetooth sound, on purpose.** Android Auto's sound goes over Wi-Fi; calls and other phone sound belong to the
  factory head unit. 1.0.0 kept a Bluetooth music link (A2DP) open and played it. It had to be switched off on the
  phone, and the user reports it pausing Android Auto's sound after about 30 seconds.
- **The music link can't just be removed.** Without it, the phone never offered Android Auto and never asked for the
  Wi-Fi details, even with a plain Bluetooth link open (tried in the car, 26 December 2026). So `bt-agent` offers one
  and doesn't play it, and `custom_ui` drops it about 5 seconds after Android Auto starts. The Android Auto channel
  keeps the Bluetooth connection up. This works in the car: the link was dropped at each recorded start on 26 and
  27 December, and Android Auto's sound kept playing for a whole 19-minute recording. A phone call hasn't been
  checked yet.

**Wi-Fi**
- The driver is the kernel's own `rtw88`. Without a country, 5 GHz channel 36 isn't allowed for an access
  point; `ieee80211_regdom=US` fixes it.
- In the first test of Linux 6.18 in the car (25 December 2026), `hostapd` hung while starting the access
  point. That blocked every network command, so the Android Auto program stopped answering. OpenP2000 has the
  same chip on the same SoC, and found that it sometimes stops answering when powered on; only cutting its power
  brings it back. Our kernel has their two workarounds: it isn't powered off while idle, and it receives only while
  powered. The four recorded starts since then were all fine, which is a good sign but not proof.

**USB**
- USB0 is the only port on the outside, used for phones, USB sticks and wired networking. USB1 only
  connects the Wi-Fi chip, and must be fixed as a host or it takes over the phone-side role.

Evidence: [Bluetooth](reference/BLUEZ_AND_KERNEL_BLUETOOTH.md) ·
[Wi-Fi, USB and stock Bluetooth](reference/WIRELESS_AND_INIT.md) ·
[stock Bluetooth commands](reference/BLUEWARE_AT_COMMANDS.md) · how it works now:
[Phone](system/phone.md)

## 10. Microcontroller

It reads the CAN bus, touch panel, buttons and DIP switches, controls the video relays and the
sound processor, and reports to Linux.

**Message format,** both ways: `0x2E`, command, length, data, checksum. The checksum is the inverted
sum of everything between the `0x2E` and the checksum itself.

| MCU to Linux | Linux to MCU |
|---|---|
| `0x01` lights, reverse · `0x02` buttons · `0x04`/`0x05` parking sensors · `0x0A` steering angle · `0x12` active picture · `0x20` touch · `0x30` DIP switches · `0x40` one status byte, meaning unknown · `0x7F` version | `0x81` hello · `0x82` app mode · `0xA0` settings · `0xFF` with `0x7F`: send a CAN frame · `0xE1` **enter the bootloader** |

Everything else sent to it is ignored, including `0x84`, `0x85`, `0x87` and `0x88`.

- **The Prado's firmware isn't the Volvo one.** Much of the early work used a Volvo build. The
  Bluetooth relay, microphone switching and `0x84` commands belong to that build only.
- **Flash layout:** bootloader at `0x08000000` (12 KB), application at `0x08003000`.
- **The factory firmware was read from the car's own chip** despite its read protection, using
  CVE-2020-8004. About 95% was read directly; the rest was reconstructed.
- **No new MCU image has ever been flashed in a car,** and none here is ready to be. Flashing erases the original for good. In the
  reconstructed stock firmware, two CAN table entries are guesses, so two functions don't run. The
  clean-room firmware has only run on a bench board. [Comparison](../hardware/MCU/README.md).

Evidence: [command reference](mcu/MCU_COMMAND_REFERENCE.md) (its "ground truth" section is the
authority) · [verified findings](mcu/MCU_FIRMWARE_VERIFIED_FINDINGS.md) ·
[how it was read out](mcu/SILICON_DUMP_AND_RECONSTRUCTION.md) ·
[before flashing one](mcu/MCU_LIVE_UPDATE_FAILSAFE_PLAN.md) · how it works now:
[Car](system/car.md)

## 11. CAN bus

500 kbit/s, decoded entirely by the MCU. Linux never sees a CAN frame.

The factory firmware's six handlers, compared with the public Toyota definitions in
[opendbc](https://github.com/commaai/opendbc) (26 December 2026):

| CAN ID | Carries | ID | Bits against opendbc |
|---|---|---|---|
| `0x396` | Parking sensors: front and rear, each left, centre, right | Read from the chip | Match |
| `0x025` | Steering angle, 1.5° steps | Read from the chip | Match |
| `0x1D0` | Gear: P, R, N, D (byte 2) | Read from the chip | Match |
| `0x622` | Parking lights | Read from the chip | Match |
| `0x614` | Left, right, hazard | Inferred: only its bit test was readable. A stock Tacoma decoder does the same test on this ID | Match |
| `0x127` | Reverse, on hybrids | Inferred: only its bit test was readable. A stock Tacoma decoder does the same test on this ID | Match |

That Tacoma decoder also reads speed (`0x0B4`), engine speed (`0x1C4`) and doors (`0x620`), so those are the first to look for in a recording.

The clean-room firmware decodes all six the way the factory code does (300,000 random frames through both on a PC, December 2026). It hasn't
been on a board since that change. Details: [findings, section 52](mcu/MCU_FIRMWARE_VERIFIED_FINDINGS.md).

**Confirming the IDs on a car,** with the read-protected chip: protection blocks flash, not RAM or the CAN filter registers. One run of
`tools/vehicle_snapshot_readonly.py` reads both. [Steps](../hardware/MCU/README.md#confirming-the-can-ids-on-a-car).

The stock software also contains `libCanBus.so`, which supports about 15 car brands through an
external decoder. It's switched off on this product.

Evidence: [CANBUS](reference/CANBUS.md) ·
[rear DVD investigation](reference/REAR_DVD_CANBUS_INVESTIGATION.md)

**Plan: car readings for Android Auto, through our own MCU firmware (December 2026, not built yet).** Android Auto can be offered speed, engine
speed, fuel, gear, parking brake, odometer and more; `androidauto-sidecar` offers only night mode and driving status today. The factory firmware
accepts only the CAN IDs it uses, so this needs the clean-room firmware, which already accepts all of them.

1. **Find the messages:** record the bus with [`tools/can-sniffer`](../tools/can-sniffer/README.md), which only listens and leaves the flash alone.
   It is tested on a PC only.
2. **Send them to Linux:** a new MCU message, then new sensors in `androidauto-sidecar`. What the phone does with them isn't known.
3. **Flash it in a car** only after everything in [MCU firmware](../hardware/MCU/README.md#before-either-could-go-in-a-car) is done.

## 12. Kernel

Linux 6.18.71 from kernel.org, with our patches, in `linux-arkmicro/kernel/`. In use since December 2026; before
that it was ArkMicro's Linux 4.19.192, which most of the older research describes. Points that cost time:

- **Settings live in `kernel/config/`**, one file per area. Options lost without warning caused several of
  the "broken driver" investigations.
- **Kernel and modules must come from one build.** `make kernel` does this, and `make image` checks it.
- **Don't remove the pin setting in `ark1668_lcdfb.c`.** It takes back the screen's pins; without it the
  colours shift to red.

Evidence: [KERNEL_REFERENCE](reference/KERNEL_REFERENCE.md) ·
[vendor source and SDK research](reference/VENDOR_BSP_RESEARCH.md)

## 13. Stock software

Linux 3.4.0 with a Qt 4.7.4 application, `MsnCoreApp`, and plugins:

| Program or library | Job | Our replacement |
|---|---|---|
| `MsnCoreApp` and `lib*.so` plugins | Interface | `custom_ui` |
| `sink` | Android Auto only | `androidauto-sidecar` |
| `carplay` | CarPlay, wired and wireless | None. See below |
| `libMcuCenter.so` | MCU messages (`McuType=6`) | `hal/mcu_input.cpp` |
| `blueware` | Bluetooth | BlueZ 5.88 |
| `libMsnSound.so` | Volume and sound processor | `hal/audio.cpp`, ALSA |
| `libmfc.so` | Video decoding | `video-decoder`, with the open Hantro driver |

**Security:** the stock root password is `123456`, and a second administrator account, `Admin`,
is unexplained.

Evidence: [the three software stacks and `MsnCoreApp`](reference/MSN_APP_ARCHITECTURE.md) ·
[interface analysis](reference/UI_AND_APP_ANALYSIS.md) ·
[settings](reference/SETTINGS_REFERENCE.md) · [user data](reference/USERDATA_REVIEW.md) ·
[security review](reference/SECURITY_REVIEW.md) · [where files came from](reference/SOURCES.md)

### The Android Auto certificate

A phone only talks to a head unit that shows a certificate it accepts. Ours, with its private key, is in
[`aap_cryptor.c`](../custom_ui/micro_aap/src/aap_cryptor.c). It is the stock firmware's own: the certificate starts
with the same line, and all 26 lines of the key are the same, as in `/usr/bin/sink`, in both the Prado and the P306 firmware.

| | |
| --- | --- |
| Subject | `C=US, ST=CA, L=Mountain View, O=Google-Android-Reference` |
| Issuer | `O=Google Automotive Link` |
| Serial number | `7653` (hexadecimal) |
| Valid | 8 July 2014 to 7 July 2044 |

So it isn't tied to one box, and we have no licence for it. If phones stop accepting it, Android Auto stops working
on this box, with the stock software too.

### What CarPlay would need

`custom_ui` has never had working CarPlay. Until 2026-12-27 its CarPlay screen only watched for the file
`/tmp/carplay`; now it shows and controls `carplay-sidecar`, described below. The plan was first to bring the working parts across from stock. **CarPlay has never been tested in this project, in any interface,** because no iPhone
was available. Older notes that say "CarPlay/Android Auto works" are only about Android Auto.

What reading the stock files shows (2026-12-24):

- **The program is `/usr/bin/carplay`,** D-Bus name `com.arkmicro.carplay`. `sink` is
  `com.arkmicro.auto` and links `libAndroidAuto.so`, so it can't provide CarPlay.
- **Apple's authentication is in a chip on the board,** not in the program: I2C bus 0, address `0x11`
  (stock writes it as `CARPLAY_I2C_ADDR=0x22`). See
  [the evidence](reference/HARDWARE_AND_SOC_REFERENCE.md#apple-authentication). Our kernel has
  `/dev/i2c-N` support built in. `tools/apple-chip` asks the chip for its version, and a development image does so at each
  start (`boot-log/1/apple-chip.log`). **It answered in the car on 2026-12-27, under Linux 6.18:** device version `05`,
  firmware `01`, protocol 2.0, device ID `00 00 02 00`, certificate length 908 bytes. The same day the CarPlay
  self-test had it sign something: that worked, and the signature fits its certificate.
  OpenP2000 uses the same kind of chip the same way.
- **Its interface is D-Bus:** `requestLinkStatus`, `requestTouchStatus`, `requestKeyValue`,
  `requestWheelStatus`, `requestKnobStatus`, `requestSetPhoneBTAddr`, and the signal `onLinkStatusChange`.
- **Our image lacks** the program, about 2.7 MB of its libraries, and also Qt 4 (Core, DBus, Network, Xml),
  `libpng15` and `libjpeg.so.9`. It decodes with `libmfc.so`, which needs the vendor's
  `/dev/hx170dec` and `/dev/memalloc`; our kernel has neither, so its video would need another way.

**The plan is our own small CarPlay program in C,** [`micro_carplay`](../custom_ui/micro_carplay/README.md).
It's a rewrite of what is needed from [LIVI](https://github.com/f-io/LIVI), which
[OpenP2000](https://github.com/gozmanyoni/OpenP2000) has working on the same SoC. That avoids the closed files and old
libraries above. LIVI itself is written in Rust and brings GStreamer, PipeWire and Avahi, which is a lot for a box with
166 MB of memory; on the PC it serves as the reference to test against. The steps:

1. **On a PC: pairing, encryption and message formats, compared with LIVI.** Done on 2026-12-27. A simulated iPhone pairs
   with our code, and it gives the same answers as LIVI to thousands of random questions. The code is about 33 KB.
2. **On the box, without an iPhone: the Apple chip, the Bluetooth service, announcing CarPlay on the network, IPv6.**
   Done on 2026-12-27: every part of the self-test passed in the car, and the chip took 231 ms to give its certificate and
   sign. No phone was involved. On a PC the program goes through all of it with a simulated iPhone, a
   pretended chip and a stand-in for BlueZ. Development images run `carplay-sidecar --check` a minute after each start and
   keep the result in `boot-log/1/carplay-check.log`.
3. **On a PC: a simulated phone runs a whole session with video, sound and touch.** Done on 2026-12-27, also with the
   box's own build in an emulator. In 30 random sessions the phone got the same answers and commands as from LIVI. The
   program is 3.3 MB, with the decoders for AAC and Opus, and used 10 MB of memory in a session on the PC. How much of the
   box's processor it needs isn't measured. Phone calls are an open question, see its README.
4. In the car, with a borrowed iPhone and a separate test image. `custom_ui` is ready for it: Settings, "Phone Projection"
   chooses between Android Auto and CarPlay, and only the chosen program runs.

   The first switch to CarPlay and back in the car (2026-12-27) left Android Auto "unreachable" until a reboot. Its program
   had started `hostapd`, which inherited its lock file and kept it, so each new copy thought another was running. Now
   nothing is inherited. `custom_ui` also switches Wi-Fi on for CarPlay if it's off, because CarPlay's program
   needs it from the start. Both corrections still have to be tried in the car.

Wired CarPlay isn't part of this. Only step 4 can show that a real iPhone accepts us.

Unknown about the stock program: whether it runs on our root filesystem, how it gets its Bluetooth link without `blueware`, and
whether its video and sound can share the hardware with `custom_ui`. These are closed vendor files, so
including them in a public image is also a licensing question.

## 14. Disproved theories

These still appear in older documents. Don't start from them.

| Theory | What's true |
|---|---|
| Sound goes through an external CS4334 converter | It's the SoC's own. The CS4334 code in the stock kernel does nothing |
| The BD37033 isn't fitted | It is. Only the MCU can reach it |
| Touch comes from a GT911 or the SoC's touch input | It comes from the MCU, message `0x20` |
| The MCU link runs at 115200 | 38400. The console is the one at 115200 |
| Reverse arrives on SoC GPIO 5 | That pin is LCD r3. Reverse comes from the MCU |
| MCU message `0x30` is battery voltage | DIP switches |
| MCU message `0x04` means reverse | Rear parking sensors |
| The factory microphone can be selected | Not on the Prado |
| Wi-Fi is on SDIO | It's on USB1 |
| The camera decoder is an ARK7116 | RN6752 |
| Stutter could be fixed with process priorities | It needed the kernel fixes |

## 15. Open questions

| Question | Why it matters |
|---|---|
| The two inferred CAN IDs (`0x614`, `0x127`) | Blocks putting our own MCU firmware in a car. Public Toyota data and a stock Tacoma decoder fit both; a read of the car's CAN filter registers would settle it |
| What caused the one hang on the U-Boot loading screen? | Our U-Boot has run well in the car for months, with one random hang and no serial log (reported 2026-12-24). It isn't known whether that was the 7 September or the 13 November 2026 build. Electrical noise used to open the U-Boot console; the August 2026 fixes target that |
| Do the start counter and watchdog handover work on the box? | The fallback to stock depends on them, and they've never been tested on hardware |
| Does an aftermarket camera work? | See [section 7](#7-reversing-camera) |
| Does Bluetooth come back after a restart that keeps the power on? | It didn't with a short reset (25 December 2026). With a longer one it did, two times out of two (26 December 2026). More restarts would make this certain. See [section 9](#9-bluetooth-wi-fi-and-usb) |
| Does Linux 6.18 hold up over long drives and many starts? | In use since 25 December 2026, including a longer drive on 26 December (two recordings, 16 and 19 minutes, with no crashes or USB errors). More weeks of driving are under way |
| Does OpenSSH 10.6p2 work in the box? | It replaced 7.9p1. It has no OpenSSL, so it accepts only Ed25519 keys and passwords. Logins pass on a PC |
| Will an iPhone accept `micro_carplay`? | It gives a simulated phone the same answers as LIVI in whole sessions, but no iPhone has been tried. See [section 13](#what-carplay-would-need) |
| What is on `/dev/ttyS2`? | Stock software talks to something there at 4800 baud |
| What corrupted the SD card in July 2026? | Until it's known, treat unidentified pins as unsafe |

When you settle one, change it here first, then add the evidence to the matching file.
