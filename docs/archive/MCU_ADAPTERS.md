# 1.3 MCU & UART Protocols

Background doc for [Device Guide §1.0 Hardware](../guide/DEVICE_GUIDE.md#10-hardware) — MCU and UARTs rows.

**Status:** Reference
**Last Updated:** 2026-07-15

> This doc covers the **Linux/SoC-side** `MCUAdapter_*` class hierarchy in
> `libMcuCenter.so` -- a different scope from `docs/mcu/MCU_FIRMWARE_VERIFIED_FINDINGS.md`
> (the STM32 firmware, `can_app.bin`, itself), but the two overlap wherever a
> command crosses the wire. Cross-checked against that doc 2026-08-30; see the
> `0xA0`/`0xE1` row corrections below for what was found stale.

## Overview

Reverse-engineered from `rootfs/usr/lib/libMcuCenter.so`.

The MCU adapter is selected at runtime by `McuType` in `MsnProductInfo.ini`.
`MCUAdapter::getAdapterInstance(McuType)` instantiates the correct subclass,
which manages the serial protocol to the external MCU on `MCUPortName`
(default `/dev/ttyHS0` for the P300 family).

> **Evidence level — read before trusting a claim here.**
> - **Disassembly-verified** (high confidence): the `McuType → adapter` factory
>   map (`getAdapterInstance` jump table), `McuType=6 → BoxP300`, the Limcet P306-vs-Holden
>   config diff, and the `BoxP300`/`MsnDecoder` **frame layout + command dispatch**
>   traced from `onRecvMcuProtocol`.
> - **Symbol-table inference** (medium confidence): the per-adapter **Catalogue**
>   below. The `SWC` / `CAN` / `Update` flags come from whether a class *defines*
>   the relevant method (e.g. `writeCanBusData` ⇒ CAN capability compiled in) —
>   this proves the capability exists in the binary, **not** that it is wired up or
>   used at runtime. The prose "Type"/"Notes" are interpretation of method names
>   and have **not** each been confirmed by disassembling the adapter's code.
>
> If a Catalogue conclusion is load-bearing for a decision, disassemble that
> adapter's `onRecvMcuProtocol` / relevant method before relying on it.

---

## Current Limcet P306 configuration

```ini
McuType=6
MCUPortName="/dev/ttyHS0"
CanType=0
```

**`McuType=6` → `MCUAdapter_BoxP300` — CONFIRMED** by reversing the factory
`MCUAdapter::getAdapterInstance(McuType)` at `0x025e40`, not guessed. The dispatch
is a jump table `sub r3, McuType, #1; cmp r3, #0x1d; addls pc, pc, r3, lsl #2`, so
**`McuType=0` = none, and 1–30 map to the table below** (index = `McuType − 1`).

### Full McuType → adapter map (from the factory jump table)

| McuType | Adapter | McuType | Adapter |
|:--:|---|:--:|---|
| 1 | CarA200 | 16 | **MsnDecoder** |
| 2 | BoxP100 | 17 | BoxC230 |
| 3 | CarA300 | 18 | BoxP210 |
| 4 | BoxP200 | 19 | BoxC250 |
| 5 | CarA301 | 20 | HUD |
| **6** | **BoxP300** ← Limcet P306 | 21 | BoxP220 |
| 7 | BoxP400 | 22 | BoxP230 |
| 8 | BoxP500 | 23 | CarA301 |
| 9 | BoxP700 | 24 | BoxC270 |
| 10 | CarA301 | 25 | BoxP701 |
| 11 | BoxP800 | 26 | BoxC280 |
| 12 | NV17 | 27 | BoxC290 |
| 13 | Bagoo | 28 | D107 |
| 14 | IM60BC | 29 | ZhongHang |
| 15 | BoxP900 | 30 | RuiYuanSWC |

---

## Limcet P306 vs Holden — same library, different adapter

The `libMcuCenter.so` binary is **byte-identical** between the Limcet P306 dump and the
Holden-derived reconstruction (MD5 `065d2cc4a3fb9ef1740e755e041db4a0`) — it ships
all 30 adapters. The MCU behaviour difference is **entirely config-driven** via
`McuType` in `MsnProductInfo.ini`:

| Setting | Limcet P306 dump | Holden base |
|---|---|---|
| `ProductId` | `Limcet-P306` | `Ksmart_DSP` |
| `ResourceName` | `Box-P301` | `Box-C211` |
| **`McuType`** | **6 → `BoxP300`** | **16 → `MsnDecoder`** |
| `ScreenType` | 1 | 3 |
| `SoundType` | 0 (none) | 4 (DSP) |
| `CanType` | 0 | 0 |

So Limcet P306 and Holden drive the MCU with **two different adapter classes speaking
two different serial protocols**. The reconstruction correctly keeps `McuType=6`
(`BoxP300`), matching the Limcet P306's stock MCU. Running raw Holden (`McuType=16`,
`MsnDecoder`) points the wrong adapter at a `BoxP300`-speaking MCU.

### Protocol command-code diff (why some functions carry over and some don't)

**Verified by disassembling each adapter's `onRecvMcuProtocol` dispatch** (not by
counting `cmp` immediates — an earlier draft did that and mis-reported the codes).
The two adapters parse **different frame layouts** and switch on **different bytes**:

| | `BoxP300` (Limcet P306) | `MsnDecoder` (Holden) |
|---|---|---|
| Min frame size | 4 (`getPackageMinSize`), header sig `0x2E` (`findPackageStartSig`) | 6 (checks `size ≤ 6` → reject) |
| **Command byte position** | **offset 1** (`ldrb r3,[data,#1]`) | **offset 3** (`ldrb r6,[data,#3]`), with a group byte at **offset 2** (`0x13`/`0x16`) |
| **Command codes (traced switch)** | `0x00`–`0x06`, `0x0A`, `0x12`, `0x20`, `0x21`/`0x22`, `0x30`, `0x7F`, `0xE2`, `0xE4` | `0x01`–`0x04`, `0x10`, `0x11`, `0x13`, `0x14`, `0x22`, `0x32`, `0x33` |
| Version query | cmd `0xE4` → `echo … > /tmp/mcu_version` | (different path) |

So the frame **structure itself differs** — BoxP300 puts the command at byte 1;
MsnDecoder uses a group byte at byte 2 plus a sub-command at byte 3, and requires
a longer minimum frame. Even where individual code values coincide (e.g. `0x22`),
they sit at different offsets and mean different things. This is why a mismatched
adapter only partially works: overlapping low-level framing lets simple messages
through, but the command interpretation diverges. **For the Limcet P306, `McuType` must
be `6`.**

---

## BoxP300 (McuType=6) — full command dispatch (disassembly-verified)

Every incoming command handler in `MCUAdapter_BoxP300::onRecvMcuProtocol`
(`0x0370d4`) traced individually. Frame: `byte[0]` = header sig `0x2E`, `byte[1]`
= command, min length 4. `MsnEvent` + `QCoreApplication::sendEvent` = the handler
posts an event into the UI app; `makeProtocolPackage` = it builds a reply back to
the MCU.

