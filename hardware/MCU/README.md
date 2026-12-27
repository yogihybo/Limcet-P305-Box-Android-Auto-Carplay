# Microcontroller (MCU) firmware

The box has a second chip, an STM32F105 microcontroller, that connects it to the car. This folder holds a copy
of its factory firmware and a new version written by this project.

**Where it stands:** both versions run on a bench board, and one can be replaced by the other and back over the
box's own update route. **Neither has ever been flashed in a car.** This is the least finished part of the
project, and nothing here is part of the image or needed to use it.

> [!CAUTION]
> **Don't flash anything from this folder into a car.** It erases the car's own firmware for good, and a bad
> flash can leave the box unable to start.

## The two firmwares

| | Stock dump | Clean-room build |
|---|---|---|
| **What it is** | The Prado's own firmware, `Limcet-V1.0-1302`, read from its chip | New firmware written by this project to do the same job |
| **Form** | Binary files | C source code |
| **Where** | [`live_dumps/`](live_dumps/README.md) | [`source/`](source/README.md) (application), [`bootloader/`](bootloader/README.md) |
| **Whose** | The vendor's | This project's, GPL-3.0 |
| **Complete?** | About 95% was read directly. The rest was worked out and filled in | It does what the factory app does on the bench, except the link to the audio module |
| **Bench board** | Passed 15 November 2026 | Passed 15 November 2026 |
| **Changed since that run** | Yes. Four corrections in November, and on 27 December a crash, the sound input and the CAN reverse signal | Yes. In December: CAN decoding, power-up order, picture switching, HOME, sound. Bench checks passed (27 December) |
| **Serial update with the current version** | Passed 27 December 2026, also on a locked chip | Passed 27 December 2026, also on a locked chip |
| **In a car** | Never flashed | Never flashed |

## What the bench tests showed

The bench board has the same chip, with a Raspberry Pi Pico as debug probe and serial link.

### The main run, 15 November 2026: all five phases passed

| Phase | Result |
|---|---|
| 1. Flash the stock dump with the probe | Ran without faults and reported its version, `Limcet-V1.0-1302` |
| 2. Update to the clean-room application over the serial line, as the box would | Took 7 seconds. The flash matched the file exactly, and it answered commands |
| 3. Put the stock application back the same way | Took 21 seconds |
| 4. Read the flash back | Matched the original image exactly |
| 5. Switch the ignition signal off | Went into its low-power state after 5 seconds, like the factory firmware |

Repeated with the current versions on 27 December 2026: all five phases passed again.

To repeat it: `python3 tools/run_bench_end_to_end_test.py`. **It erases the connected chip. Bench board only.**

### Other bench results

| Tested | Result | Findings section |
|---|---|---|
| Interrupted update, stock bootloader | Asks for the missing data again after 20 seconds. If an update never starts, it gives up after 6 minutes and starts the application | 38 |
| Interrupted update, clean-room bootloader | At first it could get stuck in update mode for good. Now fixed, and it does the same as the stock one | 38 |
| Update cut off by a power cut: while erasing, early, half way, before the last block (27 December) | The bootloader asks for a new update and never starts the half-written application. The next update worked every time | 58 |
| The same on a read-protected chip, like the car's, in both directions | Passed. A cut before the first block changes nothing: the old application starts again | 58 |
| The sender stops but the chip keeps its power | `mcu_update_sender.py --resume` goes on with the same file. Without it, the chip gives up after about 5 minutes and the tool starts over | 58 |
| Ignition off and on again | The clean-room build sleeps and wakes. While asleep, its pins are set exactly like the factory firmware's | 39, 41, 42 |
| Reading a locked chip without writing to it, as planned for the car | Works, but the chip then stops until its power is cut | 49 |
| Clean-room build with the corrected CAN decoding, frames written into its memory (26 December) | All checks passed: main 23, edge cases 11, stress and 60-second run 15 | 53 |
| Listen-only CAN recorder, on an unprotected and a protected chip | Received all 120 test messages, made inside the chip | 53 |
| Simulated drive: ignition, CAN messages, sleep and wake (September) | 23 of 23 checks passed, on an early clean-room version | [Hang trace](../../docs/mcu/BOOTLOADER_HANG_TRACE_2026-09-14.md), 27 |

### Serious faults the bench caught

These are why "it runs" isn't enough to put it in a car:

- **Clean-room build:** it held the main processor in reset while running. In a car, the box would never have
  started, and only a debug probe could have fixed it. Fixed on 15 November.
- **Stock dump:** one wrongly filled-in instruction made it run about nine times too slowly. Fixed on 15 November.
- **Stock dump:** a check of every filled-in part found 33 more errors, and then another four. All corrected, but
  the last four have only had a short run (26 December).

## What the bench can't show

- **Real CAN messages.** The simulated ones were written into the chip's memory with the probe.
- **Touch, knob and steering-wheel buttons.** No panel or car was connected.
- **The screen and sound relays, the power supplies and the audio chip.** The board doesn't have them.
- **How much power it draws when parked.**

No results were found for the two long soak tests, `tools/test_mcu_soak_live.py` and
`tools/test_mcu_continuous_soak.py`.

## Before either could go in a car

