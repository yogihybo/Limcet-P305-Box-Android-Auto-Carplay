# micro_carplay

Wireless CarPlay in C, for the same reason `micro_aap` is in C: the box has only 166 MB of memory.

**It can't connect a phone yet.** So far this is the protocol code, tested on a PC. Nothing here is in the image, and
no real iPhone has been involved. The plan is in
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

None of it opens a connection or a device itself. That comes next: Bluetooth, the Apple chip and the network.

## Testing

```sh
make test       # about 10 seconds, on the PC
make arm        # checks that it builds for the box
```

`make test` needs `gcc`, OpenSSL 3's headers and Python with `cryptography`. A simulated iPhone, written separately in
Python, pairs with our code and is recognised again. It also tries a wrong code, forged signatures and steps out of order.
The code is built with memory checks, so a bad access or leaked memory fails the test.

To compare with LIVI itself (needs Rust and about 2 GB, on the PC only):

```sh
tests/setup_reference.sh ~/livi-reference
make compare REFERENCE=~/livi-reference/cp-reference      # about a minute
```

This asks both programs the same few thousand random questions, damaged data included, and every answer must be the same.
There are two known differences, where ours is stricter:

- A request whose `Content-Length` isn't a number is refused. LIVI takes it for 0, and then the body for the next request.
- Some damaged property lists unfold into an endless number of values. We refuse those; LIVI keeps working on them.
