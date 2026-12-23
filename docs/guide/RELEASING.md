# Building and releasing

## Prerequisites

Tested on 64-bit Debian 12. No root is needed.

```sh
sudo apt install parted dosfstools mtools e2fsprogs kmod fakeroot rsync python3 tar xz-utils binutils
```

Clone [`linux-arkmicro`](https://github.com/yogihybo/linux-arkmicro) next to this repository and
build, following its README:

| Artefact | Built by |
|---|---|
| `linux/arch/arm/boot/zImage`, the device tree, and `compiled_modules/` | `build_kernel.sh` |
| `compiled_modules/lib/modules/4.19.192/galcore.ko` (GPU driver) | `gpu/known-good-pairing-6.2.4.p1.8/` |
| `u-boot/u-boot.bin` | `build_uboot.sh` |
| `buildroot/output/images/rootfs.tar`, and the toolchain `custom_ui` uses | Buildroot, `ark1668_ft_dyn_defconfig` |

After any kernel configuration change, rebuild `galcore.ko` too. The image build checks that every
module matches the kernel, and stops if one doesn't.

## Development image

```sh
./build_bootable_sdcard_dyn.sh       # -> sd_bootable/sd_boot_dyn.img
```

This compiles `custom_ui` and the Android Auto sidecar, then assembles the image. Files in
`firmware_overlay_dyn.local/` are added on top. That directory is git-ignored; put your SSH public
key in `root/.ssh/authorized_keys` there to log in without a password.

For quick iteration, `custom_ui/scripts/run_on_device.sh` runs a new build without rewriting the
card.

## Release

1. Commit everything, in both repositories.
2. Build the package:

   ```sh
   ./build_bootable_sdcard_dyn.sh --release 1.0.0-rc1
   ```

   This writes `prado-custom-ui-VERSION.img.xz`, a manifest (commits, kernel and U-Boot versions,
   component hashes) and `SHA256SUMS` to `dist/`. It leaves out `firmware_overlay_dyn.local/` and
   refuses to package an image containing SSH keys.
3. Check it without hardware:

   ```sh
   tools/verify_image.sh dist/prado-custom-ui-1.0.0-rc1.img --release
   ```
4. Write **that image** to a card and go through the checklist on a real box.
5. Push both repositories, including the exact `linux-arkmicro` commit in the manifest. The image
   contains GPL software, so its source has to be available to anyone who gets the image.
6. Tag and publish:

   ```sh
   git tag -a v1.0.0-rc1 -m "v1.0.0-rc1"
   git push origin v1.0.0-rc1
   gh release create v1.0.0-rc1 --prerelease dist/prado-custom-ui-1.0.0-rc1.*
   ```

### Hardware checklist

- [ ] Boots to `custom_ui` from a cold start and from a quick off/on
- [ ] Colours are right (no red tint)
- [ ] `lsmod | grep galcore` lists the GPU driver, and `dmesg` has no "Unknown symbol" lines
- [ ] Bluetooth pairs, and still connects after a power cycle
- [ ] Wireless Android Auto: video, audio, touch, knob, steering-wheel buttons
- [ ] Wi-Fi network appears
- [ ] USB phone can be unplugged and plugged back in
- [ ] Reversing camera appears in reverse and goes away afterwards
- [ ] SSH toggle: off by default, on works, and the host key is in `/data/ssh/`
- [ ] Settings survive a power cycle
- [ ] Removing the card brings stock back
