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
3. **Limcet Auto** appears with **Loaded U-Boot** under it, then **Loading SD**, and then the interface. The README
   [explains the messages](../../README.md#3-start-the-box).

Hold the car's HOME button for about two seconds to switch between the factory screen and the box.

The box is set up for the factory reversing camera. While parked, with your foot on the brake, select
reverse and check that the picture appears before you rely on it.

## 3. Connect a phone

Bluetooth starts by itself. Turn on Bluetooth and Wi-Fi on the phone, then:

1. Choose **Limcet Auto** in the phone's Bluetooth settings. The box accepts the pairing by itself.
2. Accept any prompts on the phone. The box sends it the Wi-Fi details over Bluetooth, the phone joins,
   and Android Auto fills the screen, hiding the box's own menus.

At later starts, the box reconnects to a paired phone by itself.

The Wi-Fi network is `Limcet Auto`. Each box makes its own random password the first time it starts, and
sends it to the phone over Bluetooth. To see it, go to **Settings → System & About → Wi-Fi Password**.
**New password** there replaces it, which disconnects anything on the Wi-Fi. If a phone then won't connect,
make it forget the box's Wi-Fi network and try again. Rewriting the card or stick also makes a new password.

CarPlay is experimental: see [how to test it](../../README.md#test-carplay-with-an-iphone). For CarPlay you can rely on, remove the card and
go back to the stock firmware.

## Running from a USB stick

The box's factory loader reads only the microSD slot, so a card has to stay in to supply U-Boot. U-Boot
can then start the system from a stick, which is easier to reach and swap than the card.

### Set it up

The README has [the steps](../../README.md#6-run-it-from-a-usb-stick-optional): write the same image to a card
and a stick, then plug in both with the ignition off.

On Linux, write the stick with the same `dd` command as the card. Run `lsblk` again first, because the
stick has a different device name.

### What U-Boot does

1. It reads its settings from `uEnv.txt` on the card. The copy on the stick isn't used.
2. It looks for a USB stick and loads the system from it.
3. If there's no stick, or its files can't be loaded, it loads the system from the card.
4. If that can't be loaded either, it starts the stock firmware.

To make it skip USB, add this line to `uEnv.txt` on the card: `uenvcmd=bootcheck && bootmmc`. Cards
written with an image older than 1.0.0-rc3 already have that line, so write them again.

If the new system starts loading but doesn't finish, three times in a row without losing power, U-Boot
goes straight to the stock firmware. It doesn't try the card in that case.

### Good to know

- **Plug the stick in before turning the ignition on, and leave it in.** The system runs from it.
- **Settings and paired phones are kept separately** on the stick and the card. If you start from the
  other one, you'll need to pair again.
- **A stick with only music or files on it is fine.** The box tries it, then starts from the card.
- **It uses the box's only USB port,** on the end of the cable harness. Wireless Android Auto doesn't need that port.
- **This is how the current version is tested in the car,** with the card supplying U-Boot.

## Going back to stock

Turn the ignition off, remove the card, and turn the ignition on.

If the system fails to start three times in a row without losing power, the bootloader starts the
stock firmware by itself. Turning the power off resets that count.

## Updating

Write the new image to the card. This erases the card, including settings and Bluetooth pairings.

## SSH access

SSH is off by default. Turn it on under **Settings → System & About → SSH Access**. Join `Limcet Auto`
from your computer, using the Wi-Fi password shown just below that switch, and connect:

```sh
ssh root@192.168.43.1      # password: root
```

The SSH password is the same on every box, so turn SSH off again when you're done. Each box creates
its own host key the first time it starts, so your computer will warn about a changed key after
you rewrite the card.

Logs: `/tmp/custom_ui.log` (interface), `/tmp/bluetoothd.log` (Bluetooth), `dmesg` (kernel). They
are lost at power-off. `/etc/prado-release` says which build is running.

## If it doesn't start

- **The stock interface appears:** if you never saw **Loaded U-Boot**, the box didn't read the card.
  Images 1.0.0 and 1.0.1 never start from a card; use 1.0.2 or later. Otherwise reseat the card, or write it
  again and check the checksum. Don't rearrange the files on it: `UBOOT.BIN` has to stay the first one. If you saw **Loading NAND**, the box read the
  card but couldn't start the new system from it.
- **Nothing appears:** remove the card and confirm stock still starts. Then write the card again, or
  try another one.
- **The interface runs but something doesn't work:** turn on SSH and look at the logs above. Include
  them when you report a problem.
- **It still never starts:** as a last resort, the
  [serial console](DEVICE_GUIDE.md#20-serial-console-recovery--monitoring) shows what happens before
  the interface. It means opening the box and soldering.
