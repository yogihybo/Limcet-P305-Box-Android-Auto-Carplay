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
| **Tested on a bench board** | Passed on 15 November 2026. Four corrections made on 17 November haven't been tested | Passed on 15 November 2026. Changes made on 17 November haven't been tested |
| **Why not in a car** | Two CAN IDs in the filled-in part are guesses, so two functions don't run | Not yet equal to the factory firmware |
| **Useful for** | Finding out how the factory firmware behaves, and repairing a chip one day | Replacing the factory firmware one day |

**Stock dump, main files:**

- `live_dumps/vehicle_live_2026-09-14/*_raw.bin`: exactly what was read from the chip. Never change these.
- `live_dumps/vehicle_live_2026-09-14/*_reconstructed.bin`: the same with the gaps filled in.
- `live_dumps/combined_factory_boot_factory_app_64k.bin`: both reconstructed parts in one image.

### Bench tests so far

The bench board has the same STM32F105 chip. On 15 November 2026 the automated run
(`tools/run_bench_end_to_end_test.py`) passed all five phases on it:

1. Flashed the reconstructed stock firmware through a debug probe, and it ran.
2. Updated it to the clean-room application over the serial line, the way the box itself would.
3. Put the stock application back over the serial line.
4. Read the flash back: it matched the image exactly.
5. Entered the ignition-off state correctly.

Both firmwares were changed on 17 November, so **this run needs repeating on the current versions.** None of
this covers a real car: no CAN traffic, screen or relays were connected. Details:
[verified findings](../../docs/mcu/MCU_FIRMWARE_VERIFIED_FINDINGS.md), sections 37 to 51.

## Everything else, kept apart

| Folder | What it is |
|---|---|
| [`other_vehicles/`](other_vehicles/README.md) | Firmware for **other cars**, such as Volvo. For comparison only |
| [`mixed_test_images/`](mixed_test_images/README.md) | Our bootloader combined with the stock application. Bench boards only |
| [`live_dumps/superseded/`](live_dumps/superseded/README.md) | Early, less accurate dumps. Don't use them |

Building the clean-room application produces `source/build/can_app.bin`. That's the vendor's usual name for this
kind of file, so check the folder as well as the name.

## Related files elsewhere

- **Documents:** [the MCU list](../../docs/README.md#microcontroller-stm32f105). Start with the
  "ground truth" section of the [command reference](../../docs/mcu/MCU_COMMAND_REFERENCE.md).
- **Scripts:** [the microcontroller section of `tools/`](../../tools/README.md#microcontroller-stm32f105).
  Most are for a bench board. `flash_live_vehicle.sh` erases and rewrites the chip in a car.

## Building the clean-room firmware

`make` in `source/` or `bootloader/` builds it. The main `Makefile` never does, and `make image` doesn't use
the result.

## Before either could go in a car

1. **Stock dump:** repeat the bench run, then confirm the two guessed CAN IDs by reading the filter settings from a car's chip.
2. **Clean-room build:** test the latest changes on the bench, and finish the camera outputs.
3. **Both:** follow the [failsafe plan](../../docs/mcu/MCU_LIVE_UPDATE_FAILSAFE_PLAN.md) first.
