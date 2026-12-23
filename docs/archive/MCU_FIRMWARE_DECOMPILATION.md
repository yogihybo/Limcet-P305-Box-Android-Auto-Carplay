# 1.3.1 MCU Firmware Decompilation & CAN Architecture Reference

Technical reference and decompilation documentation for the STM32F105 companion MCU firmware (`can_app.bin`) used on the Limcet Box P305/P306 CarPlay / Android Auto head unit platform.

> **This is a secondary quick-reference doc.** `docs/mcu/MCU_FIRMWARE_VERIFIED_FINDINGS.md`
> is this project's authoritative, continuously-updated record of every
> MCU firmware finding -- read it first for anything security-relevant
> or for the latest correction on a specific address/command. This
> doc's own dispatch-table addresses (§5, §4) were independently
> re-derived and confirmed accurate as of 2026-08-30; §9 and §10 below
> contained real, now-corrected errors -- see their inline correction
> notices. `hardware/MCU/MCU_FIRMWARE_REVIEW.md` is a second,
> independently-produced review covering much of the same ground with
> real additional detail (dump strategies, the `CanType`/`CanBus_*`
> adapter table, update-file provenance) -- also still accurate as of
> the same cross-check.

> **⚠️ Before flashing anything built with `tools/mcu_builder/` to a real vehicle:**
> - The `toyota_prado_150` preset (§6) patches **two** CAN IDs. Only the SWC one
>   (Mode 1 Entry 7, `0x105 -> 0x3C4`) has any real basis in this project's own
>   research. The second (Mode 1 Entry 4, the reverse/parking-sensor handler,
>   `0x185 -> 0x025`) is **unverified** — `docs/reference/CANBUS.md` lists `0x025`/`0x026`
>   as *typical Prado SWC* candidate IDs, not reverse-gear/parking-sensor IDs, and
>   explicitly warns to confirm CAN IDs via a live capture on your specific vehicle
>   before programming any MCU firmware. If `0x025` is actually SWC traffic on this
>   vehicle, steering-wheel button presses could spuriously trigger the
>   reverse-camera/parking-sensor handler while driving.
> - No checksum/CRC covering the whole flash image has been found — only the
>   runtime UART wire-protocol has one (§5). Whether the resident bootloader
>   validates a flashed image beyond YMODEM's own per-block transport CRC is
>   **not confirmed**.
> - Keep a known-good copy of the stock `can_app.bin` before flashing a patched
>   image to real hardware.

---

## 1. Firmware Overview & Memory Architecture

- **Target MCU**: STMicroelectronics STM32F105RBT6 (ARM Cortex-M3, Connectivity Line).
- **Core Parameters**: 128 KB Flash memory (`0x08000000 - 0x08020000`), 64 KB SRAM (`0x20000000 - 0x20010000`).
- **Binary Image**: `hardware/MCU/can_app.bin` (31,996 bytes).
- **Base / Link Address**: `0x08004000`.
- **Initial Stack Pointer (SP)**: `0x20002DC0`.
- **Reset Vector**: `0x08004239` (Thumb execution starts at `0x08004238`).

### 1.1 Memory Partitioning

The `0x08004000`+ region below is directly disassembly-confirmed. The
`0x08000000`-`0x08003FFF` resident-bootloader region's *behavior* is
**inferred, not dumped or disassembled** -- its real content has never
been captured (the one file that claimed to be it was fabricated and
retracted, see §10) -- inferred from the real, confirmed one-way YMODEM
push behavior on the SoC side (`libMcuCenter.so`) and this project's own
clean-room reimplementation (`hardware/MCU/bootloader/`), which is a
plausible, protocol-consistent stand-in, not a verified match for the
real vendor code. See `docs/mcu/MCU_FIRMWARE_VERIFIED_FINDINGS.md`'s
`CMD 0xE1` section for the full real/inferred split.

