# Car: touch, buttons, reverse and lights

Part of [How it works](../HOW_IT_WORKS.md). Describes the system as it is now, on the Prado.

An STM32F105 microcontroller (MCU) connects to the car and keeps its factory firmware,
`Limcet-V1.0-1302`. Linux only sees its messages on `/dev/ttyHS0` at 38400 baud. All of that is
handled in `custom_ui/src/hal/mcu_input.cpp`. The MCU's own firmware is a separate project:
[MCU firmware](../../hardware/MCU/README.md).

## From the car

| Message | Meaning | `custom_ui` uses it for |
|---|---|---|
| `0x01` | Lights and reverse | Night colours, reversing camera |
| `0x02` | Button or knob | Menus, or passed to Android Auto |
| `0x12` | Which picture is on the panel | Knowing when the factory screen is showing |
| `0x20` | Touch position | Menus, or passed to Android Auto |
| `0x30` | DIP switches on the box | System Information |
| `0x7F` | MCU firmware version | System Information |
| `0x04`, `0x05`, `0x0A`, `0x40` | Parking sensors, steering angle, other | Logged only |

## To the car

| Message | Meaning |
|---|---|
| `0x81` | Hello. The MCU answers with its current state |
| `0x82` | We're running; send touch |
| `0xA0` | A setting. The one that matters is ID `0x00`: `1` = factory camera, `0` = aftermarket |

`custom_ui` also sends `0x84`. The Prado's MCU ignores it.

## If you change something

- **Check facts against the ["Prado MCU: ground truth"](../mcu/MCU_COMMAND_REFERENCE.md) section.**
  Much of the older material describes the Volvo version of this firmware, which differs.
- **You don't need to flash the MCU** for anything in this project, and a bad flash in a car is
  hard to recover from. This project's own MCU firmware contains two CAN IDs that are guesses, so
  it must not be put in a car yet.

Background: [command reference](../mcu/MCU_COMMAND_REFERENCE.md) ·
[CAN bus](../reference/CANBUS.md) · [MCU documents](../README.md#microcontroller-stm32f105)
