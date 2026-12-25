# stock/

For working with the **vendor** firmware. `custom_ui` doesn't use anything here.

| Path | Contents |
|---|---|
| `build_factory_image.sh` | Makes an image that runs the factory interface from a microSD card or USB stick. Writes nothing to the box |
| `firmware_overlay/`, `rootfs.symlinks` | What that script changes in, and adds to, the factory's files in `firmware_source/` |
| `payloads/msn_autocopy/` | USB stick contents that open a shell on the vendor firmware |
| `payloads/sd_update_template/` | An example of the vendor's update package, which **writes the box's internal flash** |

## The factory interface on a card or stick

```bash
stock/build_factory_image.sh          # makes dist/factory-interface.img, in about half a minute
```

Write the image to a **spare** microSD card or USB stick (2 GB or more) with balenaEtcher or Raspberry Pi Imager. To
start from a USB stick, the box also needs a microSD card with this project's U-Boot, as for `custom_ui`.

The image has the factory's own programs, but not its kernel. The factory's Linux 3.4 can't start from a card or stick,
so the image uses this project's old **Linux 4.19**. The factory interface, Android Auto included, ran this way on a real
box in July and August 2026. **Images from this script haven't been tried on a box yet.**

If it doesn't start three times in a row, U-Boot starts the factory system in the internal flash instead.

**Without an image:** take the microSD card and USB stick out, and the box starts its own factory system.

SSH is off, because the image has no SSH keys. To use it, add your own keys as
`stock/firmware_overlay/etc/ssh/ssh_host_rsa_key` and `ssh_host_dsa_key`. Don't commit them.

### Building Linux 4.19

The script needs a built Linux 4.19, which `make setup` doesn't provide. Its source is the `archive/kernel-4.19` branch of
linux-arkmicro. From this repository's folder, after `make setup`:

```bash
A=$(realpath ../linux-arkmicro); K=$A-4.19
git -C $A worktree add --detach $K origin/archive/kernel-4.19      # the source, about 2 GB
ln -s $A/buildroot-external/toolchain $K/buildroot-external/       # the compilers
$K/build_kernel.sh

# The graphics driver
(
  source $K/env.source
  cd $K/gpu/known-good-pairing-6.2.4.p1.8/nxp-source-6.2.4.p1.8/kernel-module-imx-gpu-viv-src
  make -C $K/linux M=$PWD AQROOT=$PWD CONFIG_MXC_GPU_VIV=m modules
  cp galcore.ko $K/compiled_modules/lib/modules/4.19.*/
)
```

The script looks in `../linux-arkmicro-4.19`, then in `../linux-arkmicro`. For another folder, set `LINUX_4_19`.

## Older scripts

Until December 2026 this folder had an interactive card builder (`build_bootable_sdcard.sh`), now replaced by
`build_factory_image.sh`, and scripts that built packages for the internal flash (`build_update.sh`, `build_rootfs.sh`,
`build_userdata.sh`). `build_tools/` had the scripts that patched the factory U-Boot. Older notes in `docs/` still mention
them. They're in Git's history: `git show f405defe:stock/build_bootable_sdcard.sh`.
