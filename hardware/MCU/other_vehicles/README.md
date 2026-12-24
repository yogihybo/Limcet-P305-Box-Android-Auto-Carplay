# Microcontroller firmware for OTHER vehicles

> [!CAUTION]
> **Nothing in this folder is the Prado's firmware. Don't flash any of it.** It uses the wrong CAN messages for
> the car, and even starts at a different address (`0x08004000` instead of `0x08003000`).

It's kept because it's the same family of firmware, and comparing it helped explain the Prado's.

| File | What it is |
|---|---|
| `volvo_dcn32_v2.10_20240909_can_app.bin` | Volvo application, version `DCn32-VOLVO-V2.10-20240909` |
| `auto_upgrade.txt` | Empty file. On a USB stick, its presence tells the **stock** software to update the microcontroller |
| [`VOLVO_FIRMWARE_REVIEW.md`](VOLVO_FIRMWARE_REVIEW.md) | Analysis of the Volvo file. It calls it `can_app.bin`, the vendor's own name |

## More of them in the vendor dumps

These are in `firmware_dumps/`, which isn't downloaded by default:

| Folder | Vehicle |
|---|---|
| `firmware_dumps/MCU/DCn32-VOLVO-*` | Volvo, four versions. `V2.10-20240909` is the file above |
| `firmware_dumps/MCU/DCn32-ACURA-V1.01-20250409` | Acura |
| `firmware_dumps/CarSyncTech Toyota/` | Toyota Tacoma and Highlander, for a **different maker's** box |
