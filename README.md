# Open firmware for Limcet P305/P306 Android Auto boxes

Limcet boxes (sold under several brands) add Android Auto and CarPlay to a factory car screen. This
project replaces the vendor's software with an open version: a new interface and wireless Android
Auto, running from a microSD card or a USB stick.

- **Easy to undo:** it never writes to the box's internal flash. Remove the microSD card and the
  stock firmware is back.
- **CarPlay is experimental:** it's included, but no real iPhone has been tried yet.
  [Help test it](#test-carplay-with-an-iphone), or use the stock firmware if you need CarPlay you can rely on.
- **Tested on one car:** a Toyota Prado 150 with a Limcet P306. Other cars and boxes may not work.
- **Current release:** [1.0.2](https://github.com/yogihybo/Limcet-P305-Box-Android-Auto-Carplay/releases/latest), December 2026. It
  fixes starting from the microSD card: **the box ignored cards with 1.0.0 or 1.0.1.** The system itself was tested in the car
  from a USB stick, including a longer drive. A phone call during Android Auto hasn't been checked yet, nor has 1.0.2 from a card.

![The System Information page](docs/images/system-info.png)

*The System Information page in version 1.0.2. Drawn on a PC by the interface's own code, with readings from the test
car.*

> [!WARNING]
> This is unofficial software for a device wired into a car. You use it at your own risk. Don't
> operate it while driving.

## Install it

**You need:** a Limcet P305 or P306 box, a microSD card of 2 GB or more, a computer with a card reader,
and an Android phone. Nothing needs soldering.

**You also need to reach the rear of the box,** where the card slot is. If the box is already fitted in
the car, plan for that first. A microSD extension ribbon cable is handy: fit it once, and you can swap
or remove the card later without getting behind the box again.

> [!WARNING]
> Writing the image erases everything on the card. Check that you've picked the card and not another
> drive.

### 1. Get the image

Download the file ending in `.img.xz` from the
[Releases page](https://github.com/yogihybo/Limcet-P305-Box-Android-Auto-Carplay/releases).

### 2. Write it to the microSD card

Use either of these free programs, on Windows, macOS or Linux:

- **[balenaEtcher](https://etcher.balena.io/):** choose **Flash from file**, pick the image, pick the
  card, and flash.
- **[Raspberry Pi Imager](https://www.raspberrypi.com/software/):** choose **Use custom** in the list of
  systems, pick the image, pick the card, and write. If it offers to customise the settings, say no.

You don't need to unpack the image first. Copying the file onto the card doesn't work.

### 3. Start the box

1. Turn the ignition off and wait for the box to power down.
2. Put the card in the microSD slot. It's on the rear of the box, near the cable connectors.
3. Turn the ignition on.

With the card in, the box starts this project's own boot program, U-Boot, instead of the stock one. You'll
see **Limcet Auto** with a short message under it, then the new interface. This happens at every start:

| Message | Meaning |
|---|---|
| **Loaded U-Boot** | The box has read the card, and the new boot program is running |
| **Loading SD** | It's starting the new system from the microSD card. This is the normal one without a USB stick |
| **Loading USB** | It's starting the new system from a USB stick |
| **Loading NAND** | It's starting the **stock** firmware from the box's internal memory instead |

If you see the factory screen instead, **hold the HOME button** for about two seconds. That switches
between the factory screen and the box at any time.

### 4. Connect your phone

Bluetooth starts by itself, and the box is visible to phones until one is paired.

1. On the phone, turn on Bluetooth and Wi-Fi, and choose **Limcet Auto** in the Bluetooth settings.
2. The box accepts the pairing automatically. If the phone asks you to confirm, accept.
3. Accept any Android Auto prompts on the phone.

The rest is automatic: over Bluetooth, the box gives the phone its Wi-Fi details, the phone joins, and
Android Auto opens on the screen. You don't need to pick the Wi-Fi network yourself.

Android Auto then fills the whole screen, and the box's own menus are hidden. To get back to the menus,
tap **Exit** in Android Auto's app drawer; a short press of **HOME** opens the drawer. To return, tap
**Resume** on the Android Auto page.

At later starts, the box reconnects to your phone by itself.

> [!WARNING]
> The box makes its own random Wi-Fi password and sends it to your phone over Bluetooth, so you don't need to
> type it. You can see or change it in **Settings**. Remote access (SSH) is off unless you turn it on.

### 5. Check the reversing camera

While parked, with your foot on the brake, select reverse and make sure the camera picture appears.
The box is set up for the factory camera, so there's nothing to change.

### 6. Run it from a USB stick (optional)

**Why:** the card slot is on the rear of the box, and the USB port is easier to reach. Fit a card once, then do
updates and testing by swapping the stick.

**Why the card has to stay in:** when it powers on, the box's factory loader looks only at the microSD
slot. It can't start from USB. The card supplies U-Boot, and U-Boot can then read the stick.

**You need** the working microSD card from the steps above and a USB stick of 2 GB or more. Writing the image
erases the stick.

1. **Get the card working first,** using the steps above, so you know the box starts from it.
2. **Write the same image to the stick.** Use balenaEtcher or Raspberry Pi Imager as you did for the
   card, but pick the stick. If Windows then offers to format it, choose **Cancel**.
3. **Turn the ignition off** and wait for the box to power down. Leave the card in its slot.
4. **Plug the stick into the box's USB port.** It's on the end of the cable harness, and you can usually
   reach it without getting to the box itself.
5. **Turn the ignition on.** You should see **Loaded U-Boot**, then **Loading USB**.
6. **Pair your phone again.** The stick keeps its own settings and paired phones, so forget the box on
   the phone first.

Leave the stick in while the box is on, because the system runs from it.

**To update later,** you only need to rewrite the stick. The card can stay where it is, unless the release
notes say U-Boot has changed.

**To go back to the card:** turn the ignition off, remove the stick, and turn the ignition on.

**If you see Loading SD instead of Loading USB,** the box didn't find a usable stick. Turn the ignition
off, reseat the stick and try again, then write it again or try another one.

The box tries the stick first, then the card, then the stock firmware. With no card in the slot, it
starts the stock firmware and ignores the stick.
[Running from a USB stick](docs/guide/INSTALL.md#running-from-a-usb-stick) has the details.

### Updating

Write the new image over the old one, on the stick if you use one, otherwise on the card. This erases your
settings and paired phones, so forget the box on the phone and pair again.

### Going back to stock

Turn the ignition off, take the microSD card out, and turn the ignition on. A USB stick can stay in: without
the card, it's ignored. Nothing in the box has changed.

### If something goes wrong

| What you see | Try this |
|---|---|
| The stock Limcet interface, and never **Loaded U-Boot** | Check the version: **1.0.0 and 1.0.1 can't start from a card**, because of a fault in the images. Use 1.0.2 or later. Otherwise the box didn't read the card: reseat it, or write it again |
| **Loading NAND**, then the stock interface | The box read the card, but couldn't start the new system from it. Turn the ignition off and on. If it happens again, write the card again |
| Nothing at all | Take the card out and check that stock still starts. Then try another card |
| It fails to start with an extension cable | Put the card straight into the box. If that works, try a shorter or better cable |
| The phone can't find the box | If another phone is already paired, turn on **Discoverable** in the box's Bluetooth settings. Otherwise, turn the ignition off and on, then search again |
| The menus stay on screen after the phone connects | Open the Android Auto page from the menu on the left. Check that **Auto-open Phone Projection** is on in Settings |
| Music pauses during Android Auto (1.0.0) | In the phone's Bluetooth settings for **Limcet Auto**, turn off **Media audio** once Android Auto is running. Fixed in 1.0.1 |
| It pairs, but Android Auto doesn't open | Check that Wi-Fi is on, then forget the box on the phone, delete the phone in the box's Bluetooth menu, and pair again |

[Installation](docs/guide/INSTALL.md) covers the rest: writing the card from the Linux command line,
updating, SSH and logs.

## What works and what doesn't

| Feature | Status&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp; | Notes |
|---|---|---|
| Wireless Android Auto | ![Works](docs/images/status-works.svg) | Picture, sound, touch, rotary knob and steering-wheel buttons |
| Bluetooth pairing and automatic Wi-Fi | ![Works](docs/images/status-works.svg) | The phone gets the Wi-Fi details from the box, and reconnects at later starts. If it ever doesn't, turn the ignition off, wait for the box to power down, and turn it on again |
| Factory reversing camera | ![Works](docs/images/status-works.svg) | The picture appears in reverse, and Android Auto comes back afterwards |
| Vehicle settings and equaliser | ![Works](docs/images/status-works.svg) | |
| Starting from a USB stick | ![Works](docs/images/status-works.svg) | How the current version is tested in the car. The microSD card has to stay in |
| Starting from the microSD card alone | ![Not confirmed](docs/images/status-not-confirmed.svg) | Earlier versions did. Version 1 finds and reads the card, but starting from it hasn't been tried |
| Falling back to stock after three failed starts in a row | ![Not confirmed](docs/images/status-not-confirmed.svg) | Written, but not yet tested on a box |
| Aftermarket reversing camera | ![Not confirmed](docs/images/status-not-confirmed.svg) | The software is there, but it hasn't been shown to work on the Prado. The camera chip shares pins with the screen, so its picture can't be adjusted after startup |
| Wireless CarPlay | ![Experimental](docs/images/status-experimental.svg) | **Needs someone with an iPhone.** Written and tested with a simulated iPhone, but no real one has been tried. In the car, the box passes its own CarPlay check, including the Apple authentication chip. Android Auto stays the default. See [Test CarPlay](#test-carplay-with-an-iphone) |
| Wired CarPlay | ![Not supported](docs/images/status-not-supported.svg) | Only wireless CarPlay has been written |
| Wired Android Auto | ![Not supported](docs/images/status-not-supported.svg) | Our Android Auto program only connects over Wi-Fi, so plugging a phone into USB won't start it |
| Phone calls through the box | ![Not supported](docs/images/status-not-supported.svg) | Calls stay on the factory head unit's own Bluetooth, which already handles them. The steering-wheel call buttons are passed to Android Auto |
| Factory (roof) microphone | ![Not supported](docs/images/status-not-supported.svg) | The Prado's microcontroller has no way to select it, so the switch in Settings does nothing. Use a microphone in the 3.5 mm jack |
| New microcontroller firmware | ![Not supported](docs/images/status-not-supported.svg) | The least finished part of the project. The factory dump and our clean-room build both run on a bench board, but neither has been flashed in a car. The factory firmware stays in place, and nothing else here needs it changed. See [MCU firmware](hardware/MCU/README.md) |
| Parking-sensor display | ![Not supported](docs/images/status-not-supported.svg) | The box receives the sensor data, but nothing draws it |

For CarPlay you can rely on, or for wired Android Auto, go back to the stock firmware by removing the microSD card.
Technical background is in the [technical reference](docs/TECHNICAL.md).

The box used for development has board `DC_LIMCET_MB_REV_003` and an ArkMicro ARK1668 processor.
Other boxes and cars may differ in panel, camera and CAN wiring.

## Test CarPlay with an iPhone

CarPlay is in the image from 1.0.1 on, but no real iPhone has been tried with it. If you have one:

1. Start the box and open **Settings**. Under **Phone Projection**, choose CarPlay. Wait until the CarPlay screen says
   "Ready to connect".
2. Turn off Bluetooth on any Android phone the box knows, so it doesn't get in the way.
3. Pair the iPhone from the box's Bluetooth screen, and accept CarPlay if the iPhone asks.
4. Try the picture, sound, touch, knob, steering-wheel buttons and Siri. Phone calls are an open question.
5. Before you turn the ignition off, copy the log, because it's lost at power-off. Turn on
   [SSH](docs/guide/INSTALL.md#ssh-access), join the box's Wi-Fi from a computer, and run
   `ssh root@192.168.43.1 cat /tmp/custom_ui.log > carplay.log`

Please [open an issue](https://github.com/yogihybo/Limcet-P305-Box-Android-Auto-Carplay/issues) with your iPhone model,
its iOS version and how far it got, also if nothing happened. The log contains
your phone's name and Bluetooth address, so remove those before you post it.

## Find your way around

| I want to... | Go to |
|---|---|
| Understand how the parts fit together | [How it works](docs/HOW_IT_WORKS.md) |
| Build an image or cut a release | [Building and releasing](docs/guide/RELEASING.md) |
| Work on the interface | [`custom_ui/README.md`](custom_ui/README.md) |
| Look up the hardware, protocols or research findings | [Technical reference](docs/TECHNICAL.md) |
| Look into the microcontroller that talks to the car | [MCU firmware](hardware/MCU/README.md) |
| Work with the stock firmware, or recover a box | [Device guide](docs/guide/DEVICE_GUIDE.md) |
| Find anything else | [Documentation index](docs/README.md) |

## Building it

You only need this to change something, or to make your own image.

### Two repositories, one image

The source is split in two. You run every command from this repository; it finds and uses the other one.

| | This repository | [`linux-arkmicro`](https://github.com/yogihybo/linux-arkmicro) |
|---|---|---|
| **What it is** | What you see and use | The Linux system underneath |
| **Contains** | The interface and Android Auto (`custom_ui`), startup scripts, settings, and the image builder | The kernel and drivers, U-Boot, and the base system (Buildroot) |
| **How often it changes** | Often | Rarely |
| **Build it with** | `make image`, usually a minute or two | `make base`, slow, and normally only once |

```mermaid
flowchart LR
    A["linux-arkmicro<br/>kernel, U-Boot, base system"] -- "make base" --> C["Built parts"]
    C --> D["make image"]
    B["This repository<br/>custom_ui, settings, scripts"] --> D
    D --> E["dist/prado-custom-ui-dev.img"]
```

`make setup` downloads `linux-arkmicro` for you and puts it next to this repository:

```
your-folder/
├── prado-firmware-reconstruction/    <- this repository: run make here
└── linux-arkmicro/                   <- fetched by make setup
```

The two have to match, so [`image/linux-arkmicro.rev`](image/linux-arkmicro.rev) records which version of
`linux-arkmicro` goes with this one, and `make setup` fetches exactly that.

### Build it the first time

**You need** a 64-bit Linux computer (tested on Debian 12) with about 15 GB free. On Windows or macOS, use
a Linux virtual machine.

1. Install the tools needed to start:

   ```sh
   sudo apt install git git-lfs make curl bzip2 xz-utils build-essential \
     cpio unzip wget file rsync libssl-dev libelf-dev lzop device-tree-compiler
   ```

2. Download this repository:

   ```sh
   git clone https://github.com/yogihybo/Limcet-P305-Box-Android-Auto-Carplay.git prado-firmware-reconstruction
   cd prado-firmware-reconstruction
   ```

   Keep that folder name. `linux-arkmicro` looks for it when it builds the base system.

3. Fetch everything else: `linux-arkmicro`, the libraries, the compilers and some source packages.

   ```sh
   make setup
   ```

4. See what's missing. Install any programs it lists. The kernel, U-Boot and root filesystem will
   also show as missing, because the next step builds them.

   ```sh
   make doctor
   ```

5. Build the kernel, U-Boot and base system. This is the slow one.

   ```sh
   make base
   ```

6. Build the image:

   ```sh
   make image
   ```

The result is `dist/prado-custom-ui-dev.img`. Write it to a card or stick as in
[step 2 of the installation](#2-write-it-to-the-microsd-card).

### After a change

| You changed | Run |
|---|---|
| Anything in `custom_ui/` or `image/` | `make image` |
| The kernel or a driver, in `linux-arkmicro` | `make kernel`, then `make image` |
| U-Boot, in `linux-arkmicro` | `make uboot`, then `make image` |
| The base system (Buildroot), in `linux-arkmicro` | `make rootfs`, then `make image` |
| The System Information page, shown at the top of this README | `make screenshot VERSION=v1.0.2` |

`make screenshot` draws the page on the PC, in an emulator, so you don't need a box or a camera.
[How it works](tools/ui-screenshot/README.md) explains what it needs and which readings are supplied.

`make` on its own lists every command. [Building and releasing](docs/guide/RELEASING.md) covers releases, and
how to record a new `linux-arkmicro` version.

## Layout

The repository holds three separate things. Only the first is needed to build or use the image.

**1. The main project: what runs on the box's main processor**

| Path | Contents |
|---|---|
| `custom_ui/` | The interface, and Android Auto (`micro_aap/`) |
| `image/` | What goes around it: startup scripts, settings, boot files and the image builder |
| `docs/` | [How it works](docs/HOW_IT_WORKS.md), guides, [technical reference](docs/TECHNICAL.md) |
| `tools/`, `build_tools/` | Diagnostics, boot screens and U-Boot utilities. `tools/` also holds the MCU scripts |

**2. Microcontroller (MCU) research: a second chip, not part of the image**

| Path | Contents |
|---|---|
| [`hardware/MCU/live_dumps/`](hardware/MCU/live_dumps/README.md) | **Stock dump:** the factory firmware, read from the car's chip |
| [`hardware/MCU/source/`](hardware/MCU/source/README.md), [`bootloader/`](hardware/MCU/bootloader/README.md) | **Clean-room build:** our own replacement, written from scratch in C |
| `docs/mcu/` | The research behind it |

The box has two chips. The main processor runs Linux and `custom_ui`. The microcontroller reads the car's CAN
bus, touch panel and buttons, and passes them on. **This project leaves the microcontroller's factory firmware
in place.** This is the least finished part of the project: both
firmwares run on a bench board with the same chip, but neither has been flashed in a car.
[MCU firmware](hardware/MCU/README.md) compares the two.

**3. Vendor material: for reference and repair**

| Path | Contents |
|---|---|
| `stock/`, `firmware_source/`, `firmware_dumps/` | The stock firmware, and tools for working with it |
| `hardware/` | Board photos and notes |

> [!WARNING]
> **Flashing can permanently disable the box.** This applies to the vendor update package in
> `stock/payloads/`, which writes internal flash, and to `tools/flash_live_vehicle.sh`, which writes the microcontroller. Installing or
> building `custom_ui` never uses them.

## Licensing

This project's own code and documentation are licensed under the
[GNU General Public License, version 3](LICENSE). You can use, change and share them. If you share a
version, changed or not, you must do it under the same licence and make its source code available.
There's no warranty.

**The licence doesn't cover other people's work in this repository:**

- **Vendor files** belong to their owners and are included for interoperability and repair. They are
  `firmware_dumps/`, `firmware_source/`, the vendor files in `stock/` and `hardware/`, and a few files in
  the image: the stock boot files, and the Bluetooth chip's settings file.
- **Firmware for the Wi-Fi and Bluetooth chips** is Realtek's, from Linux's firmware collection. Realtek allows
  sharing it unchanged; its licence is next to the files in `image/rootfs/lib/firmware/`.
- **Open-source components** keep their own licences. Linux, U-Boot, BusyBox and BlueZ are GPL, LVGL is
  MIT, nanopb is zlib and OpenSSL 3.5 is Apache 2.0. The CarPlay code also uses FFmpeg's AAC decoder (LGPL 2.1 or
  later) and Opus (BSD).
- **The CarPlay code** in `custom_ui/micro_carplay/` is based on LIVI by Lasse Heitgres
  (https://github.com/f-io/LIVI), GPL version 3 or later. See its [NOTICE](custom_ui/micro_carplay/NOTICE).

The Android Auto message definitions come from the `aasdk` project, which is also GPL version 3.
