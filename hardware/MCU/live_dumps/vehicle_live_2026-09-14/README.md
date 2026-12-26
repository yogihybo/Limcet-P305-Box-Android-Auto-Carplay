# Vehicle MCU Live Extraction & Reconstruction Archive (2026-09-14)

**Target Unit**: Physical Limcet P305/P306 Head Unit installed in Toyota Prado
**Target Silicon**: STM32F105RBT6 (LQFP-64, Connectivity Line)
**Security Level**: Active Readout Protection Level 1 (RDP1, `FLASH_OBR = 0x03FFFFFE`)
**Debug Probe**: Raspberry Pi Pico running CMSIS-DAP v2 (`tools/pico_stm32.cfg`)
**Status**: **Bootloader + application both 100% reconstructed and hardware-verified
running end-to-end on physical silicon with zero faults.**

---

## TL;DR — what to flash

**[`../combined_factory_boot_factory_app_64k.bin`](../combined_factory_boot_factory_app_64k.bin)**
is the flagship deliverable: the fully-authentic reconstructed factory
bootloader + the 100%-reconstructed factory application, combined into one
64KB image. Hardware-confirmed on the spare STM32F105RBT6 test board:
authentication handshake passes, `SCB->VTOR` correctly relocates to
`0x08003000`, zero faults (`CFSR`/`HFSR` both `0`), CAN1 active at 500kbps,
watchdog serviced, all 13 cooperative tasks scheduling. **Never flash this
(or anything in this project) to the live vehicle unit** — all testing has
been on the spare board only.

See `docs/mcu/BOOTLOADER_HANG_TRACE_2026-09-14.md` for the full, detailed trace
of how the bootloader reconstruction got from a permanent hang to this
working state, and what each of the 3 real bugs found along the way was.

---

## Partition Captures

### 1. Factory IAP Bootloader (Raw Silicon Capture)
- **File**: `live_factory_bootloader_12k_raw.bin` (read-only, `chmod 444` — forensic provenance copy, never modify)
- **Memory Range**: `0x08000000` – `0x08002FFF` (12,288 bytes / 3,072 words)
- **SHA-256**: `8910e32f80f93983595beea7ec0cb79f9fdc624738783d51539ca392e2525ac0`
- **Extraction**: 2,954 / 3,072 words read directly from silicon (96.16%); the
  remaining 118 words are architecturally-unreachable gaps (512-byte VTOR
  alignment, reserved exception vectors) — resolved via disassembly, not
  extracted.

### 2. Factory Application (Raw Silicon Capture)
- **File**: `live_factory_app_52k_raw.bin` (read-only, `chmod 444`)
- **Memory Range**: `0x08003000` – `0x0800FFFF` (53,248 bytes / 13,312 words)
- **SHA-256**: `db6d20ae89a14cd7363ef26cbb99abd0c7ac5f9dc53b4b1fbbf4b0581b53fca8`
- **Extraction**: 12,584 / 13,312 words read directly from silicon (94.53%).
- **Note**: the first two words (`0x08003000` initial SP, `0x08003004` reset
  vector) fell in an extraction gap here — see the reconstruction note below,
  this is exactly where the one real bug in the app reconstruction was.

### 3. Factory IAP Bootloader — Reconstructed, hardware-verified working
- **File**: `live_factory_bootloader_12k_reconstructed.bin`
- **SHA-256**: `9dd304f64dae1c3cfa7b248143d0930f34be42ba8311a04122f77b68f5ab6624` (2026-11-14; `.data` scatterload restore `0x0800018C`, prescaler tables, and word-aligned ADC literal `#0x44`; verified running on physical silicon; see `MCU_FIRMWARE_VERIFIED_FINDINGS.md` §37)
- **Reconstruction tool**: `tools/patch_factory_bootloader_live.py` (113/113 gap words patched)
- **Real bugs found and fixed along the way** (all with hardware evidence,
  full detail in `docs/mcu/BOOTLOADER_HANG_TRACE_2026-09-14.md`):
  1. `0x08000234` — halfword-swapped encoding (decoded as garbage instead of
     the intended `orr.w r0,r0,#0x10000`), which broke `SetSysClock()` /
     HSE+PLL lock.
  2. `0x08001C20` — same halfword-swap bug class, in a UART transmit retry
     loop; decoded as a self-branch infinite loop instead of the intended
     backward retry branch.
  3. `0x08002000` — a `__main` scatter-load table entry using ARM Compiler's
     relative-encoded jump scheme; the original guess computed a target that
     silently bypassed the entire download-check / peripheral-init / app-
     validation path. Routed to a safe no-op (skips a 52-byte non-critical
     `.data` copy) to unblock the real control flow.
- **Result**: clock config, download-timeout handling, authentication
  handshake write, application validation, and jump-to-application all
  confirmed working end-to-end on real hardware.

