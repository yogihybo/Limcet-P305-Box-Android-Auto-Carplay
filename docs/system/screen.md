# Screen and camera

Part of [How it works](../HOW_IT_WORKS.md). Describes the system as it is now.

The panel is 800×480. The display controller stacks several layers in hardware, so programs draw
to their own layer and never copy each other's pictures.

| Layer | Device | Used by | Contents |
|---|---|---|---|
| OSD1 | `/dev/fb0` | `custom_ui` (LVGL, drawn by the CPU) | Menus. Made transparent to show what's beneath |
| Video 2 | `/dev/fb4` | `androidauto-sidecar` | Android Auto, decoded by the Hantro hardware through `libmfc.so` |
| Video 2, the same layer | driven by the kernel | `/dev/dvr` | Aftermarket reversing camera, from the RN6752 decoder |

Above all this, the **microcontroller** has a relay that switches the panel between our output and
the factory head unit's.

## Panel settings

Timing comes from `image/boot/arkdata.ini`. U-Boot applies it to its own logo and to the kernel's
device tree, so a different panel can be supported without rebuilding the kernel.

`/dev/ark_display` sets brightness, contrast, hue and saturation per layer. The backlight is
separate: a PWM, set through sysfs. Both are in `custom_ui/src/hal/display_ctrl.cpp`.

## Reversing camera

- The **microcontroller** tells `custom_ui` when reverse is selected. `custom_ui` also tries
  `/dev/carback`, a kernel device that doesn't exist on this box, so a warning about it in the log
  is normal.
- `/dev/dvr` starts the camera and adjusts its picture. **Frames can't be read back**: the picture
  goes straight to its layer.
- With a *factory* camera none of this happens. The microcontroller switches the relay.
- An aftermarket camera hasn't been confirmed working on the Prado.

## If you change something

- **Leave the pin setup in the kernel's `ark1668_lcdfb.c` alone.** It takes the LCD pins back from
  the I²C buses that share them. Without it, colours turn red.
- **Don't use I²C from Linux to reach the audio chip**, for the same reason. See [Sound](sound.md).
- **Only one thing may use a layer at a time.** Android Auto and the camera share one.

Code: `custom_ui/src/hal/{display,display_ctrl,video_layer,camera}.cpp`,
`custom_ui/micro_aap/src/aap_video.c`.
Background: [display](../reference/DISPLAY_SUBSYSTEM.md) ·
[stock display driver](../reference/ARK_DISP_STOCK_DECOMPILATION.md)
