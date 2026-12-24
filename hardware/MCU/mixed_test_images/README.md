# Mixed test images

> [!CAUTION]
> **Bench boards only.** These are neither the stock firmware nor the clean-room build, but half of each. None
> has ever been flashed in a car.

| File | Bootloader | Application |
|---|---|---|
| `combined_cleanroom_boot_factory_app_64k.bin` | Ours, from [`bootloader/`](../bootloader/README.md) | Stock, reconstructed, from [`live_dumps/`](../live_dumps/README.md) |

It was used to check that our bootloader can start the stock application.
