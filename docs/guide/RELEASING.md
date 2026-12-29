# Building and releasing

## First time

The README has [the steps one by one](../../README.md#build-it-the-first-time) and explains
[how the two repositories fit together](../../README.md#two-repositories-one-image). In short:

```sh
make setup      # linux-arkmicro next to this repository, submodules, compilers, source packages
make doctor     # lists anything missing and the command that fixes it
make base       # kernel, U-Boot, root filesystem
```

Tested on 64-bit Debian 12. No root is needed except to install packages. On 24 December 2026
every step was run on a clean download, and the image passed all its checks. With two processor cores it took
about an hour. The kernel and several packages have been replaced since; each part was built and checked, but the
whole sequence hasn't been repeated on a clean download. That computer already had most of the programs installed, so please report any the list in the
README leaves out.

The U-Boot compiler, Linaro GCC 7.3.1-2018.05, is no longer offered by Linaro. `make setup` gets it
from the `toolchain` release of `linux-arkmicro` and checks it against the original checksum.

`image/linux-arkmicro.rev` names the `linux-arkmicro` commit that belongs with this version. After
changing the kernel, commit there and update this file:

```sh
git -C ../linux-arkmicro rev-parse HEAD > image/linux-arkmicro.rev
```

The 2.8 GB of vendor firmware in `firmware_dumps/` isn't downloaded, and you don't need it. To get it:
`git lfs pull --include="firmware_dumps/**" --exclude=""`

If only part of the base system changed, rebuild that part: `make kernel`,
`make uboot` or `make rootfs`.

## Everyday

```sh
make image      # -> dist/prado-custom-ui-dev.img, built and checked
```

Files in `image/rootfs.local/` are added on top. That directory is git-ignored; put your SSH public
key in `root/.ssh/authorized_keys` there to log in without a password.

For quick iteration, `custom_ui/scripts/run_on_device.sh` runs a new build without rewriting the
card.

## Screenshots

The README's picture of the System Information page is drawn on the PC by the interface's own code, in an ARM emulator:

```sh
sudo apt install qemu-user-static
make screenshot VERSION=v1.0.2      # -> docs/images/system-info.png
```

Make a new one when the page or the version changes, look at it, and commit it with the change.
[`tools/ui-screenshot`](../../tools/ui-screenshot/README.md) explains how it works, which readings are supplied, and how to draw another page.

## Release

1. Make a new [screenshot](#screenshots) with the release's version, then commit everything, in both repositories.
2. Tag it on this PC, because the box shows the tag as its version. Then build and check the package:

   ```sh
   git tag -a v1.0.0-rc1 -m "v1.0.0-rc1"
   make release VERSION=1.0.0-rc1
   ```

   This writes `prado-custom-ui-VERSION.img.xz`, a manifest (commits, kernel and U-Boot versions,
   component hashes) and `SHA256SUMS` to `dist/`. It leaves out `image/rootfs.local/`, and stops if
   the image would contain SSH keys or `linux-arkmicro` isn't at the expected commit.
3. Write **that image** to a card and go through the checklist on a real box.
4. Push both repositories, including the exact `linux-arkmicro` commit in the manifest. The image
   contains GPL software, so its source has to be available to anyone who gets the image.
5. Publish:

   ```sh
   git push origin v1.0.0-rc1
   gh release create v1.0.0-rc1 --prerelease dist/prado-custom-ui-1.0.0-rc1.*
   ```

### Hardware checklist

- [ ] Boots to `custom_ui` from a cold start and from a quick off/on
- [ ] Card only, **freshly written with this image**: shows **Loading SD**, and starts about as fast as before. Don't release without this one:
      1.0.0 and 1.0.1 couldn't start from a card, and it wasn't noticed because this was left out
- [ ] Card and a stick with the image: shows **Loading USB**, and `/data` is on `/dev/sda3`
- [ ] Card and a stick without the image: ends up starting from the card
- [ ] Card and a phone in the USB port at power-on: starts from the card
- [ ] Colours are right (no red tint)
- [ ] `video-check` over SSH says `PASS` twice
- [ ] Bluetooth pairs, and still connects after a power cycle
- [ ] Bluetooth connects after each of three restarts that keep the power on
- [ ] Wireless Android Auto: video, audio, touch, knob, steering-wheel buttons
- [ ] Wi-Fi network appears
- [ ] USB phone can be unplugged and plugged back in
- [ ] Reversing camera appears in reverse and goes away afterwards
- [ ] SSH toggle: off by default, on works, and the host key is in `/data/ssh/`
- [ ] Settings survive a power cycle
- [ ] Removing the card brings stock back
