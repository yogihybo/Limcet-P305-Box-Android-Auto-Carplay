# Microcontroller (MCU) firmware

This is a **separate project from the rest of the repository.** It's research into the second chip on the
board, and nothing here is part of the image or needed to build or use it.

**It's also the least finished part.** No new image has ever been flashed to the microcontroller in a car.
Everything described as tested was tested on a separate bench board with the same chip, without a car
attached.

> [!CAUTION]
> **Don't flash anything from this folder into a car.** Flashing erases the car's own firmware for good, and
> a bad flash can leave the box unable to start. Neither firmware below is ready for a car.

## Two chips, two sets of software

| | Main processor | Microcontroller |
|---|---|---|
| **Chip** | ArkMicro ARK1668 | STM32F105RBT6 |
| **Job** | Screens, Android Auto, Bluetooth, Wi-Fi, sound | Reads the car's CAN bus, touch panel and buttons; switches the picture and power |
| **Runs** | Linux with `custom_ui` | Small firmware with no operating system |
| **Stored on** | microSD card or USB stick | The chip's own internal flash |
| **What this project does** | **Replaces the software** | **Keeps the factory firmware,** `Limcet-V1.0-1302` |
| **To undo** | Take the card out | A debug probe and a good copy of the firmware |

They talk over a serial line, `/dev/ttyHS0` at 38400 baud. Our end of it is
[`custom_ui/src/hal/mcu_input.cpp`](../../custom_ui/src/hal/mcu_input.cpp), which is part of the main
project. [Car](../../docs/system/car.md) explains the messages in use.

## The two firmwares here

| | Stock dump | Clean-room build |
|---|---|---|
| **What it is** | The Prado's own factory firmware, read from its chip | New firmware written by this project to do the same job |
| **Form** | Binary files only | C source code you can read, change and build |
| **Where** | [`live_dumps/`](live_dumps/README.md) | [`source/`](source/README.md) (application) and [`bootloader/`](bootloader/README.md) |
| **Whose** | The vendor's | This project's, GPL-3.0 |
| **How complete** | About 95% was read directly. The rest was worked out and filled in | Covers the Prado's commands. Some camera-switching outputs still differ from the factory's |
| **Tested in a car** | Never flashed | Never flashed |
| **Tested on a bench board** | Runs | Runs. The changes of 17 November 2026 haven't been tested yet |
| **Why not in a car** | Two CAN IDs in the filled-in part are guesses, so two functions don't run | Not yet equal to the factory firmware |
| **Useful for** | Finding out how the factory firmware behaves, and repairing a chip one day | Replacing the factory firmware one day |

**Stock dump, main files:**

- `live_dumps/vehicle_live_2026-09-14/*_raw.bin`: exactly what was read from the chip. Never change these.
- `live_dumps/vehicle_live_2026-09-14/*_reconstructed.bin`: the same with the gaps filled in.
- `live_dumps/combined_factory_boot_factory_app_64k.bin`: both reconstructed parts in one image.
- `live_dumps/combined_cleanroom_boot_factory_app_64k.bin`: a **mix**, our bootloader with the stock application.
- `live_dumps/superseded/`: old attempts. Don't use them.

**A third firmware is only here for comparison.** `can_app.bin` and `auto_upgrade.txt` are an update for a
**Volvo** version, not the Prado's. `reference_vendor_images/` has the same file under a clearer name, and
[`MCU_FIRMWARE_REVIEW.md`](MCU_FIRMWARE_REVIEW.md) analyses it. Building the clean-room application also
produces a file called `can_app.bin`, in `source/build/`. That one is ours.

## Related files elsewhere

- **Documents:** [the MCU list](../../docs/README.md#microcontroller-stm32f105). Start with the
  "ground truth" section of the [command reference](../../docs/mcu/MCU_COMMAND_REFERENCE.md).
- **Scripts:** [the microcontroller section of `tools/`](../../tools/README.md#microcontroller-stm32f105).
  Most are for a bench board. `flash_live_vehicle.sh` erases and rewrites the chip in a car.

## Building the clean-room firmware

`make` in `source/` or `bootloader/` builds it. The main `Makefile` never does, and `make image` doesn't use
the result.

## Before either could go in a car

1. **Stock dump:** confirm the two guessed CAN IDs by reading the filter settings from a car's chip.
2. **Clean-room build:** test the latest changes on the bench, and finish the camera outputs.
3. **Both:** follow the [failsafe plan](../../docs/mcu/MCU_LIVE_UPDATE_FAILSAFE_PLAN.md) first.