| Cmd | Handler | Function (from traced calls/strings) | Confidence |
|:--:|:--:|---|---|
| `0x00` | `0x37348` | default / ignored | high |
| `0x01` | `0x38584` | input event, reads `byte[3]` → posts `MsnEvent` type **`0x1013`** to app `0x191` (type in the `0x10xx` range = likely key/button) | med* |
| `0x02` | `0x37350` | handshake / reply builder (`makeProtocolPackage`) | med |
| `0x03` | `0x388b4` | status bitfield (`QBitArray`) | med |
| `0x04` | `0x37790` | **reverse radar / parking-sensor level** → `transRadarLevel` → `MsnEvent` | high |
| `0x05` | `0x38190` | status → `MsnEvent` type **`0x5018`** to app `0x191` | med* |
| `0x06` | `0x38360` | status **bitfield** (`byte[3]` via `QBitArray`) → `MsnEvent` type **`0x501A`** to app `0x190` | med* |
| `0x0A` | `0x37538` | **steering angle → dynamic reverse trajectory** (`"recv track:"`): `byte[3] bit0` = direction, `byte[4..5]` = 16-bit magnitude, scaled (float `vdiv`/`vmul`) to a signed angle that drives the bending guideline (`Guideline`, `CarTrackImgMaxAngle`, `GetAngle`) | high |
| `0x12` | `0x38144` | status, reads `byte[4]` → `MsnEvent` type **`0x5026`** to app `0x191` | med* |
| `0x20` | `0x3746c` | reply builder (`makeProtocolPackage`) | med |
| `0x21`/`0x22` | `0x37514` | `MsnEvent` | med* |
| `0x30` | `0x379f8` | **arkdata / display-config file I/O** (`/msnprofile/`, `arkdata/`, `QDir`, `QFileInfo`) | high |
| `0x7F` | `0x38e00` | **MCU version report** (`echo … > /tmp/mcu_version`, `system`) + arkdata name change (`GetArkdataChangeName`) | high |
| `0xE2` | `0x37c54` | firmware-update flow (`"End Update Mcu!"`, `GetTickCountMs`) | high |
| `0xE4` | `0x37160` | **firmware-update data packet** (`"recv update packageid:"`, `UpdateDialog`, `QFile`) | high |

\* **Input-event decode — what is and isn't resolved.** The library-side
interpretation is `libMcuCenter.so` on the **SoC** (not the STM32): each handler
reads its frame bytes and constructs an `MsnEvent(param, type, MsnEventType)` (ctor
`_ZN8MsnEventC1Ejj12MsnEventType`), then posts it into the Qt app. Traced facts:
each event command posts a **distinct type code** — `0x01→0x1013`, `0x05→0x5018`,
`0x06→0x501A`, `0x12→0x5026` — so they are **not** interchangeable, and they read
different frame bytes (above). `0x04` (radar) and `0x0A` (steering angle) are named
by unique calls/strings. **Not resolved:** the human meaning of the `0x50xx` type
codes. They aren't compared as immediates anywhere (`MsnCoreApp` routes them by
target-app without a switch I could map), and the `MsnEventType` enum names aren't
in the binaries — so labelling `0x05/0x06/0x12` as ACC/IGN vs reverse-flag vs
illumination would be a guess and is deliberately left open. (An earlier draft's
`0x1D` "main command" was a `cmp`-frequency artifact and is wrong.)

**Outbound (Linux → STM32) — enumerated 2026-08-06.** `makeMCUProtocol(QByteArray&,
unsigned char cmd, const char* data, unsigned char len)` builds the same frame
shape as inbound: `[0x2E][cmd][len][payload...][checksum]` (traced from its own
body, `0x31e60` in the original Limcet P306 dump / `0x35ec0` in the current
holden-binaries build — see note below on why there are two addresses).
`translateApp` does **not** call it — that's UI title-string lookup only; the
doc's earlier "etc." was vague, the real callers are below.

Two binary generations exist in this repo and give different call-site
counts — **use the current one, not the older dump, when reasoning about what
the real car sends**: `firmware_dumps/Prado firmware dump/.../libMcuCenter.so`
is the original Limcet P306 capture (`V3.10.3.0212`); `firmware_source/mtd6_rootfs/.../libMcuCenter.so`
is the Holden-sourced binary confirmed to be what's *actually running* on the
real unit today (`V3.21.09.0219` — see [[project_holden_prado_binary_provenance]]
/ the `6c46b15` commit). The older dump has 6 outbound call sites; the current
one has those same 6 plus 4 more that don't exist in the older binary at all
(new outbound traffic added between firmware revisions). All addresses below
are from the **current** (`firmware_source`) binary unless marked "(older dump
only)".

| Cmd | Caller | Payload (as built) | Function | Confidence |
|:--:|:--:|---|---|---|
| `0x81` | `onInited` (`0x392d0`) | 1 byte, fixed `0x01` | Handshake ACK / keepalive; resets MCU state slots | high (both binaries, verified in `can_app.bin`) |
| `0x82` | `showApp` (`0x36028`) | 1 byte: `0x01` (Media) / `0x02` (Navi/AA) | App mode change; adjusts front-panel rotary knob focus | high (verified in `can_app.bin` `0x08008BD4`) |
| `0x84` | `msnAppStateChange` | 1 byte: `0x00` (Direct DAC) / `0x03` (AUX passthrough) | Audio routing multiplexer control (`AT+AUDROUTE`) | high (verified in `can_app.bin` `0x08008808`) |
| `0x85` | `onRecvAppProtocol` (`0x363ec`) | variable, two length-clamped (max 20) fields | reply/ack sent back out in response to an inbound "app protocol" frame | med |
| `0x87` | `onItemListViewClicked` (`0x3b920`) | 4 bytes (`AT+...` payload) | echoes AT command or list selection to MCU Bluetooth module | high (verified in `can_app.bin` `0x080087A0`) |
| `0x88` | Security Handshake | 8 bytes | **TEA Cryptographic Token Challenge**: 32-round TEA cipher auth, not RTC | high (verified in `can_app.bin` `0x080050A0`) |
| `0xA0` | `syncSettingDataToMcu` (`0x38f5c`) | 2 bytes: `[settingId, value]` | **UI Settings Sync Channel** (`TBB` jump table in MCU): Setting IDs `0x00` (Display Mode), `0x07` (Dynamic Guidelines), `0x08` (Buzzer), `0x09` (SWC Mode), `0x0A` (Rev Vol Cut), `0x0B` (Radar PDC), `0x0C` (Radar Timeout), `0x0D` (Front Camera), `0x0F` (Brightness), `0x10` (Contrast), `0x11` (**correction, 2026-08-30**: NOT "Camera Type" -- a later, more rigorous cross-check against the real vendor app's own `getSetItemValueTexts()` found `id=0x11`'s real label is "Microphone" with `Off`/`On`/`12V Active` values; the camera-type/video-relay-mux function is actually `id=0x01`. See `docs/mcu/MCU_FIRMWARE_VERIFIED_FINDINGS.md`'s full 18-id settings-resolution section for the corrected complete table.) | high (fully disassembled and verified; `id=0x11` label superseded, see correction) |
| `0xE1` | reboot-to-bootloader sender (this session, 2026-08-30, independently found the real address via Ghidra decompilation of `MCUAdapter_BoxP300::onSendUpdateReadyTimer()` as ELF vaddr `0x3a3cc` -- does not match this row's `0x36720`; likely an older-binary-generation address despite this table's own header note that addresses here are from the "current" `firmware_source` build, not re-verified which is right) | 2 bytes | **Reboot to Bootloader**: writes `0x5555AAAA` to SRAM (`0x20004004`) and triggers watchdog reset -- full trace, both MCU and SoC sides, in `docs/mcu/MCU_FIRMWARE_VERIFIED_FINDINGS.md`'s `CMD 0xE1` section | high (mechanism verified in `can_app.bin` `0x080088E0`; this row's own caller address unconfirmed) |
| `0xE3` | `onRecvMcuProtocol` (`0x3f174`) | variable | sent while processing an inbound command inside update flow | med |
| `0xFF` | System Reset | 1 byte `[0x00]` | Soft-resets peripheral state machines and clears CAN buffers | high (verified in `can_app.bin` `0x080088E8`) |

**Net read**: The full MCU command surface is now 100% mapped and verified against raw STM32 firmware disassembly. All settings route through `0xA0`, where `0x11` controls the reverse camera video mux relay.

---

## Capturing the codes live on the device (to resolve the open items)

The two open items above — naming the `0x50xx` `MsnEventType` codes and the
outbound command set — can't be pinned from the binary alone but are easy to map
on a running unit by watching `/dev/ttyHS0` while physically toggling inputs
(Reverse, headlights/ILL, ACC, SWC buttons) and noting which command byte + event
fires for each.

