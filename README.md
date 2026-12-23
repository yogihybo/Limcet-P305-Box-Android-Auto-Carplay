# Open firmware for Limcet P305/P306 CarPlay & Android Auto boxes

Limcet modules (sold under several brands) are inexpensive boxes that add Android Auto and
CarPlay to a factory head unit. This project replaces the vendor software with one built from
source: U-Boot 2018.07, Linux 4.19.192, a Buildroot root filesystem, and **`custom_ui`**, an
open LVGL interface with its own Android Auto implementation.

It runs from an SD card. The box's internal flash is never written, so removing the card brings
the stock firmware back.

![System Information screen on real hardware](docs/images/device_system_info.jpg)

## What works

| Feature | State |
|---|---|
| Android Auto (video, audio, touch, rotary knob, steering-wheel buttons) | Working |
| Factory reversing camera, vehicle settings, equaliser | Working |
| Bluetooth pairing and Wi-Fi access point for wireless projection | Working |
| Boot-loop protection: three failed starts fall back to stock | Implemented |
| CarPlay | **Not working in `custom_ui`**: it can show that a phone is connected, not the picture. Use stock for CarPlay |
| Phone-call audio | Stays with the factory head unit's own Bluetooth |

Developed on one vehicle, a Toyota Prado 150 with a Limcet P306 (board `DC_LIMCET_MB_REV_003`,
ArkMicro ARK1668). Other Limcet boards and cars may differ in panel, camera and CAN wiring.

## Start here

| I want to... | Go to |
|---|---|
| Understand how the parts fit together | [How it works](docs/HOW_IT_WORKS.md) |
| Install it | [Installation](docs/guide/INSTALL.md) |
| Build an image or cut a release | [Building and releasing](docs/guide/RELEASING.md) |
| Work on the interface | [`custom_ui/README.md`](custom_ui/README.md) |
| Recover a box, use the serial console, or work with stock firmware | [Device guide](docs/guide/DEVICE_GUIDE.md) |
| Look up hardware, protocols or reverse-engineering notes | [Documentation index](docs/README.md) |

> **Warning:** this is unofficial software for a device wired into a car. You use it at your own
> risk. Don't operate it while driving. The scripts that write NAND (`build_update.sh`) or the
> companion microcontroller (`tools/flash_live_vehicle.sh`) can permanently disable the box; a
> normal install needs neither.

## Getting the source

```sh
git clone https://github.com/yogihybo/Limcet-P305-Box-Android-Auto-Carplay.git
cd Limcet-P305-Box-Android-Auto-Carplay
git submodule update --init custom_ui/third_party/lvgl custom_ui/third_party/nanopb
```

The 2.8 GB of vendor firmware in `firmware_dumps/` is skipped by default. To fetch it:

```sh
git lfs pull --include="firmware_dumps/**" --exclude=""
```

The kernel, U-Boot and Buildroot sources are in
[`linux-arkmicro`](https://github.com/yogihybo/linux-arkmicro).

## Layout

| Path | Contents |
|---|---|
| `custom_ui/` | The interface, HAL, Android Auto implementation (`micro_aap/`) and equaliser |
| `firmware_overlay_dyn/` | Files laid over the Buildroot root filesystem: boot script, Wi-Fi, Bluetooth, SSH |
| `build_bootable_sdcard_dyn.sh` | Builds the `custom_ui` SD image and release packages |
| `sd_bootable/` | Boot-partition files: logos, panel config, stock fallback binaries |
| `tools/` | On-device diagnostics, plus host-side scripts for the microcontroller |
| `hardware/` | Board photos, component notes, driver references, microcontroller firmware (`MCU/`) |
| `docs/` | [Guides, reference, microcontroller notes, archive](docs/README.md) |
| **Stock firmware** | |
| `build_bootable_sdcard.sh`, `firmware_overlay/` | SD image running the *stock* interface |
| `build_update.sh`, `build_rootfs.sh`, `build_userdata.sh` | NAND update packages (**writes internal flash**) |
| `firmware_source/`, `firmware_dumps/` | Reconstructed stock partitions, and original vendor images |
| `payloads/` | USB payload that enables a shell on stock firmware |

## Licensing

No licence has been chosen for this project's own code yet, so default copyright applies.
Third-party components keep their own licences (Linux, U-Boot, BusyBox and BlueZ are GPL; LVGL is
MIT). `firmware_dumps/`, `firmware_source/` and a few files in the image (GPU and video-decoder
libraries, the stock boot fallbacks, boot logos) are vendor property, included for
interoperability and repair.
