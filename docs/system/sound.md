# Sound

Part of [How it works](../HOW_IT_WORKS.md). Describes the system as it is now.

```mermaid
flowchart LR
    M["Music<br/>48 kHz stereo"] --> V2["softvol2"]
    G["Navigation voice<br/>16 kHz mono"] --> V1["softvol1"]
    S["System sounds<br/>16 kHz mono"] --> V4["softvol4"]
    V1 & V2 & V4 --> EQ["carpi_eq<br/>equaliser, one per output"] --> V["volume, one per output"] --> D["dmix<br/>48 kHz"] --> DAC["ARK-SDDAC<br/>in the SoC"] --> A["amplifier"]
```

All of this is set up in `image/rootfs/etc/asound.conf`. The other `softvol` outputs in that file
are unused.

| Job | Done by |
|---|---|
| Playing Android Auto sound | `micro_aap/src/aap_audio.c`, one output per stream |
| Volume | `custom_ui/src/hal/audio.cpp` sets `softmaster1`, `2` and `4` by running `amixer` |
| Equaliser | `custom_ui` writes `/data/carpi_eq_params.bin`; the `carpi_eq` plugin reads it |
| Lowering volume in reverse | `apply_reversing_volume_cut()` in `audio.cpp` |
| Microphone | The external 3.5 mm jack, `micro_aap/src/aap_microphone.c` |

## Two chips, two owners

The BD37033 sound processor is on the board, but the **microcontroller** controls it, not Linux.
Linux only sends audio out through its own converter.

## Not available

- **Phone calls** use the factory head unit's own Bluetooth.
- **The factory (roof) microphone:** the Prado's microcontroller has no way to select it, so the
  switch in Settings does nothing.

## If you change something

- **Run `tools/sound-test.py`** after any change to `asound.conf` or the equaliser. The equaliser
  must stay before the volume: the other way round, the sound library aborts the program.
- **Heard in the car on 25 December 2026:** music and voice prompts, with the equaliser flat.
  Switching loudness on muted everything: the bass filter had a wrong sign and ran away. That is
  corrected and tested on a PC, not yet in the car. If the equaliser causes trouble, the
  `asound.conf` of 24 August (`5b6d5622`) works without it.
- **Volume limits:** that version allowed +10 dB for navigation and +5 dB for system sounds. It's
  0 dB now, to avoid distortion, so both are quieter at the same setting.

- **Never call volume functions from the interface thread.** `amixer` can block. Use
  `audio_control_worker()`, which also keeps changes in order.
- **Volume control names** appear in `asound.conf`, `audio.cpp` and `aap_session.c`, and must match.

The stutter that much of the investigation is about was fixed in the kernel in August 2026.

Background: [audio investigation](../reference/AUDIO_SUBSYSTEM_INVESTIGATION.md) ·
[BD37033](../reference/BD37033.md)