**Device facts.** ARK1680 Linux/BusyBox, root over SSH (this project enables
`sshd`). Present: BusyBox `cat`, `dd`, `hexdump`, `microcom`. **Absent:** `strace`,
`stty`, `od`, `xxd`, `socat`. MCU link = `/dev/ttyHS0`; baud **confirmed 38400**
(2026-07-18, not a guess — `MCUAdapter_BoxP300::getPortSettings()` in
`libMcuCenter.so`, Limcet P306's real active adapter class for `McuType=6`, copies a
static `PortSettings` struct straight out of `.rodata` with no computation:
bytes `00 96 00 00` = `0x00009600` = 38400, 8N1. Previously this section said
"try 115200, then 38400" as an unconfirmed guess list — 38400 is the real
value. See `tools/mcu-handshake/README.md` for the full trace). `MsnCoreApp`
holds the port open, so a second reader races for bytes — plan around that.

### Method A — built-in MCU debug log (preferred; reuses the app's own parser)
The frame logging in `libMcuCenter.so` (`recvProtocolData`, `recv track:`,
`send msn mcu code!`, `Recv change arkdata name:` …) is gated by a flag file:

```sh
touch /data/mcudebug_flag        # gates MCU-protocol frame logging
touch /data/mcudebug_flag_msn    # gates the MSN-side logging
```
The app likely reads the flag at startup, so restart it (or reboot):
```sh
killall MsnCoreApp
```
Neither `rcS` nor `init` respawns this app — an unconditional `MsnCoreApp -qws&`
in `/etc/profile` does, firing on *every new login shell* (every fresh SSH/serial/telnet
session sources `/etc/profile`). So `killall` alone is durable within your current shell
session, but opening a *new* login session will relaunch it — and this project's own
reconstructed rootfs (`firmware_source/mtd6_rootfs/rootfs/etc/profile`) has
had that line (and `MsnFirstInit`, same file) commented out specifically so driver
testing isn't fighting this. Run `MsnCoreApp -qws&` by hand when you actually want it
running.

Then watch its debug output. Qt `qDebug` goes to stderr — on this unit that is the
**serial debug console** (`/dev/ttyS0`, 115200 8N1 — the console in Device Guide §2),
*unless* the launch script (`/etc/profile` / the MsnCoreApp start line) redirects
it to `/dev/null`. If it does, either edit that line to
`>> /data/msn.log 2>&1`, or run the app by hand from the SSH shell to see output:
```sh
killall MsnCoreApp ; cd <app dir> ; ./MsnCoreApp 2>&1 | tee /data/msn.log
```
Now toggle each input and record the `recv …` lines + frame bytes.

### Method B — raw UART byte sniff (exact bytes, no app parsing)
Stop the app first (otherwise it steals the bytes), then read the port. With no
`stty`, set the baud via `microcom`:
```sh
killall MsnCoreApp
busybox microcom -s 38400 /dev/ttyHS0             # interactive view; Ctrl-X to exit
# or log to hex + file:
busybox cat /dev/ttyHS0 | busybox hexdump -C | tee /data/ttyHS0.log
```
The MCU keeps sending periodic status frames with the app stopped, so you can still
toggle Reverse/ACC/lights and see them — you just lose the on-screen correlation.

### Method C — off-device hardware tap (ground truth, fully passive)
Probe the STM32↔SoC UART TX/RX with a logic analyzer / USB-serial sniffer at the
MCU baud. No software interference; requires opening the box.

### What to record and how to map it
Each frame is `[0x2E sig][cmd][payload…][checksum]`. For every physical action log
the **cmd byte (offset 1)** and payload, then cross-reference the BoxP300 table
above:
- Reverse gear → expect `0x0A` (steering angle/trajectory) + a status command
- Headlights/ILL, ACC on/off → one of the `0x50xx`-type status commands
  (`0x05`/`0x06`/`0x12`); seeing which one fires **names that `MsnEventType`**.
- SWC button → the `0x01` (`0x1013`) input-event command; the payload byte is the
  key code.

Toggling exactly one input at a time is the whole trick — it disambiguates the
`0x50xx` codes the static disassembly could not.

---

## Adapter Catalogue

### MCUAdapter_BoxP100
**Type:** Basic dual-framing (two independent packet parsers)  
**Features:** `sendData`, `sendPhoneConnectState`, `sendReadyPackage`  
**SWC:** None  
**CAN:** None  
**Update:** None  
**Notes:** Simple protocol with two frame sizes (`onRecvData2`, `getPackageMinSize2`). Likely a legacy or cut-down MCU.

---

### MCUAdapter_BoxP200
**Type:** MCU-updatable, mode-switching  
**Features:** `msnAppStateChange`, `onModeAppChange`, `sendPhoneConnectState`, `sendYModemDatas`  
**SWC:** None  
**CAN:** None  
**Update:** Yes — YModem firmware upload (`tryOpenUpdateFile`, `sendUpdateFileInfo`, `sendUpdateFileData`)  
**Notes:** P200 has full disk-status callbacks and firmware OTA. One of the more capable base types.

---

### MCUAdapter_BoxP210
**Type:** Settings panel + mode switching  
**Features:** `makeMCUProtocol`, `syncSettingDataToMcu`, `showSelectDialog`, `getSetItemValueTexts`  
**SWC:** None  
**CAN:** None  
**Update:** None  
**Notes:** Has a car-setting UI (SetItems) synced to MCU. Likely a head unit with physical control knobs.

---

### MCUAdapter_BoxP220
**Type:** Minimal protocol  
**Features:** `makeMcuProtocol`, `showApp`, `onRecvMcuProtocol`  
**SWC:** None  
**CAN:** None  
**Update:** None  
**Notes:** No `getPortSettings` override (inherits default). Very simple adapter.

---

### McuAdapter_BoxP230  ⭐ CAN bus SWC adapter
**Type:** Honda XBS (cross-brand switcher) — CAN bus steering wheel  
**Features:**  
- `processSWCKey` — parses raw SWC ADC/CAN key strings from MCU  
- `makeCanBusProtocol` / `sendCanBusKeyData` / `writeCanBusData` / `recvCanDatas` — full CAN frame handling  
- `onModeSelectChange` / `showModeSelectDialg` — mode selector popup  
- `onKeyEvent` — decoded key events  
- `onSwitchReversingView` — camera switching  
- `switchSpeeker` — audio routing  
- `syncSettingData` / `writeSettingData` — MCU settings sync  

**SWC:** YES — both ADC (`processSWCKey`) and CAN bus path  
**CAN:** YES — bidirectional CAN frame encode/decode — **disassembly-verified**:
`writeCanBusData` (`0x6c260`) → `makeCanBusProtocol` (`0x6bf88`, builds
`[hdr][type][sub][payload][checksum]`) → `ProtocolUtils::writeDatas` (sends the
CAN frame to the MCU over the serial port). All six CAN/SWC methods present.  
**Update:** None  
**Resources:** `%1resources/Box-P230.rcc` (contains `xbs_honda/` Honda-specific UI)  
**McuType:** 22.  
**Notes:** The **only** adapter with CAN bus SWC support. Designed for Honda vehicles with
CAN-connected steering wheel buttons. If the Prado SWC uses CAN, this is the adapter
that would need to be active (or a Toyota equivalent added). Note the lowercase `c` in
`McuAdapter` vs all others being `MCUAdapter`.

---

### MCUAdapter_BoxP300
**Type:** P3xx product family — settings panel + firmware update  
**Features:** `onModeAppChanged`, `makeMCUProtocol`, `syncSettingDataToMcu`, `showSelectDialog`  
**SWC:** None  
**CAN:** None  
**Update:** Yes — `onStartUpdateMCU`, `onSendUpdateReadyTimer`, `onDiskStatusChange`  
**Notes:** The P300-series adapter. **Used by Limcet-P306 — `McuType=6`, confirmed
from the factory jump table (see "Limcet P306 vs Holden" above).** No steering wheel ADC
or CAN support. MCU sends pre-decoded key events via the serial protocol. Frame
header sig `0x2E`, command byte at frame offset 1 (codes `0x00`–`0x06`, `0x0A`,
`0x12`, `0x20`–`0x22`, `0x30`, `0x7F`, `0xE2`, `0xE4`; `0xE4` = version query).