```
0x08000000  +---------------------------------------+
            |  Resident Bootloader (16 KB, inferred) |
            |  - YMODEM receiver over USART2/ttyHS0 |
            |  - Flash erase & program routines     |
0x08004000  +---------------------------------------+
            |  Application Binary (can_app.bin)     |
            |  - Vector Table (0x08004000)          |
            |  - Startup & SystemInit               |
            |  - bxCAN Driver & Filter Engines      |
            |  - CAN Mode Dispatch Tables           |
            |  - UART Protocol Parser & Dispatcher  |
0x0800BD00  +---------------------------------------+
            |  Unallocated Flash (to 0x08020000)    |
0x08020000  +---------------------------------------+
```

---

## 2. Active Interrupt Vectors

Parsed from the Cortex-M3 vector table at `0x08004000`:

| Vector Offset | IRQ / Exception | Handler Address | Subsystem Role |
|:---:|:---:|:---:|---|
| `0x00` | SP Initial | `0x20002DC0` | Initial Main Stack Pointer |
| `0x04` | Reset | `0x08004239` | `SystemInit()` -> `main()` entry |
| `0x08` | NMI | `0x08005F59` | Non-Maskable Interrupt trap |
| `0x0C` | HardFault | `0x08005AC3` | Fault Handler / Exception trap |
| `0x2C` | SVCall | `0x08006A35` | Supervisor Call |
| `0x3C` | SysTick | `0x08006DE5` | System tick timer |
| `0x90` | **CAN1_RX0** (IRQ 20) | `0x08007065` | **CAN Receive FIFO0 ISR** (circular ring write) |
| `0xD4` | USART1 (IRQ 37) | `0x08006EC9` | Serial I/O |
| `0xD8` | **USART2** (IRQ 38) | `0x08006ECB` | **SoC Communication Link** (`/dev/ttyHS0` at 38400 baud) |
| `0xDC` | USART3 (IRQ 39) | `0x08006ED3` | Auxiliary UART |
| `0x110`| UART4 (IRQ 52) | `0x08006EB9` | Bluetooth module control (Feasycom AT commands) |
| `0x114`| UART5 (IRQ 53) | `0x08006EC1` | Auxiliary UART |
| `0x140`| CAN2_RX0 (IRQ 64) | `0x08004A21` | Secondary CAN receive |

---

## 3. CAN Bus Subsystem & Frame Processing

### 3.1 Reception & Ring Buffer Flow
1. **CAN1_RX0 ISR (`0x08007064`)**:
   - Reads hardware FIFO0 via `CAN_Receive()` into a 15-slot circular software ring buffer located in SRAM at `0x200002BC`.
   - Each slot is 20 bytes (`CanRxMsg` structure):
     - `+0x00`: `StdId` (uint32_t)
     - `+0x04`: `ExtId` (uint32_t)
     - `+0x08`: `IDE` (uint8_t: 0 = Standard 11-bit, 4 = Extended 29-bit)
     - `+0x09`: `RTR` (uint8_t)
     - `+0x0A`: `DLC` (uint8_t: Data Length Code)
     - `+0x0B..0x12`: `Data[0..7]` (uint8_t array)
     - `+0x13`: `FMI` (uint8_t)
   - Ring write index (`head`) is maintained at SRAM offset `0x200002BC + 0x12C`.
   - Ring read index (`tail`) is maintained at SRAM offset `0x200002BC + 0x12D`.

2. **CAN Message Dispatcher (`0x08007F04`)**:
   - Drains the circular buffer: pops the next frame when `head != tail`.
   - Determines ID (`StdId` or `ExtId` based on `IDE`).
   - Reads `mode` byte from SRAM `0x200002BC + 0x36`.
   - Iterates through the corresponding Mode Table and calls the matching handler function.
   - Forwards/relays the frame through `CAN_Transmit()` (`0x08004CD2`) onto CAN1.

---

## 4. CAN Mode Dispatch Tables

The firmware contains three distinct 8-byte stride lookup tables (`{uint32_t can_id; uint32_t handler_fn;}`):

