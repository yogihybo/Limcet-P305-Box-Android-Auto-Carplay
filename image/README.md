# image/

Everything that turns `custom_ui` into an SD card. Run `make image` in the repository root.

| Path | Contents |
|---|---|
| `build.sh` | Builds the image. `--help` lists its options |
| `verify.sh` | Checks a finished image without hardware |
| `linux-arkmicro.rev` | The kernel repository commit that goes with this version |
| `boot/` | Files for the boot partition: logos, panel settings, stock fallback |
| `rootfs/` | Files laid over the Buildroot root filesystem: startup script, Wi-Fi, Bluetooth, sound |
| `rootfs.local/` | Your own SSH keys and changes. Git-ignored, never in a release |

`custom_ui` and the Android Auto program are added by `build.sh` and aren't stored here.
[Startup and storage](../docs/system/startup.md) explains what happens to it all on the box.
