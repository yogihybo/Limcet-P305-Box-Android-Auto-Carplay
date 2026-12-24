# Microcontroller (MCU) firmware

This is a **separate project from the rest of the repository.** It's research into the second chip on the
board, and nothing here is part of the image or needed to build or use it.

> [!CAUTION]
> **Don't flash anything from this folder into a car.** Flashing erases the car's own firmware for good, and
> a bad flash can leave the box unable to start. This project's own firmware isn't ready for a car: two of
> its CAN IDs are guesses.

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

## What's in this folder

| Path | What it is | Whose |
|---|---|---|
| [`source/`](source/README.md) | A rewrite of the MCU application. Bench boards only | This project |
| [`bootloader/`](bootloader/README.md) | A rewrite of the bootloader. Bench boards only | This project |
| [`live_dumps/`](live_dumps/README.md) | The Prado's factory firmware, read from the chip and partly reconstructed | Vendor |
| `can_app.bin`, `auto_upgrade.txt` | An update file for a **Volvo** version. **Not the Prado's firmware** | Vendor |
| `reference_vendor_images/` | The same Volvo file under a clearer name | Vendor |
| [`MCU_FIRMWARE_REVIEW.md`](MCU_FIRMWARE_REVIEW.md) | Analysis of that Volvo file | This project |

## Related files elsewhere

- **Documents:** [the MCU list](../../docs/README.md#microcontroller-stm32f105). Start with the
  "ground truth" section of the [command reference](../../docs/mcu/MCU_COMMAND_REFERENCE.md).
- **Scripts:** [the microcontroller section of `tools/`](../../tools/README.md#microcontroller-stm32f105).
  Most are for a bench board. `flash_live_vehicle.sh` erases and rewrites the chip in a car.

## Building it

`make` in `source/` or `bootloader/` builds the firmware. The main `Makefile` never does, and `make image`
doesn't use the result.

## Before it could go in a car

1. The two guessed CAN IDs have to be confirmed by reading the filter settings from a car's chip.
2. The steps in the [failsafe plan](../../docs/mcu/MCU_LIVE_UPDATE_FAILSAFE_PLAN.md) have to be done first.