### Mode 1 Table (`0x0800BB80`, 9 Entries) — Default / Primary Profile
| Entry | CAN ID (Hex) | CAN ID (Dec) | Handler Address | Decoded Function & Data Offsets |
|:---:|:---:|:---:|:---:|---|
| `[0]` | `0x0F5` | 245 | `0x0800A7BD` | Vehicle Speed & Engine RPM |
| `[1]` | `0x2D5` | 725 | `0x0800A5A9` | Vehicle Status / Power State |
| `[2]` | `0x28A` | 650 | `0x0800A681` | Steering Angle / Dynamic Trajectory guidelines |
| `[3]` | `0x215` | 533 | `0x0800AA4D` | Door Status / ACC Ignition |
| `[4]` | `0x185` | 389 | `0x0800A8E5` | Reverse Gear signal & Parking Sensors |
| `[5]` | `0x245` | 581 | `0x08009FC5` | Climate Control / HVAC status |
| `[6]` | `0x195` | 405 | `0x0800A2F1` | Multi-function Control Panel buttons |
| `[7]` | `0x105` | 261 | `0x0800A939` | **Steering Wheel Controls (SWC)**: Reads `Data[1]` bit `0x80`/`0x04` |
| `[8]` | `0x035` | 53 | `0x0800ABC9` | Illumination / Headlight state |

### Mode 2 Table (`0x0800BB30`, 10 Entries)
| Entry | CAN ID (Hex) | CAN ID (Dec) | Handler Address | Role |
|:---:|:---:|:---:|:---:|---|
| `[0]` | `0x020` | 32 | `0x0800AD81` | Status / Heartbeat |
| `[1]` | `0x060` | 96 | `0x0800B7D9` | Vehicle Speed |
| `[2]` | `0x110` | 272 | `0x0800B549` | Steering Wheel Keys |
| `[3]` | `0x220` | 544 | `0x0800AF61` | Steering Trajectory |
| `[4]` | `0x170` | 368 | `0x0800ADF1` | Reverse Gear |
| `[5]` | `0x240` | 576 | `0x0800ACA9` | HVAC Status |
| `[6]` | `0x1A0` | 416 | `0x0800B0C5` | Panel Buttons |
| `[7]` | `0x080` | 128 | `0x0800B4F1` | Doors |
| `[8]` | `0x090` | 144 | `0x0800AE45` | Parking Radar |
| `[9]` | `0x3A0` | 928 | `0x0800ACA5` | Auxiliary |

### Mode 3 Table (`0x0800BAE8`, 9 Entries)
| Entry | CAN ID (Hex) | CAN ID (Dec) | Handler Address | Role |
|:---:|:---:|:---:|:---:|---|
| `[0]` | `0x03A` | 58 | `0x08009899` | Speed |
| `[1]` | `0x04D` | 77 | `0x08009EFD` | Status |
| `[2]` | `0x135` | 309 | `0x0800975D` | Trajectory Angle |
| `[3]` | `0x168` | 360 | `0x08009DD1` | SWC Keys |
| `[4]` | `0x214` | 532 | `0x08009961` | Reverse Signal |
| `[5]` | `0x110` | 272 | `0x0800990D` | Radar |
| `[6]` | `0x2C3` | 707 | `0x08009691` | HVAC |
| `[7]` | `0x160` | 352 | `0x080094A9` | Door |
| `[8]` | `0x000` | 0 | `0x00000000` | Unused |

---

## 5. UART Protocol to ARK1680 SoC (`/dev/ttyHS0`)

The MCU communicates bidirectionally with the ARK1680 SoC over USART2 configured at **38400 baud, 8N1**.

### Wire Framing Format
```
[0x2E] [CMD] [LEN] [PAYLOAD (LEN bytes)...] [CHECKSUM]
```
- Header: `0x2E`
- Command byte: Protocol command ID
- Length: Number of payload bytes
- Checksum: One's complement of byte sum (`~sum(CMD + LEN + PAYLOAD) & 0xFF`)

