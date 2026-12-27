# How it works

One page on what the parts are, how they connect, and where to look when you want to change or
fix something. It describes the `custom_ui` SD image. Stock firmware is covered in the
[device guide](guide/DEVICE_GUIDE.md).

## The short version

The box sits between the car and the factory screen. It contains two computers:

- **The microcontroller (MCU)** talks to the car. It reads the CAN bus, touch panel and buttons,
  and switches the screen between the factory picture and ours. It keeps its factory firmware.
- **The main processor (SoC)** runs Linux and everything you see. This is what the project replaces.

They're joined by one serial cable's worth of messages. On the Linux side, two programs do most of
the work: **`custom_ui`** draws the interface and handles the car, and
**`androidauto-sidecar`** handles the phone.

```mermaid
flowchart LR
    Car["Car<br/>CAN bus, touch, buttons"] --> MCU["Microcontroller<br/>factory firmware"]
    MCU <-->|"serial messages<br/>/dev/ttyHS0"| UI["custom_ui<br/>interface and car input"]
    Phone["Phone"] <-->|"Bluetooth<br/>via BlueZ"| UI
    UI <-->|"commands<br/>local socket"| AA["androidauto-sidecar<br/>Android Auto"]
    Phone <-->|"Wi-Fi<br/>TCP 5277"| AA
    UI -->|"menus /dev/fb0"| LCD["Screen"]
    AA -->|"video /dev/fb4"| LCD
    AA -->|"ALSA"| Sound["Speakers"]
    Cam["Reversing camera"] --> LCD
```

The menus are on one **hardware layer**, and Android Auto or an aftermarket camera on another. The
display controller stacks them, so `custom_ui` never copies video. It makes its own layer
transparent and lets the picture show through.

## What happens when...

### ...the box powers on

1. The factory loader in internal flash finds `UBOOT.BIN` on the SD card and runs it.
2. U-Boot adds one to a start counter. After three starts in a row that never finished, it gives up
   on the card and starts the stock firmware.
3. U-Boot loads the kernel, which mounts the root filesystem from the card.
4. `/etc/rc.d/rcS` checks and mounts `/data`, makes the root filesystem read-only, loads the GPU
   and Wi-Fi drivers, starts `custom_ui`, and brings up Bluetooth in the background.
5. After 30 seconds, if `custom_ui` is running, `rcS` clears the counter.

If `custom_ui` crashes, `rcS` restarts it a second later.

### ...a phone connects to Android Auto wirelessly

```mermaid
sequenceDiagram
    participant P as Phone
    participant U as custom_ui
    participant S as androidauto-sidecar
    P->>U: connects over Bluetooth
    U->>S: hands over the open Bluetooth connection
    S->>S: starts the Wi-Fi access point
    S->>P: network name, password, address (over Bluetooth)
    P->>S: joins Wi-Fi, connects to 192.168.43.1:5277
    S-->>P: video, sound, touch and buttons from here on
    U->>S: SHOW, HIDE, TOUCH, KEY, ROTARY, NIGHT...
```

`custom_ui` starts the sidecar when it's first needed, and its log lines go into `custom_ui`'s log. They're separate programs so that a failed
phone session can't take the interface down with it.

### ...you touch the screen or press a wheel button

Panel or CAN bus → MCU → serial message → `hal/mcu_input.cpp`. If a menu is showing, `custom_ui`
uses it. If Android Auto is showing, it goes to the sidecar as `TOUCH`, `KEY` or `ROTARY`, and on
to the phone.

### ...you select reverse

It depends on the **Aftermarket Reverse Camera** switch in Settings:

- **Off (factory camera):** the MCU switches the picture itself and stops reporting reverse. Linux isn't
  involved.
- **On:** the MCU reports reverse, and `custom_ui` shows the camera layer. This hasn't been
  confirmed with a real aftermarket camera on the Prado.

### ...sound plays

The sidecar opens one ALSA output per kind of sound, so each has its own volume. All three pass
through the equaliser and are mixed together.

| Sound | ALSA output | Volume control |
|---|---|---|
| Music | `softvol2` | `softmaster2` |
| Navigation voice | `softvol1` | `softmaster1` |
| System sounds | `softvol4` | `softmaster4` |

```mermaid
flowchart LR
    A["softvol1 / 2 / 4"] --> B["equaliser<br/>carpi_eq"] --> V["volume"] --> C["mixer<br/>dmix, 48 kHz"] --> D["SoC audio output"] --> E["amplifier"]
```

Phone calls don't come through here. They stay on the factory head unit's own Bluetooth.

## Where each part lives