### 4. Factory Application — Reconstructed, 100% complete, hardware-verified working
- **File**: `live_factory_app_52k_reconstructed.bin`
- **SHA-256**: `185f8978ed0286b852751ecf3e5ac6555ce8cad7e663871110d48f6cc3964661` (2026-12-27, findings section 56: a crash and the factory-picture test corrected; was `d5b2d19c...` from 2026-11-17, findings section 51: 4 misaligned words corrected; was `b5b99a7a...` after the section 48 audit (33 words), `82c2a8e7...` before it and `27bf49bb...` before the `0x0800341C` `SetSysClockTo72` call fix, findings section 46)
- **2026-11-15 fix**: `0x0800341C` was reconstructed as `0xBD10FEF3` (`bl 0x08003204`), calling `SysTick_Handler` instead of `SetSysClockTo72` (`0x08003310`), leaving the factory app running on 8 MHz HSI with SysTick running 9x slow. Corrected to `0xBD10FF79` (`bl 0x08003310` / `pop {r4, pc}`). See `docs/mcu/MCU_FIRMWARE_VERIFIED_FINDINGS.md` section 46.
- **Reconstruction tool**: `tools/patch_factory_app_live.py` (573/573 gap
  words patched — 0 unresolved words remaining in the active code/data range
  `0x08003000`–`0x0800D398`; everything past that is genuinely erased flash).
- **The one real bug**: the app's own reset vector at `0x08003004` was
  originally reconstructed as `0x08003151` (the address of `__main`, the C
  runtime scatter-loader) instead of the true `0x08003599` (`Reset_Handler`,
  which calls `SystemInit()` — the function that actually sets
  `SCB->VTOR = 0x08003000` — before tail-jumping to `__main`). Skipping
  `Reset_Handler` meant `SCB->VTOR` was never relocated, so the first
  interrupt to fire (CAN1_RX1) vectored through the bootloader's own
  (mostly-unimplemented) vector table instead of the application's real
  handler, trapping permanently. Fixed by correcting vector 1 to `0x08003599`.
  See `docs/mcu/BOOTLOADER_HANG_TRACE_2026-09-14.md` section 24 for the full
  trace and the bootloader-side investigation that narrowed this down before
  the exact root cause was found.

---

## Combined, flashable images

| File | Contents | Status |
| :--- | :--- | :--- |
| [`../combined_factory_boot_factory_app_64k.bin`](../combined_factory_boot_factory_app_64k.bin) (SHA-256 `b803bf40971f75a63135c0ddea48d385700f017fefdc79bbb92bf1f9b4cfdc56`, regenerated 2026-12-27, findings sections 48, 51 and 56) | Reconstructed factory bootloader (#3 above) + reconstructed factory app (#4 above) | **Flagship deliverable.** Hardware-verified on the spare board: auth handshake passes, VTOR correctly relocated, zero faults, CAN1 active, watchdog serviced, scheduler running all 13 tasks, physical in-place UART update verified bit-for-bit. This is the fully-authentic factory firmware stack. |
| [`../../mixed_test_images/combined_cleanroom_boot_factory_app_64k.bin`](../../mixed_test_images/combined_cleanroom_boot_factory_app_64k.bin) (SHA-256 `d93e4c8d4c413216878824fc12575724b2c0414bdff932d681ba70d3b27baa6d`, regenerated 2026-12-27 with the OEM-protocol clean-room bootloader and the audited app, findings sections 48, 51 and 56) | This project's own clean-room bootloader (`hardware/MCU/bootloader/`) + reconstructed factory app (#4 above) | Working alternative combo — the clean-room bootloader explicitly sets `SCB->VTOR` itself before jumping (see its `jump_to_application()`), so it doesn't depend on the app's `Reset_Handler` running correctly. **Re-flashed and independently hardware-verified on the spare board (2026-09-14, post vector-fix regeneration)**: handshake `*0x20004000 == 0x20141003` pass, `SCB->VTOR == 0x08003000` pass, `CFSR`/`HFSR` both `0` sustained across repeated samples, `MSP = 0x20001710` matching the factory-bootloader combo's own confirmed value, CAN1 active (`CAN1->MSR = 0x00000C00`, `CAN1->BTR = 0x00140008` — 500kbps, the clean-room bootloader's own timing config), `PC` genuinely advancing through app code with no stuck/trapped state observed. |

---

## Critical Reassembly & Safety Notes
- **Never flash any of this to the live vehicle unit.** All testing is on
  the spare STM32F105RBT6 test board only.
- **Do NOT apply `tools/patch_silicon_dump.py` to any file in this
  directory**: that patcher is a calibration tool for validating the
  extraction methodology against this project's own clean-room GCC binary
  (different address layout) — it was never meant to be applied to real
  factory silicon dumps.
- Both raw dumps (`live_factory_bootloader_12k_raw.bin` and
  `live_factory_app_52k_raw.bin`) are write-protected (`chmod 444`) to
  guarantee forensic provenance. Never modify them in place — regenerate the
  `_reconstructed.bin` outputs via the patch tools instead.
- Superseded, earlier-generation dumps and patches (pre-dating this
  directory) have been moved to
  [`../superseded/`](../superseded/README.md) — do not flash anything from
  there.
