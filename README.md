# Open firmware for Limcet P305/P306 Android Auto boxes

Limcet boxes (sold under several brands) add Android Auto and CarPlay to a factory car screen. This
project replaces the vendor's software with an open version: a new interface and wireless Android
Auto, running from an SD card.

- **Easy to undo:** it never writes to the box's internal flash. Remove the card and the stock
  firmware is back.
- **No CarPlay:** use the stock firmware if you need it. See [Not supported](#not-supported).
- **Tested on one car:** a Toyota Prado 150 with a Limcet P306. Other cars and boxes may not work.

![System Information screen on real hardware](docs/images/device_system_info.jpg)

## What works

| Feature | State |
|---|---|
| Wireless Android Auto (video, audio, touch, rotary knob, steering-wheel buttons) | Working |
| Factory reversing camera, vehicle settings, equaliser | Working |
| Bluetooth pairing and Wi-Fi access point for wireless projection | Working |
| Boot-loop protection: three failed starts fall back to stock | Implemented |

## Not supported

| Feature | Why |
|---|---|
| CarPlay, wired or wireless | It needs Apple's authentication, which is only available through the vendor's closed program, `sink`. That isn't in the image. The CarPlay screen can't show a picture |
| Wired Android Auto | Not written. Our Android Auto program only connects over Wi-Fi, so plugging a phone into USB won't start it |
| Phone calls through the box | Calls stay on the factory head unit's own Bluetooth, which already handles them. The steering-wheel call buttons are passed to Android Auto |
| Factory (roof) microphone | The Prado's microcontroller has no way to select it, so the switch in Settings does nothing. Use a microphone in the 3.5 mm jack |
| Aftermarket reversing camera | **Unconfirmed.** The software is there, but it hasn't been shown to work on the Prado. The camera chip shares pins with the screen, so its picture can't be adjusted after startup |
| Parking-sensor display | The box receives the sensor data, but nothing draws it |

To use CarPlay or wired Android Auto, remove the SD card and restart: the stock firmware comes back.
Technical background is in the [technical reference](docs/TECHNICAL.md).

The box used for development has board `DC_LIMCET_MB_REV_003` and an ArkMicro ARK1668 processor.
Other boxes and cars may differ in panel, camera and CAN wiring.

## Start here

| I want to... | Go to |
|---|---|
| Understand how the parts fit together | [How it works](docs/HOW_IT_WORKS.md) |
| Install it | [Installation](docs/guide/INSTALL.md) |
| Build an image or cut a release | [Building and releasing](docs/guide/RELEASING.md) |
| Work on the interface | [`custom_ui/README.md`](custom_ui/README.md) |
| Recover a box, use the serial console, or work with stock firmware | [Device guide](docs/guide/DEVICE_GUIDE.md) |
| Look up the hardware, protocols or research findings | [Technical reference](docs/TECHNICAL.md) |
| Find anything else | [Documentation index](docs/README.md) |

> **Warning:** this is unofficial software for a device wired into a car. You use it at your own
> risk. Don't operate it while driving. The scripts that write NAND (in `stock/`) or the
> companion microcontroller (`tools/flash_live_vehicle.sh`) can permanently disable the box; a
> normal install needs neither.

## Building it

The image is built from U-Boot 2018.07, Linux 4.19.192, a Buildroot root filesystem, and
**`custom_ui`**, this project's own interface (written with LVGL) and Android Auto program.

```sh
git clone https://github.com/yogihybo/Limcet-P305-Box-Android-Auto-Carplay.git
cd Limcet-P305-Box-Android-Auto-Carplay
make setup      # fetch the rest: linux-arkmicro, submodules, compilers
make doctor     # says what's missing and how to get it
make base       # kernel, U-Boot, root filesystem: once, and slow
make image      # custom_ui and the SD card image
```

`make` on its own lists everything else. See [Building and releasing](docs/guide/RELEASING.md).

The 2.8 GB of vendor firmware in `firmware_dumps/` isn't downloaded, and you don't need it. To get
it: `git lfs pull --include="firmware_dumps/**" --exclude=""`

## Layout

| Path | Contents |
|---|---|
| **`custom_ui/`** | The interface, and Android Auto (`micro_aap/`) |
| **`image/`** | Everything that turns it into an SD card: builder, boot files, root filesystem |
| **`docs/`** | [How it works](docs/HOW_IT_WORKS.md), guides, [technical reference](docs/TECHNICAL.md) |
| `tools/` | Diagnostics that run on the box, and scripts for the microcontroller |
| `hardware/` | Board photos and notes, microcontroller firmware |
| `build_tools/` | Boot logo and U-Boot utilities |
| `stock/` | Building images of the *vendor* firmware. Not needed for `custom_ui` |
| `firmware_source/`, `firmware_dumps/` | Vendor firmware: unpacked, and as found |

The kernel, U-Boot and base system are in a second repository,
[`linux-arkmicro`](https://github.com/yogihybo/linux-arkmicro).

## Licensing

No licence has been chosen for this project's own code yet, so default copyright applies.
Third-party components keep their own licences (Linux, U-Boot, BusyBox and BlueZ are GPL; LVGL is
MIT). `firmware_dumps/`, `firmware_source/` and a few files in the image (GPU and video-decoder
libraries, the stock boot fallbacks, boot logos) are vendor property, included for
interoperability and repair.