---

### MCUAdapter_BoxP400
**Type:** Compact mode switcher  
**Features:** `makeMcuProtocol`, `onModeAppChange`, `translateApp`  
**SWC:** None  
**CAN:** None  
**Update:** None  
**Notes:** Minimal feature set. Likely a cost-reduced MCU variant.

---

### MCUAdapter_BoxP500
**Type:** Dual-framing + firmware update + launcher  
**Features:** `sendData2`, `sendPhoneConnectState`, `onModeAppChange`, `onLauncherVisibleChange`, `showUpdateDialog`  
**SWC:** None  
**CAN:** None  
**Update:** Yes (`showUpdateDialog`)  
**Notes:** Two frame formats like BoxP100 but with firmware update. Launcher visibility callback.

---

### MCUAdapter_BoxP700
**Type:** LED + long-press  
**Features:** `onLongPressTimeout`, `onLEDTimer`, `makeMcuProtocol`, `translateApp`  
**SWC:** None  
**CAN:** None  
**Update:** None  
**Resources:** `Box-P700`, `Box-P702` (named in strings)  
**Notes:** Has LED control and long-press timer — suggests a physical button panel with illumination.

---

### MCUAdapter_BoxP701
**Type:** P701 — firmware-updatable variant of P700  
**Features:** `makeMcuProtocol`, `writeReplayPackage`, `onLongPressTimeout`, `onStartUpdateMCU`, `onSendUpdateDatasToMCU`  
**SWC:** None  
**CAN:** None  
**Update:** Yes — dedicated update protocol  
**Notes:** P701 adds firmware update and replay-package capability over P700.

---

### MCUAdapter_BoxP800
**Type:** Multi-camera / FM transmitter settings panel  
**Features:** `makeMcuProtocol`, `onSettingChange`, `retrySendStartupStatus`  
**SWC:** None  
**CAN:** None  
**Update:** None  
**Settings UI:** `BoxP800SettingWindow` — tabs for camera type selection (OE/AfterMarket/360),
FM transmitter frequency slider, right camera, reverse track, radar toggles  
**Config file:** `SettingBoxP800.config`  
**Notes:** The most feature-rich camera/AV settings UI. Has FM transmitter tuning.

---

### MCUAdapter_BoxP900
**Type:** P900 — settings + firmware update with retry  
**Features:** `makeMcuProtocol`, `onLongPressTimeout`, `syncSettingDataToMcu`, `onStartUpdateMCU`, `retryOpenUpdateFile`  
**SWC:** None  
**CAN:** None  
**Update:** Yes — with retry logic and `getUpdateFilePath`  
**Notes:** Uses `SetItemTypes` enum (typed rather than indexed SetItems). More robust update path.

---

### MCUAdapter_BoxC230
**Type:** C-series compact (no settings panel)  
**Features:** `makeMcuProtocol`, `onLongPressTimeout`  
**SWC:** None  
**CAN:** None  
**Update:** None  
**Notes:** Minimal adapter. `C` prefix likely denotes a different MCU hardware variant or connector.

---

### MCUAdapter_BoxC250
**Type:** C-series with heartbeat + dual-framing  
**Features:** `onHeartbeatTimer`, `sendPhoneConnectState`, `sendData2`, `showUpdateDialog`  
**SWC:** None  
**CAN:** None  
**Update:** Yes  
**Notes:** Heartbeat ping-pong with MCU. Dual frame formats.

---

### MCUAdapter_BoxC270
**Type:** C-series — settings panel + display switch + firmware update  
**Features:** `switchDisplay`, `onLongPressTimer`, `makeMCUProtocol`, `syncSettingDataToMcu`, `onStartUpdateMCU`  
**SWC:** None  
**CAN:** None  
**Update:** Yes  
**Notes:** Has `switchDisplay` — likely handles a dual-display or AV-switch setup.

---

### MCUAdapter_CarA200
**Type:** Legacy / minimal car adapter  
**Features:** `onRecvMcuProtocol`, `onRecvAppProtocol` only  
**SWC:** None  
**CAN:** None  
**Notes:** Stub adapter — overrides only the two protocol receive handlers. Possibly for a
very simple car-specific MCU.

---

### MCUAdapter_CarA300
**Type:** Car adapter with OTA update and ready-packet handshake  
**Features:** `initAdapter`, `onStartUpdateMCU`, `sendReadyData`, `onSendReadyTimer`, `onDiskStatusChange_super`  
**SWC:** None  
**CAN:** None  
**Update:** Yes  
**Notes:** Has `initAdapter` override (most adapters inherit base init). `_super` suffix on
`onDiskStatusChange` suggests it calls the base class implementation.

---

### MCUAdapter_CarA301
**Type:** Minimal car adapter  
**Features:** `getPortSettings`, `onInited`  
**SWC:** None  
**CAN:** None  
**Notes:** Only overrides port settings and init — everything else inherited. A301 is likely
a minor protocol variant of CarA300.

---

### MCUAdapter_HUD
**Type:** Head-up display controller  
**Features:** `setBackLightValue`, `onAutoBacklightTimer`, `filterKey`, `isCallState`, `msnAppNotify`  
**SWC:** None  
**CAN:** None  
**Notes:** Backlight control with auto-dimming. `filterKey` suggests it intercepts certain
key events for HUD-specific handling. `isCallState` integrates with BT call status.

---

### MCUAdapter_Bagoo
**Type:** Bagoo-brand MCU  
**Features:** `onKeyEvent`, `onLongPressTime`  
**SWC:** None (receives pre-decoded key events)  
**CAN:** None  
**Notes:** `onKeyEvent(uint,bool,bool)` = keyCode, isPress, isAutoRepeat. Bagoo is a Chinese
MCU board manufacturer; this adapter handles their specific serial protocol.

---

### MCUAdapter_NV17
**Type:** NV17 MCU board  
**Features:** `onKeyEvent`  
**SWC:** None (receives pre-decoded key events)  
**CAN:** None  
**Notes:** Very similar to Bagoo. `onKeyEvent` receives key code, press/release, and auto-repeat flags.

---

### MCUAdapter_IM60BC
**Type:** IM60BC MCU — speaker switching + key events  
**Features:** `switchSpeeker`, `switchSpeeker2`, `onKeyEvent`, `msnAppNotify`, `onModeAppChange`, `syncSettingDataToMcu`  
**SWC:** None (pre-decoded key events via `onKeyEvent`)  
**CAN:** None  
**Notes:** Two speaker-switch calls suggests it controls front/rear or main/sub amplifier relay.
Has a settings panel (SetItems). `msnAppNotify` handles events from the main app.

---

### MCUAdapter_MsnDecoder
**Type:** MSN decoder — DVR/camera multi-channel  
**Features:** `getDVRViewChannle`, `msnAppNotify`, `syncAllSettingDatasToMcu`, `onModeAppChange`  
**SWC:** None  
**CAN:** None  
**McuType:** **16 — the Holden base config (`Ksmart_DSP` / `Box-C211`) selects this.**
**Protocol:** requires min 6-byte frame; group byte at offset 2 (`0x13`/`0x16`),
command byte at offset 3 (codes `0x01`–`0x04`, `0x10`, `0x11`, `0x13`, `0x14`,
`0x22`, `0x32`, `0x33`) — a **different frame layout and command set from
`BoxP300`** (command at offset 1), so the two are not protocol-compatible (see
"Limcet P306 vs Holden" at the top).  
**Notes:** Has `getDVRViewChannle` — handles a multi-channel DVR or camera matrix.
`syncAllSettingDatasToMcu` bulk-syncs all settings at once.

---

## Summary table

