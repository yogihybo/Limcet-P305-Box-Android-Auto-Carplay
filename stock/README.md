# stock/

For working with the **vendor** firmware. `custom_ui` doesn't use anything here.

| Path | Contents |
|---|---|
| `build_bootable_sdcard.sh` | SD card running the vendor interface. [Guide](../docs/guide/BUILD_BOOTABLE_IMAGE.md) |
| `firmware_overlay/` | This project's changes to the vendor root filesystem |
| `build_busybox.sh` | Rebuilds BusyBox for it |
| `build_update.sh`, `build_rootfs.sh`, `build_userdata.sh` | Packages that **write the box's internal flash**. [Guide](../docs/guide/BUILD_FLASH_TOOL.md) |
| `payloads/` | USB stick contents that open a shell on the vendor firmware |

The three internal-flash scripts don't run as they are: they expect files that aren't in the
repository, such as `firmware_source/mtd3_env/uboot-env.txt`.
