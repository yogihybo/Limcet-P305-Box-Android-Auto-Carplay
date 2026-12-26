# ui-screenshot

Draws the interface's System Information page on a PC, for the picture in the main README. No box is needed.

## Make the picture

You need the base system built (`make base`) and the emulator:

```sh
sudo apt install qemu-user-static
```

Then, from the top of the repository:

```sh
make screenshot VERSION=v1.0.1
```

This writes `docs/images/system-info.png`. `VERSION` is the text shown as the software version; without it, you get the current
git version. If the emulator is somewhere else, add `QEMU_ARM=/path/to/qemu-arm-static`.

Look at the picture before committing it, and check that the caption in the main README still fits.

## How it works

1. `custom_ui` is compiled for the box as usual.
2. `main.cpp` is linked with all of that code except the interface's own `main()`. It gives LVGL an 800x480 picture in memory
   instead of the screen.
3. The program runs on the PC in `qemu-arm-static`, with the libraries from the base system.
4. It opens Settings, finds the button beside "System Information", presses it, and waits 2.5 seconds of the
   interface's time, because the processor reading needs two samples.
5. It saves the picture, and `ppm2png.py` turns it into a PNG.

The layout, fonts and colours are therefore exactly what the interface draws. The screen of a real box can look a little different in
colour and sharpness.

## The readings aren't live

A PC has no MCU, Bluetooth chip or ARK1668. The linker's `--wrap` option sends those calls to `main.cpp`:

| Reading | Where the value comes from |
|---|---|
| Kernel version | The kernel that is built in `linux-arkmicro` |
| BlueZ version | `tools/build-bluez.sh` |
| MCU version, DIP switches, processor, processor use, memory | Written in `main.cpp`, noted from the test car in December 2026 |

`main.cpp` also blocks `system()`, `popen()`, device access and writing files, so the interface can't change anything on the PC. A message
about `/data/settings.conf` is normal.

## When something changes

- **A new reading on the page:** if it comes from the box, supply it in `main.cpp`. If it replaces another function, add that function's
  compiled name (from `nm`) to `SHOT_WRAP` in `custom_ui/Makefile`.
- **"The System Information button wasn't found":** the label on the Settings page was renamed. Change it in `main.cpp`.
- **Another page:** push its `create_..._screen` function in `main.cpp` instead of Settings, and leave out the button press.