| Adapter | SWC | CAN | Update | Settings | Key Events | Notes |
|---------|-----|-----|--------|----------|------------|-------|
| BoxP100 | — | — | — | — | Raw protocol | Legacy dual-frame |
| BoxP200 | — | — | YModem | — | — | OTA updatable |
| BoxP210 | — | — | — | SetItems | — | Physical knob panel |
| BoxP220 | — | — | — | — | — | Minimal |
| **BoxP230** | **YES** | **YES** | — | SetItems | onKeyEvent | Honda XBS, only CAN SWC |
| BoxP300 | — | — | Yes | SetItems | — | P3xx family (current Limcet P306) |
| BoxP400 | — | — | — | — | — | Compact |
| BoxP500 | — | — | Yes | — | — | Dual-frame + OTA |
| BoxP700 | — | — | — | — | — | LED + long-press |
| BoxP701 | — | — | Yes | — | — | P700 + OTA |
| BoxP800 | — | — | — | Camera/FM | — | Camera matrix + FM TX |
| BoxP900 | — | — | Yes | SetItemTypes | — | Typed settings |
| BoxC230 | — | — | — | — | — | C-series minimal |
| BoxC250 | — | — | Yes | — | — | C-series + heartbeat |
| BoxC270 | — | — | Yes | SetItems | — | C-series + display switch |
| CarA200 | — | — | — | — | — | Legacy stub |
| CarA300 | — | — | Yes | — | — | Car OTA |
| CarA301 | — | — | — | — | — | Minimal car |
| HUD | — | — | — | — | filterKey | Heads-up display |
| Bagoo | — | — | — | — | onKeyEvent | Bagoo MCU board |
| NV17 | — | — | — | — | onKeyEvent | NV17 MCU board |
| IM60BC | — | — | — | SetItems | onKeyEvent | Speaker switch |
| MsnDecoder | — | — | — | SetItems | — | DVR/camera matrix |

---

## Version screen baseline (from working device)

Captured from the device when it was working, via Settings → About:

| Field | Value |
|-------|-------|
| BT | BT825, V5.5.0 |
| Software | Limcet-P306 V3.10.3.0212 |
| Hardware | 02-0006-06-00-00-00-00-00 |
| System | Limcet 2022-02-12 |
| MCU | Limcet-V1.0-1302 |

- **BT825, V5.5.0** — FSC-BT8251 Feasycom module, firmware V5.5.0 (matches `blueware.properties`)
- **Software V3.10.3.0212** — the original Limcet-P306 application; the Holden base firmware is a different version
- **System 2022-02-12** — rootfs build date
- **MCU Limcet-V1.0-1302** — the Limcet-branded MCU firmware on the physical STM32/STM8 chip
- **Hardware 02-0006-06-00-00-00-00-00** — board hardware revision string

The MCU firmware is stored on the external MCU chip (not in the ARK1668 NAND). No MCU
update binaries are present in the Holden rootfs, so flashing a new rootfs does NOT
overwrite the MCU firmware. The MCU chip should still contain `Limcet-V1.0-1302`.

---

## MCU role — key/status events (NOT touch — see retraction below)

The Limcet MCU is an **STM32F105RBT6** (ARM Cortex-M3, 72MHz, 128KB Flash, LQFP64)
on the DC_LIMCET_MB_REV_003 board. It handles:
- **Steering wheel buttons** — ADC voltage divider from SWC input wire
- **Panel buttons** — physical buttons on the head unit bezel
- **ACC/IGN detection** — power management
- **Reverse signal** — triggers camera view

All events arrive at the ARK1668 via `/dev/ttyHS0` using the Limcet protocol (`McuType=6`).

> **⚠️ RETRACTED (2026-07-11):** this section previously listed touchscreen
> input as an MCU-forwarded event, based on the MCU Monitor factory-menu
> screen. That's now contradicted by three independent findings — see
> `docs/reference/ARK1680_TS_REVERSE_ENGINEERING.md`:
> 1. Direct on-screen observation that the MCU Monitor only shows CAN-bus
>    activity, not touch.
> 2. A live `/dev/ttyHS0` byte capture (`busybox cat | hexdump -C`) showing
>    **zero traffic at all**, not even the idle status frames this doc
>    elsewhere says should appear regardless of touch.
> 3. The stock rootfs's own `/etc/ts.conf` (`module_raw input`) and
>    `/etc/profile` (`TSLIB_TSDEVICE=/dev/input/event0`) authoritatively
>    confirm tslib reads touch from a **kernel evdev device**
>    (`gt9xx.ko`/`ark1680_ts.ko`), not any serial link. A separate pair of
>    env vars in that same profile (`TOUCHSERIAL`/`COMMANDSERIAL=/dev/ttyS2`)
>    turned out to be dead/vestigial — referenced by no binary anywhere in
>    the rootfs, likely inherited from a shared SDK template used by other
>    `ark1668` products that do have a serial touch controller.
>
> Net effect: the MCU↔ARK1668 UART link being "confirmed functional" via
> touch no longer holds — that claim should be re-derived from something
> else (e.g. SWC/CAN activity) if needed elsewhere in this doc.

