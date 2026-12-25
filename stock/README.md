# stock/

For working with the **vendor** firmware. `custom_ui` doesn't use anything here.

| Path | Contents |
|---|---|
| `build_factory_card.sh` | Makes a small card image that starts the factory interface from the box's internal flash. Writes nothing to the box |
| `payloads/msn_autocopy/` | USB stick contents that open a shell on the vendor firmware |
| `payloads/sd_update_template/` | An example of the vendor's update package, which **writes the box's internal flash** |

## Starting the factory interface

The factory system is still in the box's internal flash. The easiest way to start it is to **take the microSD card
out**. To start it with a card in, make one for it:

```bash
stock/build_factory_card.sh          # makes dist/factory-interface.img
```

Write the image to a **spare** microSD card with balenaEtcher or Raspberry Pi Imager. The box shows **Loading NAND**
and then the factory interface. It ignores a USB stick, unless the factory system can't be started.

U-Boot's `nandboot`, which the card uses, has started the full factory system on a real box. The card itself hasn't been
tried yet.

The factory system can't run *from* a card or stick: its kernel can't read either until its own system is running.

## Older scripts

Until December 2026 this folder also had scripts that ran the factory interface on this project's old Linux 4.19 kernel
(`build_bootable_sdcard.sh`, `firmware_overlay/`) and built packages for the internal flash (`build_update.sh`,
`build_rootfs.sh`, `build_userdata.sh`). `build_tools/` had the scripts that patched the factory U-Boot. Older notes in
`docs/` still mention them. They're in Git's history: `git show f405defe:stock/build_bootable_sdcard.sh`.