> **NOTE (2026-08-30):** this outer command table's real addresses were
> independently re-derived and confirmed this session, directly from
> `hardware/MCU/can_app.bin`'s own dispatch loop and table (and cross-
> checked against 4 other real firmware variants) -- it's genuinely
> accurate, including correctly having no `0x90` entry (a later, separate
> session briefly carried a fabricated `SOC_CMD_DIAG_READ_MEM = 0x90` in
> the clean-room source that was never real in any firmware; removed).
>
> The `CMD 0xA0` sub-table below is a different matter: its real
> addresses/GPIO effects are still accurate, but several of its semantic
> labels (what each setting *means*) were not cross-checked against the
> real vendor app's own UI strings when this table was written, and a
> later, more rigorous pass found some are wrong -- most notably, this
> table's `id=0x11` = "Camera Type/Video Relay Multiplexer" is actually
> `id=0x01` (confirmed via the real vendor app's own
> `getSetItemValueTexts()`/`syncSettingDataToMcu()`, cross-checked with
> Ghidra decompilation); `id=0x11`'s real vendor label is "Microphone",
> with unrelated `Off`/`On`/`12V Active` values. See
> `docs/mcu/MCU_FIRMWARE_VERIFIED_FINDINGS.md` for the authoritative,
> disassembly-and-vendor-string-cross-checked record of every id --
> treat this table's own semantic labels as historical/unverified until
> checked against that doc.

### Inbound UART Command Dispatch Table (`0x0800B9E4`)

The MCU receives commands from the Linux SoC over UART2 (`/dev/ttyHS0` at 38,400 baud, 8N1).

| Cmd | Handler Address | Payload | Role / Behavior |
|:---:|:---:|:---:|---|
| **`0x81`** | `0x080088B5` | `[0x01]` | **Initialization Handshake / Keepalive**: Resets internal watchdog/state slots (12, 1, 8, 10). |
| **`0x82`** | `0x08008BD5` | `[appMode]` | **Application Mode Notification**: `1` = Media/Radio, `2` = Navigation/CarPlay/Android Auto. Adjusts front-panel knob focus. |
| **`0x84`** | `0x08008809` | `[routeId]` | **Audio Multiplexer Route**: Controls hardware audio switch (`AT+AUDROUTE`): `0` = SoC DAC direct, `3` = Factory AUX / MCU passthrough. |
| **`0x85`** | `0x08008BA9` | `[data...]` | **App Protocol Response**: Acknowledges inbound telemetry frames. |
| **`0x87`** | `0x080087A1` | `[4 bytes]` | **Bluetooth AT / Menu Command Relay**: Relays AT commands (`AT+...`) to the onboard Bluetooth module. |
| **`0x88`** | `0x0800893D` | `[8 bytes]` | **TEA Cryptographic Handshake**: Deciphers an 8-byte token using 32 rounds of TEA block cipher (`0x080050A0`) against a fixed 128-bit key for vendor authentication. *(Note: Not a real-time clock setter).* |
| **`0xA0`** | `0x080089D9` | `[settingId, value]` | **UI Settings Sync Channel**: Jump table dispatched via `TBB [PC, R0]` at `0x080089E2`. See detailed table below. |
| **`0xE1`** | `0x080088E1` | `[0x00, 0x00]` | **Reboot to Bootloader**: Writes magic `0x5555AAAA` to SRAM `0x20004004` and spins for watchdog reset to enter firmware update mode. |
| **`0xFF`** | `0x080088E9` | `[0x00]` | **System State Reset**: Soft-resets peripheral state machines and clears CAN buffers. |

---

### `CMD 0xA0` — UI Settings Jump Table (Disassembled from `0x080089D8`)

When `CMD 0xA0` is received, the MCU reads `settingId` (`payload[0]`) and indexes a `TBB` jump table to update the global configuration struct at SRAM `0x200001D8`.