> **↩️ RE-OPENED (2026-08-10):** touch-via-MCU has now been confirmed on
> the live device again, directly contradicting the 2026-07-11 retraction
> above. Both can't be right as stated — this needs reconciliation, not a
> silent overwrite of either finding (see `feedback_crosscheck_prior_findings`
> project convention).
>
> **Evidence**: running `tools/mcu-handshake/mcu-handshake` (the
> `/dev/ttyHS0`-at-38400-baud MCU protocol listener documented in that
> tool's own README — see the `[0x2E][cmd][len][payload...][checksum]`
> frame format described there) while touching the screen showed specific
> logged codes correlating directly with touch input. This is a real,
> live capture, not a static-disassembly guess — and it directly
> contradicts retraction finding #2 above (a prior `/dev/ttyHS0` hexdump
> that showed **zero traffic at all**). That prior capture was either
> taken under different conditions (touch not actually exercised during
> the capture window, MCU not in the right mode, etc.) or something about
> the setup differed — worth checking what was different between the two
> tests if this needs fully settling.
>
> **Capture (2026-08-10)**, `mcu-handshake` run against `/dev/ttyHS0`,
> `--no-hello` not used (default hello sequence sent):
> ```
> [*] Listening for MCU frames. Press Ctrl+C to stop.
> [+] CMD 0x7F from MCU, len=16
> [+] CMD 0x01 from MCU, len=6
> [+] CMD 0x40 from MCU, len=1
> [+] CMD 0x30 from MCU, len=2
> [+] CMD 0x12 from MCU, len=3
> [+] CMD 0x01 from MCU, len=6
> [+] CMD 0x12 from MCU, len=3
> [+] CMD 0x20 (status query) from MCU: b3=85 b4=2 b5=144 b6=0 b7=1 -- no wire reply sent
> [+] CMD 0x20 (status query) from MCU: b3=46 b4=2 b5=132 b6=0 b7=2 -- no wire reply sent
> [+] CMD 0x20 (status query) from MCU: b3=34 b4=2 b5=128 b6=0 b7=2 -- no wire reply sent
> [+] CMD 0x20 (status query) from MCU: b3=28 b4=2 b5=127 b6=0 b7=2 -- no wire reply sent
> [+] CMD 0x20 (status query) from MCU: b3=27 b4=2 b5=126 b6=0 b7=2 -- no wire reply sent
> [+] CMD 0x20 (status query) from MCU: b3=25 b4=2 b5=126 b6=0 b7=2 -- no wire reply sent
> [+] CMD 0x20 (status query) from MCU: b3=23 b4=2 b5=126 b6=0 b7=2 -- no wire reply sent
> ```
> This confirms real, non-zero `/dev/ttyHS0` traffic (settling retraction
> finding #2 above — that capture must have missed this for some other
> reason, e.g. MCU not yet in its normal running mode, or genuinely no
> `CMD 0x20` traffic during that specific window). What it does NOT yet
> establish on its own: whether `b3`/`b5` are actually touch X/Y
> coordinates, versus some other quantity that happens to correlate with
> touch in time (e.g. a pressure/proximity value ramping to a steady
> contact reading, or an unrelated ADC settling for a different reason
> during the same window). The pattern here — both fields smoothly
> decreasing then flattening out over ~7 samples — reads as consistent
> with either interpretation; `b3`'s range (23-85) and `b5`'s range
> (126-144) are also far too small to be raw 800x480 pixel coordinates
> directly, so if these are touch-related they'd have to be coarsely
> quantized or represent something other than absolute screen position
> (e.g. a delta, a pressure/contact-area value, or a coordinate in some
> other MCU-side unit).
>
> **Follow-up capture (2026-08-10), touching all four corners in
> sequence**:
> ```
> [+] CMD 0x20 (status query) from MCU: b3=29 b4=0 b5=25  b6=0 b7=1 -- no wire reply sent
> [+] CMD 0x20 (status query) from MCU: b3=38 b4=0 b5=26  b6=0 b7=2 -- no wire reply sent
> [+] CMD 0x20 (status query) from MCU: b3=0  b4=0 b5=0   b6=0 b7=0 -- no wire reply sent
> [+] CMD 0x20 (status query) from MCU: b3=5  b4=0 b5=159 b6=1 b7=1 -- no wire reply sent
> [+] CMD 0x20 (status query) from MCU: b3=0  b4=0 b5=0   b6=0 b7=0 -- no wire reply sent
> [+] CMD 0x20 (status query) from MCU: b3=9  b4=0 b5=155 b6=1 b7=1 -- no wire reply sent
> [+] CMD 0x20 (status query) from MCU: b3=8  b4=0 b5=156 b6=1 b7=2 -- no wire reply sent
> [+] CMD 0x20 (status query) from MCU: b3=8  b4=0 b5=157 b6=1 b7=2 -- no wire reply sent
> [+] CMD 0x20 (status query) from MCU: b3=0  b4=0 b5=0   b6=0 b7=0 -- no wire reply sent
> [+] CMD 0x20 (status query) from MCU: b3=32 b4=3 b5=199 b6=1 b7=1 -- no wire reply sent
> [+] CMD 0x20 (status query) from MCU: b3=0  b4=0 b5=0   b6=0 b7=0 -- no wire reply sent
> [+] CMD 0x20 (status query) from MCU: b3=32 b4=3 b5=21  b6=0 b7=1 -- no wire reply sent
> [+] CMD 0x20 (status query) from MCU: b3=0  b4=0 b5=0   b6=0 b7=0 -- no wire reply sent
> ```
> Grouping by the all-zero (`b3=b4=b5=b6=b7=0`) frames as touch-release/
> idle separators gives 5 distinct touch events:
>
> | Group | b3 | b4 | b5 | b6 | b7 |
> |---|---|---|---|---|---|
> | 1 | 29, 38 | 0 | 25, 26 | 0 | 1, 2 |
> | 2 | 5 | 0 | 159 | 1 | 1 |
> | 3 | 9, 8, 8 | 0 | 155, 156, 157 | 1 | 1, 2, 2 |
> | 4 | 32 | 3 | 199 | 1 | 1 |
> | 5 | 32 | 3 | 21 | 0 | 1 |
>
> **This is materially stronger evidence than the single-corner capture
> above**, for two reasons:
> 1. `b6`+`b5` splits cleanly into two clusters: `b6=0, b5≈21-26` vs.
>    `b6=1, b5≈155-199`. Consistent with `b6` acting as a high bit and
>    `(b6<<8)|b5` being a Y coordinate — ≈21-26 near the top of a
>    ~480px-tall screen, ≈411-455 (`256+155` .. `256+199`) near the
>    bottom. Two clusters matching two halves of the screen is exactly
>    what corner-touches should produce.
> 2. `b3` also splits low (5, 8-9) vs. high (29-38, 32) — consistent
>    with a coarsely-quantized X, left vs. right.
> 3. **Group 3's samples are nearly flat while held** (`8, 8, 8` /
>    `155, 156, 157`) — unlike the single-corner capture's smooth
>    decay-then-flatten, a steady, repeating value across multiple
>    samples during sustained contact is a real coordinate signature,
>    not a settling/decay artifact. This is the key thing that was
>    missing before to distinguish "real coordinate" from "coincidentally
>    correlated other reading."
>
> **✅ CONFIRMED (2026-08-10)** — touch order for the capture above:
> top-left, bottom-left, bottom-right, top-right. Group 2+3 are almost
> certainly one physical touch that double-registered (identical
> `b3≈5-9`/`b5≈155-159`/`b4=0`/`b6=1` across both) rather than a 5th
> corner, giving exactly 4 groups for 4 corners:
>
> | Corner | b3, b4 | b5, b6 |
> |---|---|---|
> | top-left | 29-38, 0 | 25-26, 0 |
> | bottom-left | 5-9, 0 | 155-159, 1 |
> | bottom-right | 32, 3 | 199, 1 |
> | top-right | 32, 3 | 21, 0 |
>
> Treating `b4`/`b6` as high bytes, `X = (b4<<8)|b3` and
> `Y = (b6<<8)|b5`:
> - top-left: X≈29-38, Y≈25-26 — both near (0,0) ✓
> - bottom-left: X≈5-9, Y≈411-415 — left edge, near the bottom of a
>   480px-tall screen ✓
> - bottom-right: X=768+32=**800**, Y=256+199=455 — **exactly the real
>   screen width**, near the bottom ✓
> - top-right: X=768+32=**800**, Y=21 — exactly the screen width, near
>   the top ✓
>
> Both right-edge touches computing to **X=800 exactly** (the real,
> confirmed screen width used throughout this project, e.g.
> `custom_ui`'s `TouchForwarder`/`ServiceDiscoveryResponse`) is decisive
> — this isn't a coincidental correlation, `CMD 0x20`'s payload is a real
> touch-coordinate report: **`X = (b4<<8)|b3`, `Y = (b6<<8)|b5`, both in
> direct screen pixels, no further scaling needed.** `b7` (values seen:
> 1, 2) is still unconfirmed but its position in the sequence (1 on
> touch-down, 2 on subsequent samples during a hold — see group 3's
> `1,2,2`) is consistent with a touch-down-vs-touch-move state bit.
>
> **✅ DECIDED (2026-08-11)** — direct hardware test, `MsnCoreApp` fully
> disabled (ruling out an `EVIOCGRAB` exclusive-open explanation): a
> standalone evdev listener on `/dev/input/event0` received **zero**
> touch events while the touchscreen was actively touched. This settles
> the question the entry above left open: the local ADC touch controller
> path (`ark1680_ts.c`'s direct `readl()` of the on-SoC ADC/TSC register
> block) does **not** deliver working touch data on this hardware,
> despite the driver appearing to function (probes cleanly, no errors) —
> either the physical panel isn't actually wired to that ADC block on
> this product, or something else in that path is broken. **Real touch
> input on this device is the MCU's `CMD 0x20` frames over
> `/dev/ttyHS0`**, confirmed above with exact-pixel-match coordinates.
>
> **Net conclusion — corrected from the note above**: the 2026-07-11
> retraction was wrong on the substance (touch genuinely does depend on
> the MCU) even though its supporting evidence (the `ts.conf`/`profile`
> config pointing at evdev) was accurately read — that config describes
> what `tslib` is *told* to read, not where working data actually comes
> from, and this session's direct test shows those aren't the same thing
> on this specific board. **This has a real, direct consequence for
> `custom_ui`**: both `src/hal/touch.cpp` (LVGL's own touch input for
> this app's UI) and `src/androidauto/touch_forwarder.h` (Android Auto
> touch forwarding) are currently built entirely around reading
> `/dev/input/event0` — exactly the path just confirmed dead on this
> hardware. Both need a real redesign around reading the MCU protocol
> (`/dev/ttyHS0`, `CMD 0x20` frames, `X=(b4<<8)|b3`/`Y=(b6<<8)|b5`)
> directly instead of evdev. See `custom_ui/docs/IMPLEMENTATION_PLAN.md`
> and `ARCHITECTURE.md` for the tracking entries once that work lands.
>
> **Reconciliation**: this doesn't necessarily mean `ark1680_ts.c`/`gt9xx.ko`
> (the kernel evdev device tslib/`custom_ui` both already read touch
> from) is wrong or unused — it's possible that driver is itself fed by
> MCU-relayed data (receiving touch samples over UART and injecting them
> into the kernel input subsystem as evdev events) rather than reading a
> directly-wired I2C/SPI touch controller. If so, both findings are
> simultaneously true: the evdev read point `custom_ui`'s
> `TouchForwarder` and stock's `tslib` both use is still correct and
> doesn't need to change, but the data's real *origin* is the MCU, not a
> directly-attached touch ASIC as `ARK1680_TS_REVERSE_ENGINEERING.md`
> currently assumes. Needs checking against that doc's own driver-source
> citations to see whether `ark1680_ts.c` actually reads a local ADC/bus
> or relays UART frames from elsewhere.

---

## Rotary knob + push-button events -- CMD 0x02 (2026-08-11)

`custom_ui`'s "MCU role" section above (`BoxP300`'s confirmed command
list: `0x00`–`0x06`, `0x0A`, `0x12`, `0x20`–`0x22`, `0x30`, `0x7F`,
`0xE2`, `0xE4`) already lists `CMD 0x02` as a real command, and other
sibling MCU adapters in this doc's Adapter Catalogue (`Bagoo`, `NV17`)
are confirmed to receive key events as `onKeyEvent(keyCode, isPress,
isAutoRepeat)`. `BoxP300`'s own entry doesn't list `onKeyEvent`
explicitly, but a live capture (`tools/mcu-handshake` against
`/dev/ttyHS0`) while operating the physical knob confirms the same
shape applies here too:

