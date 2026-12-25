# Testing Linux 6.18

> Kept as a record of the first tests. Linux 6.18 with the open video driver is now the normal setup.

Linux 6.18 first ran in the car on 25 December 2026. Screen, touch and the car's microcontroller worked. Android Auto
didn't: Wi-Fi got stuck while starting. The current images have two possible fixes for that and record what happens.

Test it in two stages, so that a problem points to one cause.

| Stage | Image | What's new |
| --- | --- | --- |
| 1 | `prado-custom-ui-6.18-stage1.img` | The kernel. Video still uses the vendor's `libmfc.so` |
| 2 | `prado-custom-ui-6.18-stage2.img` | The same, with video through the open Hantro driver |

## Before you start

- **Use a spare USB stick.** Keep the one that works now: going back is swapping sticks. Leave the microSD card
  with U-Boot alone.
- **Test with the car parked**, engine running or on a charger.
- Connect the serial cable if you can (115200 baud). If the box stops early, it's the only way to see why.
- The kernel can't write to the box's internal flash: the driver refuses unless told otherwise at start-up. Leave it that way.

If it doesn't start, wait. The watchdog restarts the box, and after three failed starts U-Boot starts the factory
system from internal flash. That's expected. It keeps starting the factory system until the power has been off, so
turn the box off, put the old stick back in, and turn it on.

## Stage 1

1. Write the image to the spare stick, put it in with the power off, then turn the power on.
2. Look at these, in this order. If one fails, note it and carry on.

| Check | Good |
| --- | --- |
| Screen | Menu appears, colours are right (white is white, no red tint) |
| Touch, wheel buttons | They respond |
| Backlight | The brightness slider works |
| Sound | Radio and other sources as before; no crackle |
| Reversing | Camera picture appears and goes away again |
| Bluetooth | Phone pairs |
| Android Auto | Connects, video is smooth, sound is right, for 15 minutes |
| Leave and return to Android Auto, 5 times | No old or torn picture |
| Turn the power off and on, 3 times | Starts each time |

3. Leave it on for at least two minutes once. The box writes `/data/system-report.txt` 75 seconds after each start.
   It also records the first five minutes in `/data/boot-log`. Get both over SSH, or from the stick's third partition
   on a Linux computer. **They're the most useful things to send back**, also if all went well. They contain Bluetooth
   and Wi-Fi addresses, so don't post them publicly.

4. If all is well, run `flash-backup` over SSH. It copies the factory system from the internal flash to
   `/data/flash-backup` and only reads the flash. Copy that folder to a computer and keep it private. There is no
   complete backup of this box's flash yet, and nothing should ever be written to it before there is one.

**Result, 25 December 2026:** the user reports that stage 1 works in the car: Android Auto, video, music,
voice prompts and the equaliser. A newly written stick has no saved pairing, and Android Auto can start
without one, so the phone may ask to pair in the middle of a session.

## Stage 2

Only after stage 1 works.

1. Close Android Auto and connect with SSH. Run `video-check`. It plays two clips and compares every picture with
   the right result. Both must say `PASS`.
2. Then use Android Auto as in stage 1.

If `video-check` fails, send its output and that of `dmesg`. Pictures that are wrong from the first one point to the
decoder's settings; wrong later on, to the reference pictures.

`video-check` also works in stage 1, but there you have to judge the picture yourself.

**Result, 25 December 2026:** everything works in the car with stage 2, as the user reports. The recording
confirms the open decoder ran (kernel `4947dd23d`): one start of about 105 seconds, two Android Auto
picture sessions, no decoder timeouts or crashes.

Once, at 93 s, decoder registers 18, 20, 22, 24 and 26 (reference pictures) still held their old value after
being written. The driver's check before each picture noticed and wrote them again. Without it, that
picture would probably have been decoded from the wrong reference. OpenP2000 met the same fault.

Still to do: a session of 10 minutes or more, repeated starts, and `video-check` on the box.