| Setting ID (Hex) | Setting ID (Dec) | Handler Address | Config Struct Offset | Permitted Values | Function & Hardware Impact |
|:---:|:---:|:---:|:---:|:---:|---|
| **`0x00`** | `0` | `0x080089F8` | `[config + 0x3B]` | `0`=Normal, `1`=Day, `2`=Night/Dim, `3`=Custom | Sets display mode profile and calls `0x08007600(0x0C)` for screen brightness curve. |
| **`0x01`..`0x06`** | `1`..`6` | `0x08008B88` | — | — | **No-op**: Bypasses processing, returns immediately. |
| **`0x07`** | `7` | `0x08008A40` | `[config + 0x3A]` | `0` = Off, `1` = On | **Dynamic Parking Guidelines**: Enables/disables steering-angle trajectory calculation from CAN (`0x3C4`). |
| **`0x08`** | `8` | `0x08008A5A` | `[config + 0x39]` | `0` = Off, `1` = On | **Reverse Warning Buzzer**: Toggles internal MCU piezo buzzer during parking sensor alerts. |
| **`0x09`** | `9` | `0x08008A74` | `[config + 0x38]` | `0` = Aftermarket 3.5mm, `1` = Factory OEM Roof Mic | **Microphone Input Source / Audio Mux Switch**: Flips `GPIOB Pin 6` (`0x08005AA0`) between the external 3.5mm jack (`0`) and the 28-pin Toyota factory harness roof mic (`1`). |
| **`0x0A`** | `10` | `0x08008A9E` | `[config + 0x3C]` | `0` to `9` (0% to 90%) | **Reversing Volume Ducking**: Attenuates audio volume level when reverse gear is engaged. |
| **`0x0B`** | `11` | `0x08008AB2` | `[config + 0x3D/3E]` | `0` = Off, `1` = On | **PDC Radar Overlay**: Enables/disables parking distance sensor graphics. |
| **`0x0C`** | `12` | `0x08008B02` | `[config + 0x40]` | `0` to `60` | **PDC Radar Timeout / Range**: Configures radar display distance threshold. |
| **`0x0D`** | `13` | `0x08008B2A` | `[config + 0x42]` | `0` = Off, `1` = On | **Front Camera / 360 Panorama**: Enables front-camera auto-switch on exiting reverse gear. |
| **`0x0E`** | `14` | `0x08008B88` | — | — | **No-op**: Bypasses processing. |
| **`0x0F`** | `15` | `0x08008B46` | `[config + 0x43]` | `0` to `100` (%) | **Display Brightness**: Sets LCD backlight PWM duty cycle. |
| **`0x10`** | `16` | `0x08008B52` | `[config + 0x44]` | `0` to `100` (%) | **Display Contrast**: Adjusts LCD contrast register. |
| **`0x11`** | `17` | `0x08008B5E` | `[config + 0x45]` | `0` = Aftermarket, `1` = Factory OEM | **Camera Type / Video Relay Multiplexer**: `0` keeps factory relay off and routes video mux to ArkMicro SoC; `1` asserts GPIOC Pin 13 relay for Toyota OEM camera bypass. |

---

### Outbound UART Notifications (MCU $\rightarrow$ Linux SoC)

The MCU autonomously transmits status updates to the SoC using the same `[0x2E] [CMD] [LEN] [PAYLOAD...] [CHECKSUM]` framing:

| Cmd | Name | Payload | Content / Trigger |
|:---:|---|:---:|---|
| **`0x01`** | **Front Panel & SWC Key Press** | `[keyCode, state]` | Rotary knobs (Volume/Tuning clicks), physical buttons (Home, Back, Power, Navi, Tel), and Steering Wheel CAN keys (`0x3C4`). |
| **`0x02`** | **Key Release / Long-Press** | `[keyCode, duration]` | Key release event or long-press hold duration. |
| **`0x03`** | **Vehicle Status Change** | `[signalId, state]` | Signals decoded from vehicle: Reverse Gear (`1`/`0`), Illumination / Night Mode (`1`/`0`), Handbrake (`1`/`0`), ACC (`1`/`0`). |
| **`0x05`** | **CAN Telemetry Packet** | `[canData...]` | Steering wheel angle (for dynamic parking lines), vehicle speed, and climate control data. |
| **`0x06`** | **PDC Radar Distance Data** | `[sensors 1..8]` | Front and rear parking sensor distance bars (0 to 4 distance levels). |
| **`0x07`** | **Bluetooth AT Response** | `[string...]` | Serial output from the onboard Bluetooth module forwarded to SoC. |
| **`0x0A`** | **Optical Parking Status** | `[status, dist_lo, dist_hi]` | Optical Parking System (OPS) trajectory and distance alert overlay. |
| **`0x12`** | **Display State Sync** | `[mode, day_night, substate]` | Synchronizes screen display mode and night-mode brightness profile. |
| **`0x20`** | **Resistive Touch Coordinate** | `[X_hi, X_lo, Y_hi, Y_lo, state]` | Raw 12-bit ADC coordinates from resistive digitizer panel. |
| **`0x30`** | **DC Voltage / Battery Telemetry**| `[volts_int, volts_frac]` | Real-time vehicle battery voltage monitor from STM32 ADC. |
| **`0x40`** | **Audio Mux / Unmute ACK** | `[state]` | Acknowledgment of power amplifier unmute and analog routing state. |
| **`0x60`** | **8-Channel PDC Raw Matrix** | `[sensors 1..8]` | Raw sensor distance readings from front/rear ultrasonic sensors. |
| **`0x7F`** | **Firmware Identification** | `[28-byte ASCII string]` | Returns `"DCn32-VOLVO-V2.10-20240909  "`. |
| **`0xE2` / `0xE4`** | **Firmware Flashing ACK** | `[status, blockNum]` | Handshake and block receipt ACKs during `can_app.bin` firmware upgrade. |