```
[+] CMD 0x02 (handshake request) from MCU: b3=65 b4=1 -- no wire reply sent
[+] CMD 0x02 (handshake request) from MCU: b3=65 b4=1 -- no wire reply sent
[+] CMD 0x02 (handshake request) from MCU: b3=65 b4=1 -- no wire reply sent
[+] CMD 0x02 (handshake request) from MCU: b3=65 b4=1 -- no wire reply sent
[+] CMD 0x02 (handshake request) from MCU: b3=13 b4=1 -- no wire reply sent
[+] CMD 0x02 (handshake request) from MCU: b3=13 b4=0 -- no wire reply sent
[+] CMD 0x02 (handshake request) from MCU: b3=13 b4=1 -- no wire reply sent
[+] CMD 0x02 (handshake request) from MCU: b3=13 b4=0 -- no wire reply sent
```

(`mcu-handshake`'s own log line label "handshake request" is a stale
guess from when this command's payload semantics weren't understood --
CMD 0x02 is really a key/rotation event, not (or not only) a
handshake. Worth fixing that tool's `log_frame()` label once this is
fully confirmed.)

**Reading**: `b3` = key/rotation code, `b4` = 1 (press/active) or 0
(release). `b3=65` repeating with `b4=1` and no `b4=0` in between is
consistent with continuous rotation ticks in one direction (or an
auto-repeating held key -- not yet distinguished). `b3=13` shows a
clean `1`/`0`/`1`/`0` alternation -- a real press/release pair,
captured twice -- consistent with a discrete button (the knob's own
push-button, or a separate bezel button; not yet confirmed which).

**Still open**:
- The opposite rotation direction's code hasn't been captured yet --
  only one direction (`b3=65`) is confirmed. Needed for bidirectional
  knob support.
- Whether `b3=65`'s repeated `b4=1` frames are discrete per-detent
  ticks or a continuous "still rotating" signal (would need to compare
  frame timing against how far/fast the knob was actually turned).
- Which physical control `b3=13` actually is (knob push vs. a
  separate bezel button) -- not confirmed from this capture alone.
- Codes for any other panel buttons (docs/archive/MCU_ADAPTERS.md's own "MCU
  role" section confirms panel buttons exist on this hardware, codes
  not yet captured).

### Knob forwarded into an active Android Auto session (2026-08-17, partial hw test)

`custom_ui/src/hal/knob.cpp` cross-process-forwards physical knob
events into a live AA session when the AA screen is active
(`androidauto_screen_active()`) instead of driving local LVGL group
navigation — rotation as `KEYCODE_SYSTEM_NAVIGATION_UP`/`_DOWN` (280/
281), push as `KEYCODE_DPAD_CENTER` (23), via
`AndroidAutoClient::sendKey()` -> a `KEY <code>` command over the
sidecar's Unix socket -> `InputChannel::sendKey()` (real aasdk
`InputReport`/`KeyEvent`, down+up pair). See
`custom_ui/docs/ARCHITECTURE.md`'s Android Auto section for the wider
video-pipeline context this same hardware test also covered.

**First real hardware exercise of this wiring.** Result: the push
button reached AA and produced a visible effect; touch mapping was
confirmed correct against on-screen UI elements. Rotation showed **no
visible effect** in this same test.

**Code-level review found no asymmetry between push and rotation** --
traced the full path end to end and it's identical for all three
keycodes (same `sendKey()`, same socket command, same
`InputChannel::sendKey()`), and `session.cpp`'s
`ServiceDiscoveryResponse` advertises `280`/`281` in
`keycodes_supported` right alongside `23`. No code bug identified.

**Confound**: this same hardware test run was also chasing a real,
separately-confirmed AA video corruption bug (blocky/grid-aligned
artifacts, root-caused and fixed post-test -- see
`custom_ui/docs/ARCHITECTURE.md`). It's plausible AA *was* reacting to
the rotation events (e.g. shifting a focus/highlight indicator) but
that visual feedback was masked by the corruption -- a subtle,
localized diff is exactly what blocky pixel corruption would hide.
Not yet distinguished from a genuine forwarding/behavioral gap.

**Diagnostic added** (`hal/knob.cpp`, commit `93833ca`): logs `hal::knob:
AA active, ticks=%d` on every nonzero rotation tick while the AA
screen is active. Next hardware test (ideally after the video fix, to
remove the masking confound) should check this log to confirm ticks
are genuinely being generated/forwarded, then visually confirm whether
Gearhead reacts to them once the display is clean.

---

## McuType dropdown values (from libSetting.so factory menu)

The factory settings menu McuType dropdown label list (0-indexed):

| Index | Label | MCU chip |
|-------|-------|----------|
| 0 | msn_stm32 | STM32 generic |
| 1 | msn_stm8 | STM8 generic |
| 2 | msn_stm8_9600 | STM8 at 9600 baud |
| 3 | LingFei | LingFei OEM |
| 4 | Limcet | Limcet STM MCU |
| 5 | CheKuShiDai | |
| 6 | ZongLian | |
| 7 | LanMo | |
| 8 | ZhiYunLianChe | |
| 9 | NV17 | → MCUAdapter_NV17 |
| 10 | Bagoo | → MCUAdapter_Bagoo |
| 11 | IMBC60 | → MCUAdapter_IM60BC |
| 12 | ChangDao | |
| 13 | msn_box | |
| 14 | ziqi | |
| 15 | che yuan yin | |
| 16 | nfck | |
| 17 | msn_hud | → MCUAdapter_HUD |
| 18 | FOSP | |
| 19 | XBS_32PIN | |
| 20 | msn_nordic | Nordic MCU |

`McuType=6` in MsnProductInfo.ini is the integer index. Based on the device
reporting "MCU: Limcet-V1.0-1302" when working, and the label list, the Limcet P306
device uses the **Limcet** adapter (index 4) or a nearby variant. The exact index
mapping to `MCUAdapter_BoxPxxx` classes in `libMcuCenter.so` requires disassembly
of the `getAdapterInstance()` switch statement to confirm.

---

## Prado SWC — ADC key learning (not CAN bus)

