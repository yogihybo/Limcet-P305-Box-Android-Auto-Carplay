# Limcet STM32F105 Companion MCU Source Code

Standalone bare-metal C firmware codebase for the **STM32F105RBT6** companion MCU used in the Limcet Box P305 / P306 CarPlay / Android Auto head unit platform.

---

## 1. Directory Structure

```
hardware/MCU/source/
├── Makefile                     # Build system (generates .bin, .hex, .elf, .lst)
├── stm32f105_app.ld             # Linker script (links at application base 0x08003000)
├── README.md                    # This documentation
├── include/
│   ├── stm32f105.h              # Peripheral register maps (RCC, GPIO, AFIO, bxCAN, USART)
│   ├── can_driver.h             # bxCAN1 driver & circular RX ring buffer definitions
│   ├── uart_protocol.h          # SoC UART communication framing & command definitions
│   ├── vehicle_profiles.h       # Vehicle CAN message dispatch tables & button mapping
│   └── tea_crypto.h             # CMD 0x88 TEA cipher (real algorithm + real recovered key)
└── src/
    ├── startup_stm32f105.c      # Vector table & Reset_Handler
    ├── main.c                   # System clocks, watchdog, GPIO init, and main loop
    ├── can_driver.c             # bxCAN1 driver implementation & ISR
    ├── uart_protocol.c          # USART2 driver (/dev/ttyHS0 @ 38400) & SoC protocol engine
    ├── vehicle_profiles.c       # Toyota Prado 150 CAN decoding implementation
    └── tea_crypto.c             # CMD 0x88 TEA cipher implementation
```

## Status: real, disassembly-verified findings, not just clean-room guesses

This source started as a plausible-looking clean-room reimplementation
inherited from an earlier, largely unverified handoff document. As of
2026-08-29 a long session of direct disassembly against the real,
unprotected reference binary (`hardware/MCU/other_vehicles/volvo_dcn32_v2.10_20240909_can_app.bin`, RDP-locked on
the actual chip but freely readable as a file) replaced most of the
guesswork with confirmed real behavior -- and found and fixed several
real errors along the way (a wrong SoC-reset pin, fabricated CAN IDs, a
misattributed GPIO relay). **`docs/mcu/MCU_FIRMWARE_VERIFIED_FINDINGS.md` is
the authoritative, continuously-updated record of every finding** --
read it before trusting any specific address/pin/command claim in this
source's own comments, which may lag behind the latest correction.

Headline real findings, each with much more detail in that doc:
- **`GPIOB Pin 14`**, not `PC13`, is the real ArkMicro SoC hardware-reset
  line -- confirmed both by disassembly and by this project's own earlier
  live-hardware SWD finding.
- **`GPIOC Pin 13`/`Pin 2`** are a real, hardware-confirmed combined
  audio+video OEM-bypass relay pair (your own stock head unit's screen
  and speakers going dark when SWD halts the MCU is direct, independent
  confirmation of this, not just static analysis).
- **`CMD 0x88`'s TEA cipher key was fully recovered** (not guessed) by
  tracing the real firmware's own `.data` init table to its flash source
  bytes -- real algorithm, real key, real (weak, ~32-bit effective)
  entropy, all in `tea_crypto.h`/`.c`.
- **Prado command set (2026-11-17):** the app now follows the Prado's own
  `Limcet-V1.0-1302` firmware, not the Volvo reference. It handles only
  `0x81`, `0x82`, `0xA0`, `0xFF` and `0xE1`. `0x84`/`0x85`/`0x87`/`0x88`
  (audio route, AT relay, TEA challenge) are Volvo-only and ignored.
  `CMD 0xA0` ID `0x00` sets the camera mode (1 → 1, 2 → 2, else 0), which
  gates the CMD `0x01` reverse bit; ID `0x11` is ignored, as on the Prado.
  The rear DIP switch is reported as CMD `0x30`, and reverse comes only
  from CAN. Still different from the factory: the Task 5 camera relay
  outputs (PC12/PB8 on reverse in factory-camera mode; PC15/PC10/PA15 for
  IDs `0x0F`/`0x10`), and ID `0x09`'s PB9 wired reverse input. See
  `docs/mcu/MCU_COMMAND_REFERENCE.md`'s "Prado MCU: ground truth" section.
- **The full real `CMD 0xA0` settings list was cross-referenced against
  the actual stock vendor app** (`MCUAdapter_BoxP300` in
  `usr/lib/libMcuCenter.so`) -- every populated item index matched to its
  real display label and its real MCU-side effect. `id=0x11`'s real
  vendor-assigned meaning is **"Microphone,"** not camera-related as
  earlier guessed (on the Prado, the MCU ignores it).
