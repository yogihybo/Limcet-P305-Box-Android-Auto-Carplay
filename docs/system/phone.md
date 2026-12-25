# Phone: Bluetooth, Wi-Fi and Android Auto

Part of [How it works](../HOW_IT_WORKS.md), which has the connection diagram. Describes the system
as it is now.

## Who does what

| Part | Job |
|---|---|
| `hci_uart` (Linux driver) | Resets the Bluetooth chip and sends its firmware, which it forgets without power. Started by `bluetooth-chip` |
| `bluetoothd` (BlueZ 5.88) | Runs Bluetooth |
| `bt-agent` | Accepts pairing requests. Started by `custom_ui` |
| `custom_ui` | Offers the Android Auto Bluetooth service, manages paired phones, passes the connection on |
| `androidauto-sidecar` | Wi-Fi, encryption, sound and input for the Android Auto session |
| `video-decoder` | Decodes the phone's video and puts it on the screen. Started by the sidecar for each video stream |
| `hostapd`, `udhcpd` | The access point and its addresses. Started by the sidecar through `/etc/wifi_ap.sh` |

## Life of a session

1. The phone connects to the Android Auto Bluetooth service.
2. `custom_ui` sends the open connection to the sidecar (`CONNECT_FD`).
3. The sidecar starts the access point and tells the phone its name, password and address.
4. The phone joins and connects to `192.168.43.1:5277`. It has 30 seconds.
5. When the session ends, the access point is switched off after 10 seconds, unless SSH is in use.

If nothing is paired, the box stays visible to phones. Afterwards the setting on screen decides.

## Commands from `custom_ui` to the sidecar

Text lines over `/tmp/androidauto-sidecar.sock`, one answer per line.

| Command | Effect |
|---|---|
| `CONNECT_FD` | Take over this Bluetooth connection |
| `STATUS`, `FOCUS` | Report the session's state, or who has the screen |
| `SHOW`, `HIDE` | Show or hide the video layer |
| `RESUME`, `NATIVE` | Ask the phone for its picture, or tell it our menus are showing |
| `TOUCH x y action`, `KEY code`, `ROTARY ticks` | Input |
| `NIGHT 0/1` | Day or night colours |
| `AUDIOFOCUS 0/1` | Whether Android Auto may play sound |
| `EQ bass mid treble loudness` | Equaliser |

Client: `custom_ui/src/hal/androidauto_client.cpp`. Server: `process_single_command()` in
`custom_ui/micro_aap/src/main.c`.

## Limits

- **CarPlay doesn't work here.** The vendor's `carplay` program isn't in the image, and
  `custom_ui/carplay/` is an empty placeholder. See
  [What CarPlay would need](../TECHNICAL.md#what-carplay-would-need).
- **A new Wi-Fi password disconnects the phone.** Each box makes its own, kept in `/data/wifi_password`.
  `custom_ui/micro_aap/src/aap_wifi_password.c` creates it, and everything else gets it from there.
- **`hal.conf` has no effect.** The file is installed, but nothing reads it.

Background: [Bluetooth](../reference/BLUEZ_AND_KERNEL_BLUETOOTH.md) ·
[Wi-Fi and stock Bluetooth](../reference/WIRELESS_AND_INIT.md) ·
[Android Auto code](../../custom_ui/micro_aap/README.md)