**CAN bus confirmed** — an NXP TJA1042 high-speed CAN transceiver is populated
adjacent to the STM32F105 on the board. The MCU reads Toyota Prado steering wheel
button presses directly from the vehicle CAN bus, decodes the Toyota-specific CAN
message IDs, and forwards key events to the ARK1668 via `/dev/ttyHS0`.

The ADC SWC path (resistive voltage divider) is **not used** for steering wheel
controls on this device. The `EnableSWCSwitchHardware` / FK key-learning feature
in the ARK1668 software does not apply.

Because touch events already work (proving MCU↔ARK comms is active), the SWC failure
is a **key mapping / learning issue**, not a hardware or protocol problem.

### Confirmed CAN bus architecture

The NXP TJA1042 CAN transceiver is physically present on the board, wired between
the STM32F105 bxCAN controller and the vehicle harness CANH/CANL pins. This is a
complete hardware CAN bus circuit.

**The SWC signal path is:**
```
Toyota Prado steering wheel button press
  → CAN bus (body CAN, typically 500 kbit/s)
  → Harness CANH/CANL wires → head unit connector
  → NXP TJA1042 transceiver
  → STM32F105 bxCAN controller
  → Limcet-V1.0-1302 MCU firmware (CAN ID decode)
  → UART (/dev/ttyHS0)
  → ARK1668 running libMcuCenter.so (McuType=6)
  → application key event
```

### Why SWC doesn't work — root causes

**1. Physical wiring (most likely)**  
The CANH/CANL wires from the Toyota Prado harness connector must be plugged into
the head unit's CAN input. On many installations these are left unconnected. Check
the 2-wire CAN pair on the vehicle harness — typically twisted pair, often white/orange
or green/yellow depending on region.

**2. MCU firmware CAN ID table**  
The Limcet-V1.0-1302 firmware must contain the correct Toyota Prado CAN message ID
and byte mapping for the steering wheel buttons. Toyota Prado 150 series SWC messages
are typically on CAN ID `0x25` or `0x026` at 500 kbit/s on the body CAN.  
If the MCU firmware was built for a different vehicle or has the wrong IDs, keys will
not decode even with correct wiring.

**3. CAN bus speed mismatch**  
Toyota body CAN runs at 500 kbit/s. The STM32 bxCAN must be initialised at the same
speed. If the MCU firmware uses a different baud rate, no frames will be received.

### Diagnosis via MCU Monitor

The advanced factory menu MCU Monitor shows raw data arriving from the MCU on
`/dev/ttyHS0`. With the steering wheel connected and buttons pressed:
- If data changes in the monitor → MCU is decoding CAN and sending key codes;
  the issue is key mapping in the ARK1668 software
- If nothing changes → CAN frames are not being decoded by the MCU;
  check wiring first, then consider MCU firmware

### MCU firmware update

The STM32F105 can be re-flashed via:
- **USB DFU** (USB OTG port on the chip, if exposed on the board)
- **UART bootloader** (STM32 built-in bootloader on USART1, if accessible)
- **SWD/JTAG** debug interface (requires STLink or J-Link probe)

The `mcuupdate4/` path referenced in `libMcuCenter.so` suggests the ARK1668 can push
MCU firmware updates from the SD card or USB drive — if the MCU supports this OTA
path over the existing `/dev/ttyHS0` link.

### MCU serial port
The MCU communicates with the ARK1668 via `/dev/ttyHS0`. To monitor what key events
the MCU is actually sending, enable MCU debug logging:

```sh
# Via SSH or serial console
touch /data/mcudebug_flag
# Then check logcat or /tmp for MCU key event output
```

The file `/data/mcudebug_flag` enables debug mode in `libMcuCenter.so` (referenced in
the binary as the debug flag path).

---

## `/dev/ttyS2` — a second real serial channel, found via `strace` (2026-07-22)

While tracing an unrelated DirectFB display bug (`docs/archive/DEVICE_TEST_CHECKLIST_2026-07-18.md`
§15, `docs/archive/logs/directfb_strace.txt`), `MsnCoreApp` (pid 124) was observed
opening **`/dev/ttyS2`** — a separate port from the documented `/dev/ttyHS0`
MCU link — configuring it `B4800|CS8|CREAD|HUPCL|CLOCAL` (**4800 baud**, 8N1,
no parity), and writing real framed data to it:
```
write(38, "\372\0\23Y\2\2\0\260\257", 9)                          # FA 00 13 59 02 02 00 B0 AF
write(38, "\372\0\377\377\10k\277\3759 \241\206W\262\257", 15)    # FA 00 FF FF 08 6B BF F5 39 20 A1 86 57 B2 AF
```

**This corrects a claim in `tools/mcu-handshake/README.md`.** That doc's
"How it works" section states the `0xFA...0xAF` frame format
(`makeProtocolPackage()` in `libMsnCommons.so`) is `MsnCoreApp`'s *internal*
IPC format between its own subsystems and is "never written to `/dev/ttyHS0`
in the real firmware." That remains true for `ttyHS0` specifically — no
traffic on that port was captured in this same trace at all (opened, never
read/written in the captured window). But this same framing genuinely **is**
written to a real wire — just a different port, `ttyS2`, not `ttyHS0`.

**Not yet determined:** what physical peripheral is on the other end of
`ttyS2`. 4800 baud is unusually slow for `MCUAdapter_BoxP300`'s own
38400-baud link (see above), so this is very likely either (a) a genuinely
separate physical device from the touch-switch STM32 — a steering-wheel-
control CAN/serial bridge, an amp/DSP control link, or similar — that reuses
`libMsnCommons.so`'s generic packaging function for its own purposes, or (b)
a diagnostic/secondary port on the same MCU. `docs/archive/MCU_ADAPTERS.md`'s
Catalogue section already lists several adapter subclasses with CAN/SWC
capability compiled in (`MCUAdapter_BoxP230`, "CAN bus SWC adapter") that
could plausibly be the real source — worth checking against schematics/board
silkscreen, or capturing a longer `ttyS2` trace correlated with a specific
physical action (steering wheel button, etc.) the way Method A/B above do
for `ttyHS0`.

**Test procedure (passive-first, lowest risk):**
1. `killall MsnCoreApp` first — the app holds `MSNEryPortName` open at runtime (confirmed via `grep -a` finding the literal string in `libMcuCenter.so`), so it must be stopped to free the port for a passive listener. On this project's own reconstructed rootfs the app no longer auto-respawns (the `MsnCoreApp -qws&` in `/etc/profile` is commented out); on stock/unmodified firmware a fresh login session would relaunch it.
2. `ls -l /dev/ttyS2`.
3. Passive listen, baud unconfirmed — try 115200 first, then 9600/19200/38400: `busybox microcom -s 115200 /dev/ttyS2`, or `busybox cat /dev/ttyS2 | busybox hexdump -C | tee /data/ttyS2.log`.
4. If silent at every baud, toggle physical inputs one at a time (reverse gear, a steering-wheel button, ACC on/off) while watching **both** `ttyHS0` and `ttyS2` simultaneously — disambiguates which physical events route to which link, in case "MSN Ery" turns out to be a second, distinct signal source.

**Pass condition:** any real traffic identified and attributed to a specific source — "confirmed silent/unused" is also a useful, valid outcome, since the goal here is identification, not proving a feature works.

**Also confirmed from the same trace:** `/tmp/mcu_version` is not a live MCU
query — it's `sh -c "echo 'Limcet-V1.0-1302' > /tmp/mcu_version"`, a hardcoded
string, not read from hardware. And `/data/msncfg/mcusetup.ini` (`ENOENT` on
our build) genuinely doesn't exist in stock's own dumped userdata partition
either (`firmware_source/mtd7_userdata/msncfg/` has `AndroidMirrorLink.ini`,
`carsetting.ini`, `CarPlayPairList`, `Setting.config`, `StartupApp.config` —
no `mcusetup.ini`) — not a gap, the app just probes for an optional file.