# micro_carplay

Wireless CarPlay in C, for the same reason `micro_aap` is in C: the box has only 166 MB of memory.

**No real iPhone has been tried yet.** A simulated one runs whole sessions with video, sound, microphone, touch and
buttons, and gets the same answers as from LIVI. The program, `carplay-sidecar`, is in
images from 1.0.1 on, as an experiment. `custom_ui` starts it when CarPlay is chosen in Settings. In development images it
also runs a self-test after each start. The plan is in
[What CarPlay would need](../../docs/TECHNICAL.md#what-carplay-would-need).

Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI), rewritten from its Rust code. See [NOTICE](NOTICE).

## What is here

| Files in `src/` | What they do |
|---|---|
| `iap2_link`, `iap2_msg`, `iap2_session` | iAP2, Apple's protocol over Bluetooth: the link, its messages, and the talk that ends with "start CarPlay at this address" |
| `cp_rtsp` | Requests and answers on the CarPlay connection over Wi-Fi |
| `cp_pair`, `cp_srp` | Pairing (code 3939), recognising a paired phone, the Apple chip's proof, encryption of the connection |
| `cp_info` | What we tell the phone about the screen, touch, buttons and sound |
| `cp_store` | Our identity and the paired phones, kept in files |
| `cp_plist`, `cp_tlv8`, `cp_crypto`, `cp_buf` | Data formats, encryption (OpenSSL), buffers |
| `cp_clock`, `cp_screen`, `cp_rtp`, `cp_tunnel` | Inside a session: the shared clock, video, sound packets, iAP2 over Wi-Fi |
| `cp_control` | The phone's connection over Wi-Fi: which request gets which answer |
| `cp_mdns` | Announces CarPlay on the Wi-Fi network, instead of Avahi |
| `cp_chip`, `cp_i2c` | The Apple authentication chip |
| `cp_bluetooth`, `iap2_conn` | Offers the CarPlay services through BlueZ, and runs the link when a phone connects |
| `cp_session` | One CarPlay session: opens the streams, answers the phone, sends touches and buttons |
| `cp_video` | Hands the video to `video-decoder`, with the code Android Auto uses |
| `cp_sound`, `cp_mic`, `cp_codec` | Plays sound and records the microphone with ALSA; AAC (FFmpeg) and Opus |
| `cp_ui` | The socket for `custom_ui`, with the same commands as Android Auto's |
| `cp_net` | IPv6 on the Wi-Fi interface, sockets, the access point's settings |
| `main` | Ties them together in one loop, and the self-test |

## On the box

```sh
carplay-sidecar --check     # self-test without a phone, about 5 seconds
carplay-sidecar             # offers CarPlay until stopped
```

The self-test signs something with the Apple chip and checks the signature, registers the Bluetooth services, switches
IPv6 on, finds its own announcement on the network and connects to itself. Afterwards it leaves everything as it was.
Our key and the paired phones are kept in `/data/carplay`. The Wi-Fi name and password come from the running access
point's settings. Pairing over Bluetooth is `custom_ui`'s business.

While a phone runs CarPlay, the file `/tmp/carplay` exists. Commands come over `/tmp/carplay-sidecar.sock`, one per line:
`TOUCH x y DOWN|MOVE|UP`, `KEY` with an Android key number, `ROTARY steps`, `NIGHT 0|1`, `SHOW`, `HIDE`,
`AUDIOFOCUS 0|1`, `FOCUS` and `STATUS`.

How the sound is kept in time: a packet is heard a fixed time after it arrived, as the phone asks (at least 100 ms). It
waits in our queue, so a lost packet can be asked for again, and then up to 200 ms in ALSA's buffer. The phone's clock and
the sound chip's differ a little, so one sample per packet is left out or repeated when needed.

Not done or unknown:

- The real sound output, video decoder, Bluetooth service and Apple chip haven't been used with it.
- **Phone calls.** An iPhone may send a call's sound over CarPlay instead of through the factory head unit. The box has no
  microphone in this car, so a call could be silent on our side. Only a real iPhone can show this.
- The equalizer settings the phone or `custom_ui` sends are accepted but do nothing.

## Testing

```sh
make            # build/carplay-sidecar, for the box
make test       # about 100 seconds, on the PC
make test-arm QEMU_ARM=qemu-arm-static      # the box's own build and libraries, in an emulator
```

The tests need `gcc`, OpenSSL 3's headers, `dbus-daemon`, and Python with `cryptography`, `numpy`, `dbus` and `gi`. They have two
parts, and are built with memory checks, so a bad access or leaked memory fails them:

- `tests/compare.py` tests the protocol code. A simulated iPhone, written separately in Python, pairs and is recognised
  again. It also tries a wrong code, forged signatures and steps out of order.
- `tests/box.py` runs the whole program in a virtual network, with a stand-in for BlueZ and a pretended Apple chip. The
  simulated iPhone connects over Bluetooth, is told the address, finds the announcement, connects over IPv6, pairs and
  switches to encryption. It also breaks things: the chip, Bluetooth, the network.
- `tests/session.py`, part of `box.py`, runs whole sessions. The sound card is a pretended one that runs slightly too fast
  and writes what it plays to files, which are then checked: pitch, start, gaps, volume. Packets get lost or swapped, the
  decoder dies, damaged requests arrive, and the phone disappears without a word. These tests depend on timing, so run
  them on a computer that isn't busy.
- `tests/ui_client.cpp`, also part of `box.py`, runs `custom_ui`'s own code for choosing and using the phone's program:
  changing between Android Auto and CarPlay, touches, and what happens when the program dies.

To compare with LIVI itself (needs Rust and about 2 GB, on the PC only):

```sh
tests/setup_reference.sh ~/livi-reference
make compare REFERENCE=~/livi-reference/cp-reference      # about two minutes
```

This asks both programs the same few thousand random questions, damaged data included, and every answer must be the same.
Then the simulated iPhone runs the same random sessions with both, and gets the same answers and commands.
There are three known differences, where ours is stricter:

- A request whose `Content-Length` isn't a number is refused. LIVI takes it for 0, and then the body for the next request.
- Some damaged property lists unfold into an endless number of values. We refuse those; LIVI keeps working on them.
- Damaged property lists that give their numbers no width, or have names that aren't text. LIVI reads something into them.