---

## 6. How to Modify CAN Codes & Build Updates

Using the provided toolset in `tools/mcu_builder/`:

1. **Modify CAN IDs in Table**:
   - Standard Toyota Prado 150 SWC broadcast is `0x3C4`.
   - Update Mode 1 Entry 7 from `0x105` to `0x3C4` using `mcu_rebuild.py` or `can_config_template.json`.
2. **Rebuild the Firmware & Package**:
   ```bash
   ./tools/mcu_builder/build_mcu_update.sh --preset toyota_prado_150
   ```
   **⚠️ This preset also silently patches a second CAN ID** (Mode 1 Entry 4,
   `0x185 -> 0x025`, the reverse/parking-sensor handler) that is **not**
   verified against a real vehicle capture — see the warning at the top of
   this document before running this. The build script prints the same
   warning when this preset is selected.
3. **Deploy via USB**:
   - Copy `output/usb_root/auto_upgrade.txt` and `output/usb_root/can_app.bin` to the root of a FAT32 USB drive.
   - Plug into the unit to auto-flash.
   - **Keep a copy of the stock `can_app.bin` first** — no image-level
     checksum/CRC verification is confirmed to exist, so there is no
     known-good fallback if a patched image causes problems other than
     re-flashing the original.

---

## 7. STM32 MCU Discrete GPIO Pinout & Hardware Controls

> **CORRECTION (2026-08-31).** Four rows in this table were checked
> directly against fresh disassembly while tracing `flag_5e`
> (`docs/mcu/MCU_FIRMWARE_VERIFIED_FINDINGS.md`'s "flag_5e, fully traced"
> section) and found genuinely wrong -- not just a stale label, but the
> wrong GPIO **port** and the wrong function **type**. All four
> (`0x0800599C`, `0x080059B0`, `0x080059D8`, `0x080059E8`) are real,
> confirmed **input reads** (`ldr r3,[r2,#8]` -- the STM32 `IDR`
> register offset, architecturally exclusive to input reads, never
> output control) called from a single shared helper (`0x08005582`),
> not the output/power-gate write functions this table claims. Real
> port+pin, re-derived from the actual literal-pool GPIO base each one
> loads: `0x0800599C` = **`GPIOA Pin 8`** (not `GPIOA Pin 1`),
> `0x080059B0` = **`GPIOC Pin 9`** (not `GPIOA Pin 9`), `0x080059D8` =
> **`GPIOC Pin 7`** (not `GPIOA Pin 7`), `0x080059E8` = **`GPIOB Pin
> 2`** (not `GPIOA Pin 2`). The "Power Amp Mute"/"USB 5V Power
> Rail"/"AM/FM Radio Tuner Power"/"Bluetooth Module Power" *labels*
> for these four rows are consequently also unconfirmed -- they were
> never independently re-derived, just carried over from whatever
> produced this table originally. **The other rows in this table were
> not re-checked this pass** -- this correction is scoped to exactly
> the four addresses verified, not a blanket retraction of the whole
> table, but it's a real reason to treat any row here as needing a
> fresh check before relying on it for something new, not as
> established fact by default.