1. ~~Repeat the full bench run on the current versions, including the serial update.~~ Done 27 December 2026. Repeat it after every change.
2. **Stock dump:** read the two missing CAN IDs from a car's chip. They're estimates now (`0x614`, `0x127`), so the indicators and a
   hybrid's reverse signal may not work. The same visit shows whether the sound chip answers and which picture outputs are used.
3. **Clean-room build:** add a way to fall back into update mode if it doesn't run properly, and decide whether the audio module link is needed.
   It matches the factory code on a PC (`make test`, `make test-factory`) and on the bench board, where
   `tools/compare_mcu_firmware.py` runs both from memory and compares every pin, including while asleep.
4. ~~Rehearse the update, an interrupted one and the way back on a read-protected bench board, like the car's chip.~~ Done 27 December 2026.
   It was sent from a PC. Sending it from the box's own main processor hasn't been tried.
5. **Work through the [failsafe plan](../../docs/mcu/MCU_LIVE_UPDATE_FAILSAFE_PLAN.md),** with a tested way to
   recover the chip.
6. **Run the application from memory first.** `make RAM=1` in `source/`, then `tools/run_mcu_in_ram.py`, runs it without touching the flash.
   `--factory` runs the rebuilt factory app the same way, so the fallback can be tried on a real box too.
   This works on the bench board, read-protected like the car's chip or not (27 December 2026). Next is a real box, where the test is whether
   the main processor and screen start.

## How it fits with the main project

| | Main processor | Microcontroller |
|---|---|---|
| **Chip** | ArkMicro ARK1668 | STM32F105RBT6 |
| **Job** | Screens, Android Auto, Bluetooth, Wi-Fi, sound | Reads the CAN bus, touch panel and buttons; switches the picture and power |
| **What this project does** | Replaces the software, from a card or stick | Leaves the factory firmware in place |

They talk over a serial line, `/dev/ttyHS0` at 38400 baud. The main processor's side is
[`custom_ui/src/hal/mcu_input.cpp`](../../custom_ui/src/hal/mcu_input.cpp), and [Car](../../docs/system/car.md)
explains the messages.

## Finding your way around

| Path | What it is |
|---|---|
| `live_dumps/vehicle_live_2026-09-14/*_raw.bin` | Exactly what was read from the chip. Never change these |
| `live_dumps/vehicle_live_2026-09-14/*_reconstructed.bin` | The same, with the gaps filled in |
| `live_dumps/combined_factory_boot_factory_app_64k.bin` | Both reconstructed parts in one image, as used on the bench |
| `source/build/can_app.bin` | The clean-room application, after you build it |
| `source/build_bench/can_app.bin` | The same for the bench, with the ignition treated as always on. **Never for a car** |
| `source/build_ram/can_app.bin` | The vehicle version, linked to run from memory (`make RAM=1`). Bench only so far |
| [`live_dumps/superseded/`](live_dumps/superseded/README.md) | Early, less accurate dumps. Don't use them |
| [`mixed_test_images/`](mixed_test_images/README.md) | Our bootloader with the stock application. Bench only |
| [`other_vehicles/`](other_vehicles/README.md) | Firmware for **other cars**, such as Volvo. For comparison only |

**To build the clean-room firmware,** run `make` in `source/` or `bootloader/`, or `make BENCH=1` in `source/` for
the bench version. The main `Makefile` never builds it.

**More detail:** [verified findings](../../docs/mcu/MCU_FIRMWARE_VERIFIED_FINDINGS.md) (sections 37 to 58 cover the
bench work) · [command reference](../../docs/mcu/MCU_COMMAND_REFERENCE.md) ·
[scripts](../../tools/README.md#microcontroller-stm32f105) · [all documents](../../docs/README.md#microcontroller-stm32f105)

## Confirming the CAN IDs on a car

The car's chip is read-protected, but that blocks only its flash. RAM and the CAN filter registers can still be read, and the filters hold every
ID the factory firmware accepts. The last 15 frames it received are in RAM.

> [!WARNING]
> **Only read. Never unlock the car's chip:** that erases it for good. The tool below has no flash commands.
> Do this parked. The box's microcontroller stops soon after the read, so the screen and reversing camera may go dark until the
> box loses power.

1. With the box unpowered, connect only three wires from the Pico to the box's debug header: GND, SWDIO and SWCLK
   ([wiring](../../docs/mcu/MCU_SWD_DEBUGPROBE_AND_RDP_EXPLOIT_GUIDE.md)). **Not 3.3V or reset.** Then plug it into a laptop.
2. Power up, engine running, parking brake on, foot on the brake. Wait until the box works normally.
3. Turn on the parking lights and the left indicator, select **reverse**, and turn the steering wheel a little.
4. Run `python3 tools/vehicle_snapshot_readonly.py --label reverse_left`. It takes about 2 seconds.
5. Back to park. Unplug the box's power for 10 seconds, and **remove the Pico**. Left connected, it drains the car's battery.

The output should show `self-check: PASS`, both missing IDs as `CONFIRMED`, and reverse, left, lights and steering as you set them, with the raw
frames. Repeat with the right indicator if left and right look swapped.

It can't show speed, engine speed or doors: the factory firmware doesn't accept those messages. That needs the
[listen-only recorder](../../tools/can-sniffer/README.md), which works on a protected bench chip but hasn't been on a real CAN bus yet.
