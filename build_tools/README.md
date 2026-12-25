# build_tools/

| Script | Purpose |
|--------|---------|
| `inject_ark_header.py` | Adds the 96-byte ARK header (magic `0x12345678`) to a compiled U-Boot. The box's first loader, `Stepldr`, refuses one without it. `image/build.sh` runs it |
| `generate_boot_status_logos.py` | Draws the four startup pictures in `image/boot/` ("Limcet Auto" and a status message). Add `--preview FILE.png` to see them |

The scripts that patched the factory U-Boot, and the vendor's own Windows tools, were removed in December 2026. See
[`stock/README.md`](../stock/README.md#older-scripts).