Disassembled and verified directly from `hardware/MCU/can_app.bin`:

| STM32 Pin | Target / Peripheral | Firmware Control Func | Hardware State & Behavior |
|---|---|:---:|---|
| **`GPIOC Pin 13`** | **OEM Camera Bypass Relay** | `0x080058F8` | High = Closes mechanical relay, connecting factory Toyota camera/screen bypass; Low = Aftermarket mode. |
| **`GPIOC Pin 2`** | **CVBS Video Multiplexer** | `0x0800591C` | Selects composite video input path to RN6752 ITU-656 decoder. |
| **`GPIOB Pin 0`** | **CBT16211A Touch Switch** | `0x08005A3C` | High = Closes touch bus switch connecting resistive digitizer lines to MCU ADC. |
| ~~**`GPIOA Pin 1`** | **Power Amp Mute (`PA_MUTE`)**~~ | `0x0800599C` | **WRONG, see correction above -- real function is an input read of `GPIOA Pin 8`, not an output mute control.** |
| **`GPIOB Pin 6`** | **Microphone / Audio Mux Switch** | `0x08005AA0` | High = Routes Toyota 28-pin factory harness roof mic to SoC ADC (`CMD 0xA0 [0x09, 0x01]`); Low = Routes external 3.5mm pigtail jack (`CMD 0xA0 [0x09, 0x00]`). |
| ~~**`GPIOA Pin 9`** | **USB 5V Power Rail**~~ | `0x080059B0` | **WRONG, see correction above -- real function is an input read of `GPIOC Pin 9`, not a USB power rail control.** |
| **`GPIOA Pin 8`** | **LCD Backlight PWM / Enable**| `0x080059C0` | Enables backlight boost converter / PWM modulation. (A different, nearby address from the corrected rows above -- not itself re-verified this pass.) |
| ~~**`GPIOA Pin 7`** | **AM/FM Radio Tuner Power**~~ | `0x080059D8` | **WRONG, see correction above -- real function is an input read of `GPIOC Pin 7`, not a radio tuner power gate.** |
| ~~**`GPIOA Pin 2`** | **Bluetooth Module Power**~~ | `0x080059E8` | **WRONG, see correction above -- real function is an input read of `GPIOB Pin 2`, not a Bluetooth module power gate. This is the real source `flag_5e` gates on -- see `docs/mcu/MCU_FIRMWARE_VERIFIED_FINDINGS.md`.** |
| **`GPIOB Pin 5`** | **LCD Panel Reset Line** | `0x080059F8` | Hardware reset strobe to Fujitsu 96-pin LCD panel. |
| **`GPIOA Pin 14`**| **SoC Hardware Reset Strobe** | `0x08005A18` | Hardware reset trigger to ARK1668 main processor. |
| **`GPIOA Pin 15`**| **Piezo Reverse Warning Buzzer** | `0x08005A7C` | Generates audible parking sensor / reverse alert beeps. |
| **`GPIOB Pin 4`** | **Status Indicator LED** | `0x08005A5C` | Flashes system status / heartbeat indicator. |

---

## 8. Bluetooth Module Subsystem (`USART3` @ `0x08006700`)

The STM32 MCU controls the onboard **Feasycom FSC-BT8251** Bluetooth 5.0 module via dedicated hardware `USART3`:

