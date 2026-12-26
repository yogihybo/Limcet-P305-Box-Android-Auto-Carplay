# can-sniffer: record the car's CAN messages

Records the messages on the car's CAN bus through the box's own microcontroller (MCU) and a debug probe, to find which ones carry
speed, gear, fuel and so on.

**Tried so far:** on a PC only, with simulated chip registers (`make test`). Not yet on a bench board or in the car.

## Why it's safe for the car

- **It writes nothing to flash.** The recorder is a small program in the MCU's memory, gone when the power goes off. The probe is set up without
  any flash commands, so it can't erase the chip.
- **It can't send.** The CAN controllers are in silent mode, and the MCU's transmit pins stay inputs.

## Read protection

The car's MCU is read-protected (level 1). That blocks the debug probe from the **flash**, not from the memory and the CAN controller, which are all
the recorder uses.

- **Never unlock the chip.** Unlocking erases it completely, the factory bootloader included. This tool has no unlock command.
- With a probe connected, the chip can't run its own firmware until the power has been off. That's why the head unit goes dark.
- **Not yet proven on a protected chip.** Reading the memory of one worked on the bench (findings, section 49); loading and running a program there hasn't
  been tried. So try it on the bench board with protection switched on, before the car.

## What to expect

- **The head unit is off while recording:** no screen, touch or reversing camera. If you record a drive, someone else must
  run the laptop.
- **Afterwards, switch the car's power fully off and on.** The MCU stays stopped until then.
- **Don't leave the probe connected.** It has drained the car's battery flat before. Record with the engine running.

## Recording

You need the Raspberry Pi Pico probe on the MCU's debug pins, `openocd`, and an ARM compiler (`gcc-arm-linux-gnueabihf` works).

```sh
cd tools/can-sniffer
python3 can_record.py parked.csv --minutes 3
```

While it runs, type a note and press Enter each time you do something. Suggested notes:

1. **Parked, engine running:** `P`, `R`, `N`, `D` with your foot on the brake, `handbrake on`, `handbrake off`, `lights on`, `lights off`, `left indicator`,
   `right indicator`, `driver door open`, each steering wheel button, and `fuel` with what the gauge shows.
2. **Driving, with a passenger typing:** steady `40`, `60`, `80`, and the engine speed now and then.

The status line should show `0 missed by the PC`, a chip buffer that is full `0 times`, and errors of `00000000`.

## Reading it

```sh
python3 can_report.py parked.csv            # every ID, how often it comes and which bytes changed (*)
python3 can_report.py parked.csv --id 0B4   # one ID over time, between your notes
```

Meanings marked `guess` come from other Toyotas and aren't confirmed for the Prado.

## If nothing arrives

- **"The crystal didn't start":** the CAN speed is only approximate, so messages may be lost.
- **0 messages, no errors:** the MCU may have to switch on the CAN transceiver with a pin we haven't identified, or the bus is asleep. Switch the
  ignition on and try again.
- **0 messages, with errors:** the bus may not run at 500 kbit/s.

It replaces an older script, `can_sniffer.py`. That one set the CAN speed for the wrong clock, so it would have listened at 111 kbit/s
instead of 500, and it joined the bus in normal mode, where it could have disturbed the car's other modules. Don't use an old copy.
