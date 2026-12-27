# micro_carplay

Wireless CarPlay in C, for the same reason `micro_aap` is in C: the box has only 166 MB of memory.

**It can't show CarPlay yet.** An iPhone could find the box, pair and set up encryption; the session with video, sound
and touch isn't written. No real iPhone has been involved so far. The program, `carplay-sidecar`, is only in development
images, where it runs a self-test and stops. The plan is in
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

| `cp_control` | The phone's connection over Wi-Fi: which request gets which answer |
| `cp_mdns` | Announces CarPlay on the Wi-Fi network, instead of Avahi |
| `cp_chip`, `cp_i2c` | The Apple authentication chip |
| `cp_bluetooth`, `iap2_conn` | Offers the CarPlay services through BlueZ, and runs the link when a phone connects |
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

## Testing

```sh
make            # build/carplay-sidecar, for the box
make test       # about 40 seconds, on the PC
make test-arm QEMU_ARM=qemu-arm-static      # the box's own build and libraries, in an emulator
```

The tests need `gcc`, OpenSSL 3's headers, `dbus-daemon`, and Python with `cryptography`, `dbus` and `gi`. They have two
parts, and are built with memory checks, so a bad access or leaked memory fails them:

- `tests/compare.py` tests the protocol code. A simulated iPhone, written separately in Python, pairs and is recognised
  again. It also tries a wrong code, forged signatures and steps out of order.
- `tests/box.py` runs the whole program in a virtual network, with a stand-in for BlueZ and a pretended Apple chip. The
  simulated iPhone connects over Bluetooth, is told the address, finds the announcement, connects over IPv6, pairs and
  switches to encryption. It also breaks things: the chip, Bluetooth, the network.

To compare with LIVI itself (needs Rust and about 2 GB, on the PC only):

```sh
tests/setup_reference.sh ~/livi-reference
make compare REFERENCE=~/livi-reference/cp-reference      # about a minute
```

This asks both programs the same few thousand random questions, damaged data included, and every answer must be the same.
There are two known differences, where ours is stricter:

- A request whose `Content-Length` isn't a number is refused. LIVI takes it for 0, and then the body for the next request.
- Some damaged property lists unfold into an endless number of values. We refuse those; LIVI keeps working on them.