* **Module Power**: previously claimed gated by `GPIOA Pin 2` (`0x080059E8`) -- **CORRECTED 2026-08-31, this is wrong** (see the §7 GPIO table correction above): `0x080059E8` is a real input read of `GPIOB Pin 2`, not a power-gate write to any pin. What actually gates the Bluetooth module's power is unconfirmed by this doc as of this correction.
* **Hardcoded AT Initialization Sequence**:
  * `AT+LINKCFG=0\r\n`: Disables automatic legacy reconnection on power-up.
  * `AT+NAME=DC_AUDIO_BT5.0,1\r\n`: Sets default device broadcast name.
  * `AT+PIN=0000\r\n`: Sets default pairing PIN code.
  * `AT+LEDCFG=3\r\n`: Configures Bluetooth status LED blinking rate.
  * `AT+AUDROUTE=1\r\n` / `AT+AUDROUTE=2\r\n`: Switches audio paths between hands-free telephony (HFP) and media streaming (A2DP).
  * `AT+UPGRADE\r\n`: Triggers Bluetooth module UART bootloader flashing mode.
* **SoC Command Passthrough**:
  * Inbound `CMD 0x87` from `/dev/ttyHS0` is piped directly to `USART3` to execute custom AT commands.
  * Outbound responses from `USART3` are framed as `CMD 0x07` packets and transmitted to the SoC.

---

## 9. `CMD 0x88` TEA Challenge/Response (`0x080050A0`)

> **CORRECTED (2026-08-30).** This section previously claimed the MCU
> "verifies the token" and enters "a restricted security mode
> (disabling the touchscreen pass-through switch... and muting audio)"
> on failure. **Neither claim has any disassembly basis and both are
> now retracted.** No MCU-side comparison/verification step was ever
> found (this section never cited one), and this session traced the
> app-side ("SoC") half of this exchange all the way through real
> Ghidra decompilation of `libMcuCenter.so` and found it is **fully
> decorative**: the MCU's decrypted reply is written to a debug-log
> string and nowhere else; the "random" challenge value is generated
> via two real `rand()` calls whose results are both discarded and
> overwritten with a hardcoded constant before ever being read again.
> See `docs/mcu/MCU_FIRMWARE_VERIFIED_FINDINGS.md`'s two `CMD 0x88`
> sections (2026-08-30) for the full, address-verified trace on both
> the MCU and SoC sides. The real, disassembly-confirmed facts below
> are unaffected by this correction and remain accurate.

The MCU firmware implements a TEA-cipher (32-round) exchange on `CMD 0x88`:

* **Encryption Routine**: Located at `0x080050A0` with standard TEA constant `DELTA = 0x9E3779B9`.
* **Decryption Routine**: Located at `0x08005124`.
* **Wire format**: the SoC sends an 8-byte value via `CMD 0x88`:
  $$\text{Packet: }\texttt{[0x2E] [0x88] [0x08] [d0..d7] [CHK]}$$
* **The real key** (16 bytes, ~32-bit effective entropy) was fully
  recovered this project -- see `hardware/MCU/source/include/tea_crypto.h`
  and `docs/mcu/MCU_FIRMWARE_VERIFIED_FINDINGS.md`'s TEA-key sections,
  including the finding that the exact same key is shared across the
  entire `DCn32` product line (Volvo and Acura variants alike), not
  per-device.

---

## 10. Live MCU Firmware Dump -- RETRACTED

> **RETRACTED (2026-08-30).** This section previously claimed a live
> SWD/hardware dump of the resident bootloader, the running
> application (under the name `"Limcet-V1.0-1302"`), and an EEPROM/
> NVRAM sector, plus a detailed BD37033 I2C2 audio-engine analysis
> supposedly derived from those files. **None of this was real.** The
> underlying files (`hardware/MCU/live_dumps/*.bin`) were proven
> fabricated and deleted in a prior session -- cross-checked against
> the verified-correct `can_app.bin`, they disagreed on 99.7%+ of
> non-placeholder words, and the extraction tool itself was found to
> have a real bug that made it read live CPU register state instead of
> flash content for a large fraction of addresses. RDP Level 1 is
> confirmed active on this chip and has blocked every extraction method
> actually tried. See `hardware/MCU/live_dumps/README.md`'s own
> retraction notice and `docs/mcu/MCU_FIRMWARE_VERIFIED_FINDINGS.md`'s
> "CRITICAL SAFETY FINDING" section for the real, live-confirmed RDP1
> mechanism. This section is left empty rather than removed so any
> existing links/references resolve to the correction rather than a
> missing anchor.
