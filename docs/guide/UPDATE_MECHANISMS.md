# Update Mechanisms — Reference

Background doc for [Device Guide §10.0 Update Mechanisms](DEVICE_GUIDE.md#100-update-mechanisms).

**Status:** Reference — full quick-start steps, the `update` script keyword list, and safety
detail behind §10.0's summary.

## Flashing via SD Card

On power-on, U-Boot checks for a FAT32 SD card. If a file named `UpConfig` is present in the SD root, U-Boot runs `arkupdate`, which reads the `update` script and flashes each listed partition in sequence. After completion the unit reboots — remove the SD card so it doesn't re-flash. See [`docs/reference/PARTITION_LAYOUT.md`](../reference/PARTITION_LAYOUT.md) for offsets and sizes.

## Quick start

**Steps 1 and 2 — Build the images and the update script**

The scripts that did this were removed in December 2026, because files they needed aren't in the repository. See
[`stock/README.md`](../../stock/README.md#older-scripts). An example package is in `stock/payloads/sd_update_template/`.

**Step 3 — Prepare SD card**

Format as FAT32 (max 32 GB). Copy everything from `firmware_source/sd_update_template/output/` to the SD root.

**Step 4 — Flash**

1. Power off the head unit
2. Insert the SD card
3. Power on — update progress shown on screen
4. Wait for automatic reboot (do **not** interrupt power)
5. Remove the SD card

## Manual update script

The `update` file is a plain list of partition keywords, one per line — **not** raw U-Boot commands. `arkupdate` has the NAND offsets and sizes for each keyword compiled in; the SD file never states them:

```
uboot
bootlogo
kernel
filesystem
userdata
arkdata
reversingtrack
bootanimation
```

Confirmed against the reference packages (`firmware_dumps/Holden firmware update/update`, `firmware_dumps/Prado firmware recovery holden based/update`, `firmware_source/sd_update_template/update.example` — all identical) and cross-checked against the literal `"*****Now update <name> ......"` strings compiled into `uboot.bin`. Note `filesystem` is the keyword for the rootfs partition, and `kernel` expects a file named `zImage` on the SD card, not `kernel.img` or similar — filenames must match exactly what's shown in the [NAND Partition Layout](DEVICE_GUIDE.md#90-nand-partition-layout) table.

`uboot-env` and `unicode` are deliberately left out of `stock/build_update.sh`'s generated `update` file — neither is an independent arkupdate keyword:

- **U-Boot Env — confirmed on real hardware**: it's only flashed as a side effect of updating `uboot` itself, not addressable on its own — matching its distinct compiled-in message format (`"Update U-boot-Env ......"` vs `"*****Now update X ......"` for everything else), which marks it as a sub-step of the `uboot` routine rather than a top-level keyword. Selecting U-Boot Env without also selecting U-Boot is a no-op on the device. `stock/build_update.sh` warns in both directions: env selected without uboot (no-op), and uboot selected without env (flashing uboot touches env regardless, so its resulting state without a known-good `uboot-env.bin` alongside it isn't confirmed).
- **Unicode** — mechanism still unconfirmed; no reference package includes it either.

Both stay flashable manually from the U-Boot prompt instead — see [§5.0 U-Boot Prompt](DEVICE_GUIDE.md#50-u-boot-prompt).

## Safety notes

- **Never flash S-Loader (Nboot) via SD** — corruption bricks the board (requires JTAG to recover)
- **U-Boot** writes to both primary (`0x20000`) and backup (`0xA0000`) slots with the same binary, and also touches U-Boot Env as a side effect — see above
- **userdata flash** erases all paired BT devices, call history, and user settings — recreated on first boot
- **rootfs flash** replaces the entire filesystem; bad block at 0x5FA0000 is handled automatically
