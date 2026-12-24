# Startup and storage

Part of [How it works](../HOW_IT_WORKS.md). Describes the system as it is now.

## Order of events

| Step | Runs | Where it's defined |
|---|---|---|
| 1 | Factory loader (internal flash) finds `UBOOT.BIN` on the card. It needs the ARK header, which the image builder adds | closed source; [notes](../reference/UBOOT_REVERSE_ENGINEERING.md) |
| 2 | U-Boot reads `uEnv.txt`, which says `bootcheck && bootmmc` | written by `image/build.sh` |
| 3 | `bootcheck` counts starts. After 3 unconfirmed ones it goes to the stock firmware | `u-boot/board/arkmicro/ark1668_limcet_p305/ark1668_boot_cmds.c` in linux-arkmicro |
| 4 | `bootmmc` loads the kernel and device tree, corrects the panel timing from `arkdata.ini`, and starts the kernel with a 20-second watchdog running | same file |
| 5 | `/etc/rc.d/rcS` prepares the system and starts `custom_ui` | `image/rootfs/etc/rc.d/rcS` |
| 6 | 30 seconds later `rcS` clears the counter, if `custom_ui` is running | end of `rcS` |

The counter is kept in memory at `0x0EFFF000`. It survives a restart but not a power cut, so
switching the car off and on also resets it.

Without `uEnv.txt` on the card, U-Boot tries USB, then the card, then the stock firmware. That's how a
[USB stick](../guide/INSTALL.md#running-from-a-usb-stick) is used. The card is still needed, because the
factory loader can't read USB.

## Storage

| Partition | Mounted | Written to by the box |
|---|---|---|
| 1, FAT, 64 MB | not mounted | Never |
| 2, ext4, 512 MB | `/`, read-only | Never: a power cut can't damage it |
| 3, ext4, the rest | `/data` | Yes. Checked at every start, and reformatted if it can't be repaired |

`/tmp` and `/var` are in memory.

## Not yet confirmed on the box

The start counter and the watchdog handover were written in November 2026 and hadn't been tested
on hardware at the time of writing. The test steps are in the
[U-Boot guide](../guide/UBOOT_BUILD_GUIDE.md).

## If you change something

- **Adding to `rcS`:** anything slow belongs in a background block, or it delays the interface.
- **Writing a file on the box:** it has to go in `/data` or `/tmp`.
- **Changing the kernel:** its modules and the GPU driver must be rebuilt too. `make kernel` does
  both, and the image builder refuses a mismatch.

Background: [U-Boot](../guide/UBOOT_BUILD_GUIDE.md) · [kernel](../reference/KERNEL_REFERENCE.md) ·
[internal flash layout](../reference/PARTITION_LAYOUT.md)
