# Installing the `custom_ui` image

You need a Limcet P305/P306 box, a microSD card of 2 GB or more, and a computer with a card reader.
Nothing on the box's internal flash changes.

The card slot is on the rear of the box, so you need access to it. A microSD extension ribbon cable
makes later card changes much easier. If the box doesn't start with one fitted, try the card directly
in the slot.

## 1. Write the card

Download `prado-custom-ui-VERSION.img.xz` and its `SHA256SUMS` file from the project's
[Releases page](https://github.com/yogihybo/Limcet-P305-Box-Android-Auto-Carplay/releases), or
[build them yourself](RELEASING.md).

**Windows or macOS:** open the `.img.xz` file in [balenaEtcher](https://etcher.balena.io/) or
[Raspberry Pi Imager](https://www.raspberrypi.com/software/) (choose **Use custom**, and say no to
customising the settings) and write it to the card.

**Linux:** find the card's device name with `lsblk` first. `dd` erases whatever you point it at.

```sh
sha256sum -c prado-custom-ui-VERSION.SHA256SUMS
xzcat prado-custom-ui-VERSION.img.xz | sudo dd of=/dev/sdX bs=4M status=progress conv=fsync
```

Use a microSD card. A USB stick doesn't work by itself; see [Running from a USB stick](#running-from-a-usb-stick).

## 2. Start it

1. Turn the ignition off and wait for the box to power down.
2. Put the card in the microSD slot, on the rear of the box near the cable connectors, and turn the
   ignition on.
3. A Toyota logo appears with **Loaded U-Boot**, then **Loading SD**, and then the interface. The README
   [explains the messages](../../README.md#3-start-the-box).

Hold the car's HOME button for about two seconds to switch between the factory screen and the box.

The box is set up for the factory reversing camera. While parked, with your foot on the brake, select
reverse and check that the picture appears before you rely on it.

## 3. Connect a phone

Bluetooth starts by itself. Turn on Bluetooth and Wi-Fi on the phone, then:

1. Choose **Prado CustomUI** in the phone's Bluetooth settings. The box accepts the pairing by itself.
2. Accept any prompts on the phone. The box sends it the Wi-Fi details over Bluetooth, the phone joins,
   and Android Auto fills the screen, hiding the box's own menus.

At later starts, the box reconnects to a paired phone by itself.

The Wi-Fi network is `custom_ui_wifi`, password `88888888`. The password is the same on every box,
so anyone in range can join it. Changing it means building your own image: it's set in
`image/rootfs/etc/hostapd/hostapd-custom_ui.conf` and again in
`custom_ui/micro_aap/src/main.c`, and the two must match.

CarPlay isn't available in this interface. Remove the card to use it on the stock firmware.

## Running from a USB stick

This is handy for development, because the stick is easier to swap than the card. The box's factory
loader only reads the SD slot, so a card with the bootloader has to stay in.

1. Write the image to the USB stick, the same way as to a card.
2. Format a microSD card as FAT32. Copy these files to it from the stick's first partition: `UBOOT.BIN`,
   `arkdata.ini`, `reversingtrack.raw` and the `bootlogo*.raw` files.
3. **Don't copy `uEnv.txt` or `zImage`.** The first tells the box to start from the card, and without
   the second it falls back to stock when the stick isn't plugged in.
4. Put in both and turn the ignition on.

Settings are kept on the stick. Earlier versions of this system started this way in testing, but it
hasn't been tried with this image. The stick takes up the box's only USB port.

## Going back to stock

Turn the ignition off, remove the card, and turn the ignition on.

If the system fails to start three times in a row without losing power, the bootloader starts the
stock firmware by itself. Turning the power off resets that count.

## Updating

Write the new image to the card. This erases the card, including settings and Bluetooth pairings.

## SSH access

SSH is off by default. Turn it on under **Settings → System & About → SSH Access**, join
`custom_ui_wifi`, and connect:

```sh
ssh root@192.168.43.1      # password: root
```

The password is the same on every box, so turn SSH off again when you're done. Each box creates
its own host key the first time it starts, so your computer will warn about a changed key after
you rewrite the card.

Logs: `/tmp/custom_ui.log` (interface), `/tmp/bluetoothd.log` (Bluetooth), `dmesg` (kernel). They
are lost at power-off. `/etc/prado-release` says which build is running.

## If it doesn't start

- **The stock interface appears:** if you never saw **Loaded U-Boot**, the box didn't read the card.
  Reseat it, or write it again and check the checksum. If you saw **Loading NAND**, the box read the
  card but couldn't start the new system from it.
- **Nothing appears:** remove the card and confirm stock still starts. Then write the card again, or
  try another one.
- **The interface runs but something doesn't work:** turn on SSH and look at the logs above. Include
  them when you report a problem.
- **It still never starts:** as a last resort, the
  [serial console](DEVICE_GUIDE.md#20-serial-console-recovery--monitoring) shows what happens before
  the interface. It means opening the box and soldering.