| Part | Source | Ends up on the box as |
|---|---|---|
| Interface, car input | `custom_ui/src/` | `/usr/bin/custom_ui` |
| Android Auto | `custom_ui/micro_aap/` | `/usr/bin/androidauto-sidecar` |
| CarPlay, experimental | `custom_ui/micro_carplay/` | `/usr/bin/carplay-sidecar`, only when chosen in Settings |
| Video decoding | `custom_ui/video_decoder/` | `/usr/bin/video-decoder` |
| Equaliser | `custom_ui/ladspa_eq/` | `/usr/lib/ladspa/carpi_eq.so` |
| Startup, Wi-Fi, Bluetooth, sound setup | `image/rootfs/etc/` | `/etc/` |
| Kernel, U-Boot, drivers | [`linux-arkmicro`](https://github.com/yogihybo/linux-arkmicro) | SD partition 1, `/lib/modules/` |
| Base Linux system | Buildroot, in `linux-arkmicro` | the rest of partition 2 |
| Boot logos, panel settings, stock fallback | `image/boot/` | SD partition 1 |
| MCU firmware | [`hardware/MCU/`](../hardware/MCU/README.md) | **not installed**: the factory firmware stays |

`make image` puts these together:

```mermaid
flowchart LR
    K["linux-arkmicro<br/>kernel, U-Boot, Buildroot"] --> B["image/build.sh"]
    U["custom_ui<br/>compiled by the script"] --> B
    O["image/rootfs<br/>+ image/boot"] --> B
    B --> I["SD image"]
    I --> P1["1: boot files"]
    I --> P2["2: Linux, read-only"]
    I --> P3["3: /data, your settings"]
```

Inside `custom_ui/src/`: **`ui/`** is the screens, **`hal/`** is one file per piece of hardware or
service, and **`core/`** is settings, navigation and threads. `main.cpp` connects them.

## Things that have to agree

Most confusing faults come from changing one side of these and not the other.

| What | Defined in | Must match |
|---|---|---|
| Wi-Fi name and password | `/etc/hostapd/hostapd-custom_ui.conf` | `AAP_WIFI_AP_*` in `micro_aap/include/aap_wifi_setup.h`. The copies in `hal.conf` are **not used** |
| Box address `192.168.43.1`, port `5277` | `etc/wifi_ap.sh`, `micro_aap/src/main.c` | each other |
| Sidecar commands | `hal/androidauto_client.cpp` | `process_single_command()` in `micro_aap/src/main.c` |
| MCU messages | the car's MCU firmware | `hal/mcu_input.cpp`; see the [command reference](mcu/MCU_COMMAND_REFERENCE.md) |
| Volume control names | `etc/asound.conf` | `hal/audio.cpp`, `micro_aap/src/aap_session.c` |
| Equaliser settings file | `core/system_eq_params.h` | `ladspa_eq/carpi_eq.c` |
| Kernel and its modules | one `linux-arkmicro` build | each other; the image builder checks this |
| Start counter address `0x0EFFF000` | U-Boot | the last block of `rcS` |

## What is kept, and where

| Path | Contents | Survives a restart |
|---|---|---|
| `/data/settings.conf` | Settings changed on screen | Yes |
| `/data/bluetooth/` | Paired phones | Yes |
| `/data/ssh/` | This box's SSH host key | Yes |
| `/tmp/custom_ui.log`, `/tmp/bluetoothd.log` | Logs | No |

## Something's wrong: where to look

| Symptom | Start with |
|---|---|
| Stock firmware starts instead | Three failed starts, or the card wasn't read. See [installation](guide/INSTALL.md#if-it-doesnt-start) |
| No touch or buttons | `[HAL:MCU]` lines in `/tmp/custom_ui.log` |
| Phone won't pair | `/tmp/bluetoothd.log`, `hal/bluetooth.cpp` |
| Pairs, but Android Auto never starts | `[AA]` lines in `/tmp/custom_ui.log`: did the Wi-Fi access point start, did the phone reach port 5277? |
| Android Auto has sound but no picture | `aap_video.c`, and whether `custom_ui` made its layer transparent |
| Picture but no sound | `etc/asound.conf`, volume controls in `amixer` |
| Camera doesn't appear in reverse | The Aftermarket Reverse Camera switch first, then `[HAL:MCU] Reverse gear` lines |

## Going deeper

One page per part: [Startup and storage](system/startup.md) · [Screen and camera](system/screen.md) ·
[Sound](system/sound.md) · [Phone](system/phone.md) · [Car](system/car.md)

To build it: [Building and releasing](guide/RELEASING.md). For the chips, addresses, protocols and
research: [technical reference](TECHNICAL.md). Everything else: [documentation index](README.md).