- The Toyota Prado 150 CAN IDs below (`0x3C4`/`0x025`/`0x127`) were
  **never actually disassembly-derived** -- they don't appear in any of
  this project's three real reference firmware binaries' own CAN
  dispatch tables. Real, confirmed values exist (see "Customizing
  Vehicle CAN Codes" below) but are themselves only as trustworthy as the
  real firmware's own built-in vehicle-profile guess, not an independent
  Prado-specific capture -- `docs/mcu/MCU_CAN_BUS_SWD_SNIFFING_PLAN.md` and
  `tools/can-sniffer/` exist to get a real one.
- **The full `CMD 0xA0` settings-list (all 18 ids) was fully traced and
  resolved**, using Ghidra (headless, real decompilation) once manual
  disassembly hit a genuine register-reuse ambiguity it couldn't resolve
  on its own. Along the way, a **real inconsistency in the stock vendor
  firmware's own code** was found and confirmed, not introduced by this
  project: `id=0x00`'s real *display name* in the stock "Car Setting" UI
  is **"Reversing camera"**, while its real *value options* (the pair the
  MCU actually receives on the wire) are `"OEM Microphone"`/
  `"AfterMarket Microphone"`; conversely `id=0x11` is *named*
  **"Microphone"** but its value options are the unrelated
  `"Off"`/`"On"`/`"12V Active"`. Two independent vendor functions
  (`getSetItemText()` for the display name, `getSetItemValueTexts()` for
  the value options actually sent by `syncSettingDataToMcu()`) switch on
  the same id and have genuinely drifted out of sync in the stock code --
  both findings are independently disassembly-confirmed. This project's
  own `custom_ui` toggles are wired against the value-options/wire-
  protocol path (the one that actually reaches the MCU), not the stock
  UI's own label, since the label is the one shown to be unreliable. See
  `docs/mcu/MCU_FIRMWARE_VERIFIED_FINDINGS.md`'s "COMPLETE: full settings-name
  resolution via Ghidra" section for the full trace and the complete
  18-id table.
- **`CMD 0x90` ("Diagnostic Flash/SRAM readback") never existed and has
  been removed.** It would have been a real, working arbitrary-memory-
  read primitive (an RDP-Level-1 bypass and full-flash-dump vector, had
  it been real -- RDP only blocks external debugger access, not the
  CPU's own flash reads). Checked directly against this device's own
  `can_app.bin` (its real 9-entry command dispatch table + exact bounding
  loop, read straight out of the binary) plus 4 other real DCn32-family
  firmware variants, including a cross-vendor Acura build with a
  genuinely different 7-entry table -- `0x90` appears in none of them.
  See `docs/mcu/MCU_FIRMWARE_VERIFIED_FINDINGS.md`'s "CMD 0x90 -- disproven"
  section for the full multi-firmware trace.

---

## 2. Building the Firmware

To compile the binary:

```bash
cd hardware/MCU/source
make
```

For the bench board, build with `make BENCH=1`. Nothing drives the ignition input
(PD2, active low) on a bench board, and its pull-up reads as "ignition off", which parks
the MCU after a few seconds; the bench build treats ignition as always on and writes to
`build_bench/` instead. `build/can_app.bin` is always the vehicle build -- never put a
bench build on the car, it would never power down.

The build produces:
- `build/can_app.bin`: Raw flash binary linked at `0x08004000`.
- `build/can_app.elf`: ELF binary with symbols.
- `build/can_app.hex`: Intel HEX file.
- `build/can_app.lst`: Complete assembly disassembly listing.

---

## 3. Customizing Vehicle CAN Codes

To edit or add CAN bus frames (e.g. steering wheel controls, reverse gear, illumination):

1. Open `src/vehicle_profiles.c`.
2. Edit or add handlers:
   ```c
   static void handle_toyota_prado_swc(const CanFrame *f) {
       // Decode button bitmasks from f->data[0..7]
       // Forward key events to SoC:
       uart_send_key_event(KEYCODE_VOL_UP, true);
   }
   ```
3. Update the dispatch table (`g_mode1_table`, `g_mode2_table`, etc.) --
   **the real, current values below are the disassembly-confirmed ones**
   (`Mode 1` is the real firmware's own "Default/Primary Profile"; see
   `vehicle_profiles.h` for full derivation and honesty caveats -- these
   are still not an independent Prado-specific CAN capture, just the real
   firmware's own built-in guess):
   ```c
   static const CanDispatchEntry g_mode1_table[] = {
       { TOYOTA_PRADO_CAN_SWC,    handle_toyota_prado_swc },     /* 0x105 */
       { TOYOTA_PRADO_CAN_STATUS, handle_toyota_prado_status },  /* 0x28A */
       { TOYOTA_PRADO_CAN_GEAR,   handle_toyota_prado_reverse }, /* 0x185 */
       ...
   };
   ```
4. Run `make`.

---

## 4. Packaging & USB Flashing

To package the compiled firmware into a ready-to-flash USB update:

```bash
./tools/mcu_builder/build_mcu_update.sh -i hardware/MCU/source/build/can_app.bin --direct
```

This creates:
- `tools/mcu_builder/output/usb_root/auto_upgrade.txt` (0-byte trigger flag)
- `tools/mcu_builder/output/usb_root/can_app.bin` (Firmware payload)

Copy both files directly onto the root of a FAT32-formatted USB flash drive and plug it into the device to auto-flash.
