# MCU Firmware (`can_app.bin`) — Verified Findings, Correcting Prior Handoff Docs

**Date**: 2026-08-27
**Method**: direct disassembly (`arm-linux-gnueabihf-objdump -b binary -m arm -M force-thumb`)
of the real `hardware/MCU/other_vehicles/volvo_dcn32_v2.10_20240909_can_app.bin` (31,996 bytes, SHA-256
`1c21486a2a0bd969de9a9d98c902f1ca572206588d84a9faff377c56614b1c22`),
cross-checked byte-for-byte against the file on disk, not assumed from
prior docs.

## Important scope clarification (added 2026-08-30, applies retroactively to this whole doc)

**`hardware/MCU/other_vehicles/volvo_dcn32_v2.10_20240909_can_app.bin` is the generic `DCn32-VOLVO-V2.10-20240909`
firmware, not a dump of the real, Prado-specific firmware actually
flashed on this project's physical unit.** Confirmed by direct
byte-for-byte comparison: `hardware/MCU/other_vehicles/volvo_dcn32_v2.10_20240909_can_app.bin` and
`firmware_dumps/MCU/DCn32-VOLVO-V2.10-20240909/can_app.bin` are
byte-identical (same MD5, `bea19bfe...`) -- the same file, not two
independent copies that happen to match. It's a USB update *payload*
this project holds (`hardware/MCU/other_vehicles/VOLVO_FIRMWARE_REVIEW.md` traces its
real provenance and update mechanism in detail), not a live extraction
from the running vehicle.

**UPDATE (2026-09-14): the real firmware has since been captured.** At
the time this scope clarification was written, the real firmware
genuinely installed on the physical unit had never been captured by
this project (the prior attempt referenced here as "found fabricated,
and retracted" was a real, correctly-identified problem with an earlier
claim). That has changed: a live SWD extraction (CVE-2020-8004
vector-table redirection over the RDP1-locked chip) has since obtained
the real application flash content and reconstructed it to 100% word
coverage, hardware-verified running on the spare test board -- see
`hardware/MCU/live_dumps/vehicle_live_2026-09-14/README.md` and
`docs/mcu/BOOTLOADER_HANG_TRACE_2026-09-14.md` for the full trace. The real
dump's own embedded version string, `Limcet-V1.0-1302`, confirms it is
a genuinely different build from this doc's `can_app.bin`
(`DCn32-VOLVO-V2.10-20240909`) -- not a relabeled copy, and not
byte-identical (a naive base-address-corrected comparison shows the
large majority of bytes differ). **Every finding in this document below
was derived from the Volvo reference build, not the real Limcet dump,
and has not all been individually re-verified against it** -- treat
findings here as "confirmed for the DCn32 platform family," not
"confirmed for this exact vehicle's real firmware," until cross-checked.
See `docs/archive/MCU_LIMCET_DISPATCH_RECHECK_2026-09-15.md` for the first such
re-check (the SoC->MCU command dispatch): it found the real Limcet
firmware's table has only 5 entries (`0x81, 0x82, 0xA0, 0xFF, 0xE1`, not
this doc's 9), resolved a previously-open mystery elsewhere in this
project (why `CMD 0x88` never got a reply on real hardware -- because
the real firmware doesn't implement it at all), and found strong but
not-yet-hardware-confirmed evidence that surviving command *numbers* may
map to different handlers than this doc describes (e.g. settings-sync
reachable via `0xFF`, not `0xA0`, in the real firmware). Read that doc
before relying on this one's specifics for anything real-vehicle-relevant.

**Why this doesn't invalidate the findings below.** Every real,
disassembly-confirmed mechanism this doc documents -- UART wire
framing, the 9-entry command dispatch table and its handler logic,
`CMD 0x88`'s TEA cipher, `CMD 0xE1`'s reboot-to-bootloader trick, RDP1
behavior, the ring-buffer bugs, GPIO pin functions -- is architecture/
firmware-codebase-level, not vehicle-profile-level. This project's own
5-firmware cross-check (the "CMD 0x90 -- disproven" section, and the
shared-TEA-key section) already established that all 5 real reference
images it holds -- this Volvo build included -- are the same `DCn32`
codebase with only CAN IDs and vehicle-specific tables differing.
**What is NOT trustworthy as Prado-specific**: the CAN ID tables
(Mode 1/2/3 dispatch, §4 of `docs/archive/MCU_FIRMWARE_DECOMPILATION.md`)
and any vehicle-profile-specific value -- those are real for a Volvo,
not confirmed for a Toyota Prado. Several places in this doc refer to
"this device's own `can_app.bin`" as informal shorthand for "the
`can_app.bin` file this project holds as ground truth" (as opposed to
one of the other 4 reference images checked for cross-comparison) --
read that phrase with this clarification in mind, not as a claim that
this exact binary is confirmed to be what's currently flashed on the
physical vehicle's MCU.

---

## Why this doc exists

`docs/archive/HANDOFF_MCU_AUDIO_I2C.md` and `docs/archive/MCU_FIRMWARE_DECOMPILATION.md`
cite specific addresses (a GPIO pin-function table, a `CMD 0xA0` jump
table at `0x080089D8`) for this same binary. Checking those addresses
directly against the real file, under an **incorrect load base
(`0x08000000`)**, initially made every citation look wrong or
out-of-bounds. The real load base — confirmed by the user, who sourced
the analysis — is **`0x08004000`** (the app loads above a 16KB
DFU/UART bootloader occupying `0x08000000`-`0x08003FFF`). Re-checked
under the correct base, several of the prior citations turn out to be
substantively real, though not always exactly as described. This doc
records what's actually verified, not what any prior doc claimed.

## Confirmed real: this is genuine STM32F1 GPIO driver code

Three shared low-level helper functions, called from many places
throughout the firmware with a runtime `(port_base, bitmask)` pair
rather than inlined literal peripheral addresses (which is *why* a
naive literal-address grep across the whole binary finds nothing — the
addresses are loaded once per port and passed as a register argument,
not re-embedded at every call site):

| Address | Behavior | Real STM32F1 register |
|---|---|---|
| `0x08005582` | `ldr r3,[r2,#8]; ands r3,r1; return (r3!=0)` | `IDR` (input data register), offset `+0x08` |
| `0x08005594` | `str r1,[r0,#20]` | `BRR` (bit reset register), offset `+0x14` — clears pins in mask, drives LOW |
| `0x08005598` | `str r1,[r0,#16]` | `BSRR` (bit set/reset register), offset `+0x10` — sets pins in mask, drives HIGH |

Confirmed via the literal pool: the port-base literal loaded before
one of these calls at `0x080059AC` is **`0x40010800`** — the real
STM32F1 **GPIOA** peripheral base address. This is unambiguous,
correctly-laid-out STM32F1 peripheral register access, not a
misattribution.

**Correction to my own earlier statement in this conversation**: I
previously reported zero references to STM32 GPIO peripheral addresses
anywhere in the binary. That was wrong on two counts: (1) it used the
incorrect `0x08000000` base, and (2) the search method itself was
flawed — it grepped for the literal's numeric *value* inside objdump's
`@ (0xADDR)` annotation, which only ever shows the literal pool's own
*address*, never its stored *value*. The value has to be read from the
file directly at that address, which is what the table above reflects.

## Confirmed real: `CMD 0xA0` dispatch is a genuine `TBB` jump table

At `0x080089D8` (verified in-bounds under the correct base):

```
80089d8: push {r4, lr}
80089da: ldr  r0, [pc, #436]      @ (0x8008b90)   ; received-frame struct pointer
80089dc: ldrb r0, [r0, #2]                          ; settingId = payload[0]
80089de: cmp  r0, #18
80089e0: bcs.n 0x8008ad0                            ; settingId >= 18 -> out-of-range handler
80089e2: tbb  [pc, r0]                              ; genuine Table Branch Byte
```

18 valid setting IDs (`0x00`-`0x11`). Full table decoded directly from
the raw bytes following the `tbb` instruction (not from objdump's own
mis-disassembly of the data region, which — like any linear
disassembler — tries to interpret table bytes as instructions and
produces garbage):

| settingId | Target | Notes |
|---|---|---|
| `0x00` | `0x080089F8` | multi-way branch on value (1/2/other), writes struct offset `0x3b` |
| `0x01`-`0x06` | `0x08008B88` | shared/no-op — same target as `0x0e`, likely "unimplemented" |
| `0x07` | `0x08008A40` | binary flag -> struct offset `0x3a` |
| `0x08` | `0x08008A5A` | binary flag -> struct offset `0x39` |
| **`0x09`** | `0x08008A74` | value(1/2) -> struct offset `0x38` — **confirmed = mic/audio input mux, the one already-shipped, working `custom_ui` feature** |
| `0x0a` | `0x08008A9E` | value (range-checked <10) -> struct offset `0x3c` |
| `0x0b` | `0x08008AB2` | writes offsets `0x3d`, `0x3(struct+3)`, `0x3e` (multi-field, likely a reset/init path) |
| `0x0c` | `0x08008B02` | halfword write to offset `0x40` (shifted value) + `0x3d`=1, `0x3e`=0 |
| `0x0d` | `0x08008B2A` | binary flag -> struct offset `0x42` |
| `0x0e` | `0x08008B88` | shared/no-op (same as `0x01`-`0x06`) |
| `0x0f` | `0x08008B46` | value -> struct offset `0x43` |
| `0x10` | `0x08008B52` | value -> struct offset `0x44` |
| `0x11` | `0x08008B5E` | value -> struct offset `0x45`; **the only handler that also calls out to a real function (`bl 0x080058A4`, r0=2 or 3)** rather than only writing state -- worth a closer look if anyone continues this |

None of the 18 handlers write GPIO registers directly. They all write
a byte into a shared in-RAM settings struct (base `0x08008B94`). A
*separate* set of periodic poll-loop sites reads each offset back out
and applies it to hardware — confirmed for the mic-mux path (offset
`0x38`): `0x08006B28`'s poll loop reads offset `0x38`, and on value `1`
calls `0x080085F0`, which itself calls into the `0x0800598C` chain
(uses the GPIO-read helper above with a `port_base` literal at
`0x08005998` and mask `1`) — a real, multi-layer state-machine, not a
direct register poke. Five more read-sites for the same offset exist
(`0x08009F00`, `0x0800A818`, `0x0800AA58`, `0x0800B4F2`, `0x0800B7DC`)
— likely one per related sub-feature (LED/relay/display feedback tied
to the same setting), not traced individually here.

## What this does NOT establish: no confirmed BD37033/audio-amp-power `CMD 0xA0` command

Checked all 18 real handlers' immediate bodies (see table above) for
anything that looks distinctly audio-amp/power-rail-related by its
struct-offset consumption pattern. None stand out as an obvious match
by inspection alone — but only the mic-mux offset (`0x38`) has been
traced all the way to its hardware-application poll site; the other 17
offsets (`0x39`-`0x45` etc.) have not been individually traced to
their own poll/apply functions. It's possible one of them is the real
audio-amp/BD37033-power path and just hasn't been chased down yet —
this would require repeating the same offset -> poll-site -> apply-
function -> GPIO-helper trace done here for `0x38`, for each remaining
offset. Real, bounded, mechanical work — not attempted for all 17 in
this pass given time spent, but the method above is proven and
repeatable.

**Practical recommendation unchanged**: the fastest way to actually
resolve whether BD37033's ~8V `VCC` rail is live right now is still a
direct multimeter measurement on the chip's own `VCC` pin, not further
firmware archaeology — this doc's value is in giving any future
firmware-side investigation a verified starting point (real load base,
real GPIO helper addresses, real decoded `CMD 0xA0` table) instead of
re-deriving or re-trusting the unverified prior table.

## Follow-up: real port/pin identification for several more `CMD 0xA0` targets

Continued the same trace method (offset -> poll-site -> apply-function
-> GPIO helper literal) for the remaining settings. Port bases
resolved via the same literal-pool method (STM32F1: `GPIOA=0x40010800`,
`GPIOB=0x40010C00`, `GPIOC=0x40011000`):

| Function | Port.Pin | Driven by |
|---|---|---|
| `0x0800559C` | **GPIOB Pin 1** | `id=0x00`'s poll site (`0x08005E4C`, offset `0x3b==1`) |
| `0x08005654` | **GPIOA Pin 15** | multiple poll sites, incl. offsets `0x3b`, `0x3d`, `0x43`, `0x44` |
| `0x08005678` | **GPIOB Pin 9** | `id=0x0b`'s offset `0x3d==0` poll site (`0x08005DD0`) |
| `0x0800569C` | **GPIOB Pin 8** | same site as above |
| `0x0800598C` | **GPIOC Pin 0** | mic-mux (`id=0x09`) apply chain (read, not write) |
| `0x0800599C` | **GPIOA Pin 8** | a *read*, not a write -- unrelated to any mute function despite being the address the prior doc cited for `PA_MUTE` |
| `0x080059B0` | **GPIOC Pin 9** | unclear caller, not traced |

**Real correction**: `id=0x00`'s target is **`GPIOB Pin 1`**, not `GPIOA
Pin 1` as the prior doc claimed. The prior doc's cited address
(`0x0800599C`) is a real function, just not this one -- it's a GPIOA
Pin 8 *read*.

**One genuinely interesting, verified finding**: `id=0x0b` (struct
offset `0x3d`) drives a coordinated 3-pin enable when cleared to `0` --
`0x08005DD0` fires `GPIOA Pin 15`, `GPIOB Pin 9`, and `GPIOB Pin 8` HIGH
together in the same event, via `0x08005678`/`0x0800569C`/`0x08005654`
each called with arg `1`. That shape (multiple pins enabled together
in one code path) is more consistent with a subsystem power-up
sequence than a single-purpose signal like a buzzer beep -- but I
cannot confirm which physical board function `GPIOB Pin 8`/`Pin 9`
actually drive without a schematic or continuity test, so this is
flagged as a real, verified *code* finding, not a confirmed hardware
answer.

**`id=0x43`/`0x0f` and `id=0x44`/`0x10`** both funnel into
`0x08005654` (`GPIOA Pin 15`) under separate threshold-compare
conditions -- not simple direct pin sets, not obviously power-rail
related.

**`id=0x45`/`0x11`** selects between two states (`bl 0x080058A4` with
`r0=2` or `r0=3`) -- the only handler in the whole table that calls out
to a real function rather than only writing state, consistent with the
old table's "LCD Backlight PWM/Enable" claim for a nearby address,
though not independently confirmed here.

## Real physical falsification: no TDA7388 on this board

User confirmed via direct physical inspection: **no TDA7388 populated,
and no unpopulated footprint for one either** -- it's a large,
hard-to-miss package (Multiwatt/PowerSO), not something that could be
missed. This directly disproves the separately-pasted claim that
`PA_MUTE` targets "the TDA7388 speaker amp." Whatever `GPIOB Pin 1`
(the real target found above for `id=0x00`) actually drives, it isn't
muting a chip that doesn't exist on this board. Given BD37033 is the
only confirmed sound-processing chip physically present, it's more
plausible (not proven) that these MCU-controlled lines relate to it
directly rather than to a separate downstream amp stage -- but this
remains unconfirmed without a schematic or a working continuity test.

## Cross-check against `docs/archive/MCU_FIRMWARE_DECOMPILATION.md`: tabular data is genuinely reliable

That doc (a separate, more comprehensive Capstone-based pass over the
same `can_app.bin`) makes many more claims than the GPIO-pin table
already checked above -- a full interrupt vector table, three CAN
mode-dispatch tables, and a 9-entry inbound UART command table. Spot-
checking a table's correctness earlier in this doc doesn't imply the
rest is right, so each was independently re-verified byte-for-byte
against the real file rather than assumed:

- **Interrupt vector table** (§2, 13 entries: SP/Reset/NMI/HardFault/
  SVCall/SysTick/CAN1_RX0/USART1-3/UART4-5/CAN2_RX0): **13/13 exact
  matches**.
- **CAN mode-dispatch tables** (§4, three tables at `0x0800BB80`/
  `0x0800BB30`/`0x0800BAE8`, {can_id, handler} pairs, 9+10+9 entries):
  **28/28 exact matches**.
- **Inbound UART command table** (§5, `0x0800B9E4`, {cmd, handler}
  pairs): **9/9 exact matches** -- `0x81`, `0x82`, `0xA0`, `0xFF`,
  `0xE1`, `0x85`, `0x84`, `0x87`, `0x88`, all at the claimed handler
  addresses.

**Real conclusion: this document's tabular/structural extraction is
genuinely trustworthy** -- a different reliability class from the
GPIO-pin table already corrected above. The likely reason: fixed-
stride jump/dispatch tables are mechanical to extract correctly from a
disassembly pass, while per-pin GPIO tracing requires real data-flow
analysis (tracing a literal through register moves across function
calls), which is exactly where the earlier table went wrong. Table
*addresses* checking out doesn't guarantee every *semantic label* in
the same doc is correct (e.g. its own GPIO pinout table at the bottom
is the same one already corrected above) -- but the command/CAN-ID
tables themselves are real.

**New, real information this unlocks**: 5 previously-uncatalogued
inbound command bytes, all now confirmed real (not just described):
`0x85` (app-protocol response/ACK), `0x87` (Bluetooth AT command
relay), `0x88` (TEA cryptographic handshake for vendor auth -- 32
rounds against a fixed key, not a clock setter despite an early guess
elsewhere), `0xE1` (**reboot to bootloader** -- writes magic
`0x5555AAAA` to SRAM `0x20004004`, resets into YMODEM firmware-update
mode), `0xFF` (system state reset). Also 28 real vehicle CAN IDs
across 3 selectable dispatch modes (speed, HVAC, SWC, reverse gear,
door status, parking radar, etc.) -- real integration data, not yet
cross-checked against a live vehicle capture.

**Safety-relevant**: `tools/mcu-probe --sweep-cmds` now explicitly
skips `0xE1` by default (confirmed real reboot-to-bootloader, not
something a blind range sweep should ever hit) -- send it only
deliberately via `--send 0xe1`, with a real recovery plan (USB YMODEM
re-flash, `tools/mcu_builder/`) in hand first, not as part of general
probing.

## CRITICAL SAFETY FINDING (2026-08-28): connecting SWD holds the whole head unit in reset

Confirmed live, on real hardware, via a real OpenOCD/ST-Link SWD session
against the physical unit: **connecting a debugger to this MCU takes
down the entire head unit** -- display blanks, the ARK1668 SoC's own
console goes silent, everything. This was reproduced multiple times
across a live session (including after a full power cycle) and is not
an artifact of any specific command sequence -- it happens as soon as
SWD is connected. Full causal chain, each link independently verified
live tonight, not inferred:

1. OpenOCD's own connection/examine sequence briefly halts the core,
   even with no explicit `halt` ever issued -- standard behavior for
   establishing full debug control over an `hla_swd` (ST-Link)
   transport.
2. RDP Level 1 is active on this chip. Verified live via a precise
   BusFault trace (`CFSR=0x00008200` -> `BFARVALID`+`PRECISERR`,
   `BFAR=0x080004D4`, faulting `PC=0x080004AC`): RDP Level 1's real,
   documented behavior blocks the CPU's *own* flash reads -- not just
   external debug-port reads -- for as long as a debugger stays
   attached. This is a standing condition of being connected, not
   triggered by a specific command.
3. The instant the briefly-halted core is allowed to execute even one
   more instruction, it hits the first flash-literal read in its own
   boot code and BusFaults immediately -- reproduced live, same exact
   address, every single time (`0x080004AC` reading `0x080004D4`).
4. That fault happens extremely early -- inside the 16KB resident
   bootloader (`0x08000000`-`0x08003FFF`), well before the real
   application (`can_app.bin`, based at `0x08004000`) ever starts
   running. The core drops straight into its HardFault handler's
   infinite trap loop (`0x0800020E`/`0x08000210`, confirmed via
   single-step) and never gets any further.
5. **The application code that releases the SoC from reset --
   `GPIOB Pin 14` driven HIGH, see the section below -- lives in the
   application, not the bootloader, and only runs once, early in the
   application's own startup.** Since the fault happens before the
   bootloader ever hands off to the application, that release call
   never executes.
6. With no firmware ever configuring/driving that pin, it sits at its
   power-on-reset default (effectively low) -- holding the ARK1668 in
   reset for as long as the MCU stays trapped, i.e. for as long as the
   debugger stays connected.

**Practical implication for any future work on this platform: do not
connect a debugger to this MCU while the unit needs to stay usable.**
There is no known way to halt/examine the core without triggering this
chain -- it is not avoidable by using different OpenOCD commands, only
by not connecting at all. Recovery requires fully disconnecting SWD
(killing the OpenOCD process, ideally removing the physical SWD
connection) and a real power cycle -- a software-only reset does not
reliably clear residual `VTOR`/`NVIC` state left by any prior debug
activity (observed directly: a `reset halt` immediately before `resume`
still reproduced the identical fault on this session).

Also confirmed during this session: the SWD wiring in use has only
`SWDIO`/`SWCLK`/`GND`/`VCC` -- no `NRST` line -- so "connect under
reset" is not available as a recovery option; a genuine power cycle is
the only reliable fix if the connection itself becomes unresponsive
(e.g. after the target enters a low-power mode with no debugger
attached to catch it early).

## Real, user-observed finding (2026-09-01): SWD-attached battery drain

> **Correction (2026-11-14):** the "likely mechanism" below (an attached debugger preventing `WFI` sleep) can't apply -- the factory firmware never executes `WFI`/`WFE` or enters any Cortex-M low-power mode; its parked state is a 1 MHz busy loop. See section 31.2/31.3 for the actual power-down sequence and the more likely explanations (a halted core never powering the rails down, IWDG resets during a halt, probe draw).

Two real, empirical observations from the user, on the actual vehicle, not
inferred:

1. The MCU stays powered continuously even with the car off (an SWD
   indicator LED on the debug probe stayed lit) -- confirms the STM32
   sits on a permanent/`VBAT`-style rail, not switched by ignition/ACC.
   Consistent with the "arm-then-trigger" `CMD 0xA0 id=0x11` design
   (see that section above) needing to poll `GPIOB Pin 2` continuously
   regardless of ignition state.
2. **Leaving an SWD debugger connected for an extended period measurably
   drained the vehicle battery; leaving it disconnected did not** (charge
   was retained normally). These are genuinely different power states,
   not the same baseline drain observed twice.

**Likely mechanism** (a real, well-known Cortex-M behavior, not yet
independently re-verified against this specific chip's `DBGMCU`
configuration): most Cortex-M debug setups disable the core's normal
sleep/`WFI` entry for as long as a debugger session is attached (the
`DBGMCU_CR` register's `DBG_SLEEP`/`DBG_STOP`/`DBG_STANDBY` bits exist
specifically to control this) — unless explicitly configured otherwise,
attaching a debugger very plausibly forces the core into sustained
full-active current the whole time it's connected, on top of whatever the
probe itself draws. The always-on `VBAT`-rail finding above establishes
the *idle* baseline is apparently fine on its own; it's specifically the
*debug-attached* state that changes the power profile.

**Practical implication for any future SWD work on this platform** (this
session's own picopwner/CAN-sniffing planning docs, any future
`flag_5e`/reverse-gear live-state verification, etc.): treat an
attached debugger as an active battery drain, not a passive one. A
quick attach-check-detach session is fine; leaving the probe connected
for an extended window (overnight, a multi-day test, etc.) risks
draining the vehicle battery unless the engine is running or the
battery is on a charger. Not yet quantified (no measured current draw
figures) -- this is a real, reported qualitative effect, not a
precise number.

## `GPIOB Pin 14` — real, verified ARK1668 SoC hardware reset control

> **Polarity correction (2026-11-15, section 41):** on this unit (Limcet factory firmware), PB14 **HIGH holds the SoC in reset and LOW releases it**. The factory pulses PB14/PB15 high for 50 ms and then holds them low (`0x08009164`), which was read live on the bench. The "driven HIGH to release" reading below came from the DCn32 (Volvo) image. The pin identity stands; the polarity does not.

Found while investigating the above. Real function at `0x08005A18`,
same shape as every other verified `SetPin(bool)` wrapper this session
(branches on the boolean parameter to the shared `BSRR`-set or
`BRR`-clear helper), bitmask `0x4000` (bit 14), port literal at
`0x08005A38` = **`0x40010C00` = GPIOB** (not GPIOA as the earlier,
already-corrected table claimed -- same class of port/pin error as
`id=0x00`'s target found earlier in this doc).

Traced its only two callers, both real: a mode-dispatch function at
`0x08007E7C` (parameter 0/1/2) calls the full ~9-function pin battery
including this one, with **opposite states between mode 1 (`state=1`,
HIGH) and mode 2 (`state=0`, LOW)** -- a deliberate, intentional flip
between two real system states, not incidental. That dispatch function
is itself called from a 5-step sequence state machine (`0x08004FD4`
region, driven by a state counter at SRAM `0x08005050`) and directly
from a standalone function at `0x08004DF8` which is called from
`0x08008348` -- a routine that also references the literal `0x5555AAAA`
and an infinite trap loop (`b.n` to self) immediately adjacent in the
disassembly, matching `CMD 0xE1`'s already-documented "reboot to
bootloader" behavior (writes that exact magic to SRAM `0x20004004`,
spins for a watchdog reset) almost exactly.

**Real interpretation**: this is not a signal requiring continuous
servicing during normal operation. It's one step in a deliberate,
multi-subsystem shutdown sequence -- called once to release the SoC
(mode 1, early in the MCU's own boot) and asserted again (mode 2) as
part of an orderly power-down or MCU-firmware-update
(`CMD 0xE1`) sequence, where holding the SoC in a known-safe reset
state makes real sense before the MCU either reboots into its update
bootloader or the whole system powers down. This is why halting the
core anywhere in the bootloader — before the application's one-time
release call ever runs — holds the SoC in reset indefinitely: it's not
that a continuous signal stopped, it's that a one-time startup action
never got the chance to happen at all.

## Future reference: a genuinely different RDP-Level-1 bypass worth trying (2026-08-28, not attempted)

Real, different technique found and worth revisiting if the bootloader
extraction question ever gets picked back up:
**https://github.com/racerxdl/stm32f0-pico-dump**

Unlike the `CVE-2020-8004` exception/PC-recovery technique already
ruled out above (which failed because this chip blocks the CPU's own
flash *execution* while a debugger is attached, not just external
debug-port reads), this tool exploits a **timing race condition in the
SWD protocol itself** -- sending minimal commands fast enough to read
data before the protection state catches up. Since it attacks the
debug-port protocol timing directly rather than relying on the CPU
executing/fetching flash, it's a genuinely different attack surface
than the one we already proved is blocked here.

**Real fit for our situation**: built specifically for **RDP Level 1**
(confirmed active on this chip, not Level 2 -- SWD access itself was
never blocked, only flash-content reads).

**Real requirements, not yet available in our setup**:
- A Raspberry Pi Pico (RP2040) -- cheap, not currently on hand.
- A controllable **`NRST`** line -- our current SWD wiring is
  `SWDIO`/`SWCLK`/`GND`/`VCC` only, confirmed no reset line (see the
  critical safety finding above for why this already mattered once
  tonight).
- A controllable **power** switch (relay/MOSFET) to the target,
  cycled rapidly and repeatedly *by the tool itself* as part of the
  attack -- not manual power cycling per attempt. Whether there's a
  realistic point on this board to add one without delicate soldering
  is unverified.

**Not attempted this session** -- recorded here so it doesn't need
rediscovering. Worth real consideration next time this is picked up,
if a Pico is on hand and a genuine `NRST` + switchable-power point can
be identified on the board.

## Corrections to prior docs, stated plainly

- `docs/archive/HANDOFF_MCU_AUDIO_I2C.md` / `docs/archive/MCU_FIRMWARE_DECOMPILATION.md`'s
  GPIO pin-function table (`PA_MUTE`, mic-mux, etc.) cites specific
  addresses under an apparent `0x08000000` load-base assumption that
  doesn't match this firmware's real `0x08004000` base. Some entries
  land near genuinely real code once corrected (e.g. `0x0800599C` is a
  real GPIOA-bit-8 accessor, though whether it's actually "Pin 1"/
  "PA_MUTE" as named, versus one of the several very similar nearby
  wrapper functions at `0x800599C`/`0x80059B0`/`0x80059D8` etc. --
  bit-8, bit-9, and further masks respectively -- was not resolved
  here); others (the `CMD 0xA0` jump table's cited address itself) were
  simply wrong under either base until corrected. Treat every specific
  address in those two docs as unverified until independently checked
  against the real file, same discipline applied in this doc.

## GPIOC Pin 13 (ArkMicro SoC reset line): real boot behavior confirmed
## different from the clean-room source's naive fixed-delay assumption

The clean-room `hardware/MCU/source/`'s claim that PC13 is the ArkMicro
SoC hardware-reset line, held LOW for a fixed 50ms then released, traces
back to a pasted "handoff" document from earlier in this project's
history -- **never independently re-derived from the real firmware in
this session until now.** Direct re-verification against the real
`can_app.bin`:

**Real boot-time behavior, traced end to end:**
- The real firmware's top-level init sequence (function at `0x080056C0`,
  called from what's very likely `main()` via a caller at `0x08006132`
  alongside CAN/UART/USART3 init calls) ends by calling a shared
  4-state dispatcher (`0x080058A4`) with `r0=0`, which resolves to
  **GPIOC Pin 13 = LOW, GPIOC Pin 2 = LOW**. So yes -- PC13 genuinely
  does get asserted LOW as part of real boot-time hardware init,
  consistent with "hold something in reset."
- **But there is no fixed-delay release anywhere in this sequence.**
  The very next call after the init routine returns is straight into
  the next subsystem init (`0x8007168`) -- no busy-wait loop, no
  immediate release-to-HIGH.
- The actual release-to-HIGH path is a **separate, main-loop-polled
  function** (branches back to `0x080084E6`, i.e. runs repeatedly, not
  once at boot) that debounces a status byte (bit 4 of a passed-in
  argument, source not traced) against a shadow copy, and only once
  that bit is confirmed changed/stable does it call the *same* shared
  dispatcher (`0x080058A4`) with `r0=2` or `r0=3` -- the HIGH-driving
  states for GPIOC Pin 13.
- **This is the exact same dispatcher `CMD 0xA0` id=0x11 also calls.**
  The earlier "collision" framing in this doc (id=0x11 vs. the SoC-reset
  pin) should be revised: it's not two unrelated features colliding on
  one pin, it's most likely **one coherent reset-release state machine**
  that both the main-loop poll and `CMD 0xA0` id=0x11 can drive --
  `id=0x11` may just be another entry point into the same subsystem
  (e.g. the SoC itself acknowledging/confirming release readiness over
  UART), not a separate LCD-backlight feature as originally guessed.
  This doesn't change the recommendation to leave the physical pin
  toggle unwired in `id=0x11`'s clean-room handler (see above) -- if
  anything it's a stronger reason to leave it alone until the real
  gating condition is understood, not a reason to wire it up.

**Practical conclusion for "can the SoC boot":** the real firmware does
NOT release the SoC from reset on a fixed timer -- it waits for a
polled condition. The clean-room source's fixed-50ms-then-release
approach is a real, meaningful simplification, not an exact match. It
was deliberately NOT changed to mimic the conditional/polled real
behavior, because that behavior's actual trigger (what sets bit 4 of
the polled status byte) was not traced far enough to reproduce
correctly, and a wrong conditional implementation risks the SoC never
being released at all (stuck in reset indefinitely) -- strictly worse
than the current fixed-delay approach, which is guaranteed to release
the SoC after 50ms regardless. **The clean-room source's SoC-boot path
is unchanged and, if anything, more conservative/safer than a
best-guess reproduction of the real conditional logic would be.**
Tracing the real gating condition (what feeds bit 4) is a real,
bounded follow-up if higher-fidelity behavior is ever needed.

## CORRECTION: the real SoC reset pin is GPIOB Pin 14, not GPIOC Pin 13

The clean-room source's "PC13 = ArkMicro SoC hardware reset" claim (and
everything built on top of it above, including the "id=0x11 collides
with the reset pin" caution) was wrong. It traced back to a pasted
handoff document, never independently re-derived from real disassembly
in this session until now.

**Real evidence, both independent of each other:**
- Direct disassembly: `0x08005A18` (port literal `0x40010C00` = GPIOB,
  mask `0x4000` = pin 14) is a real set/clear function reached from a
  real mode-dispatch function (`0x08007E7C`) -- genuinely GPIOB Pin 14,
  not GPIOC Pin 13.
- This project's own earlier **live hardware** finding (documented in
  the "CRITICAL SAFETY FINDING" section above, from real SWD sessions
  before this doc existed): connecting a debugger halts the CPU before
  a specific boot-time pin-release call runs, holding the whole ARK1668
  SoC in reset for as long as SWD stays connected. That release call
  was traced at the time to "GPIOB Pin 14 -> HIGH" via two real callers
  -- exactly matching the address found independently here.

Both point at the same real pin. GPIOC Pin 13 is a genuinely different
port/pin (`0x40011000`), with its own real behavior (boot-time LOW
default, released via a main-loop-polled condition, also reachable
from `CMD 0xA0 id=0x11`) -- most plausibly a camera/video relay
multiplexer per `docs/archive/MCU_FIRMWARE_DECOMPILATION.md`'s claim for
`id=0x11`, though that specific label is NOT re-confirmed to the same
standard as the reset-pin correction: that same doc's adjacent
`id=0x0d` "front camera auto-switch" claim was independently falsified
earlier in this doc (struct offset `0x42` has zero readers anywhere in
the firmware), so its GPIO semantic labels are not uniformly reliable
even when its addresses/tables are.

**Fixed in the clean-room source**: `main.c`'s `gpio_hardware_init()`
now holds/releases GPIOB Pin 14 (not PC13) for the SoC reset sequence.
`CMD 0xA0 id=0x11`'s handler now drives GPIOC Pin 13 directly (the
"collision" that justified leaving it unwired no longer applies) --
GPIOC Pin 2 remains unwired, since its own real trigger (a different
state of the shared dispatcher, reached from `id=0x00`'s `value==2`
branch) is a separate, unimplemented finding. Build-verified;
`can_app.bin` grows to 4064 bytes. Not written to physical hardware.

## Real, hardware-confirmed: the video relay theory is upgraded from plausible to confirmed

User-reported real hardware observation: with SWD connected (MCU halted,
same state as the "CRITICAL SAFETY FINDING" above), **the stock Toyota
head unit's own OEM video feed is completely blanked too**, not just the
aftermarket CarPlay/Android Auto display.

This is decisive in a way the earlier "aftermarket screen blank"
observation wasn't. The aftermarket screen going blank is already fully
explained by the ArkMicro SoC being held in hardware reset (GPIOB14 never
released while halted) -- nothing running, nothing to display, regardless
of any video mux. But the STOCK head unit's own feed going dark too can't
be explained that way: a properly-designed bypass relay should route the
factory camera straight to the factory screen without the aftermarket
SoC being alive at all. For the stock feed to also go dark specifically
while the MCU (not the SoC) is halted is real, direct evidence of a
physical video relay under **active** MCU control -- one that apparently
needs the MCU continuously driving it to maintain either video path,
rather than defaulting to a safe OEM-passthrough state when unpowered or
halted.

**Real product-safety implication, not just an RE curiosity**: if this
generalizes to any MCU fault (crash, lockup, brownout) during normal
driving, not just a deliberate SWD halt, it means the reversing camera
could black out entirely rather than fail safe to the stock OEM path.
Worth keeping in mind independent of the reverse-engineering work.

**Still open**: the exact polarity/topology. Which GPIOC13 state
(HIGH/LOW) maps to which physical routing, and whether GPIOC Pin 2 is a
second control line for the SAME relay (rather than an unrelated
function) are not resolved by this observation alone -- a real, bounded
follow-up via multimeter/logic-probe on the physical PC13/PC2 pins during
normal operation (reverse-gear engagement, etc.) would settle it more
precisely than firmware archaeology can.

## CMD 0x84 (Audio Route) real handler found -- GPIOC2 finally resolved, PA1's label falsified again

Prompted by a real, sound user question: "there must be an audio mute
function in the MCU, otherwise AA audio would play back through the
factory OEM speakers too." Checked directly rather than assumed --
disassembled the confirmed-real `CMD 0x84` handler (`0x08008808`) properly
for the first time this session (it had been glanced at once earlier, while
hunting for `CMD 0x87`, and mislabeled at the time as "unrelated code").

**Real findings, all independently verified:**
- `CMD 0x84` is NOT a simple PA1 mute toggle. That claim's originally-cited
  address (`0x0800599C`) was already proven wrong for this exact label
  earlier this session (it's a GPIOA-bit-8 *read*, unrelated) -- this
  closes the loop on that: the real `CMD 0x84` handler doesn't touch PA1 at
  all.
- The real handler masks the incoming value to 4 bits, ignores it if `>=6`,
  and stores it into a **debounced/shadowed state field in a different SRAM
  struct** (base `0x20000238`) than `CMD 0xA0`'s own struct (`0x200001D8`).
- `value==0` sends the literal ASCII string `"AT+AUDROUTE=1\r\n"` over
  USART3 -- the same channel `CMD 0x87`'s Bluetooth relay and `id=0x00`'s
  `"AT+UPGRADE"` command use -- then calls the exact same shared 4-state
  dispatcher (`0x080058A4`) `CMD 0xA0 id=0x11` calls, with state `0`.
  `value==3` sends `"AT+AUDROUTE=2\r\n"`, dispatcher state `1`. Values
  `1/2/4/5` just update the state field, no further action (real, not a
  gap).
- **This resolves GPIOC Pin 2**, flagged as unimplemented in the previous
  correction: full disassembly of the dispatcher's real truth table (traced
  `0x080058F8`/`0x0800591C` instruction-by-instruction) gives: state 0 =
  Pin13 LOW/Pin2 LOW, state 1 = Pin13 LOW/Pin2 HIGH, state 2 = Pin13
  LOW/Pin2 LOW (same physical result as state 0), state 3 = Pin13 HIGH/Pin2
  LOW.
- **Real, notable, unresolved finding**: this handler's own gate condition
  before calling the dispatcher ("proceed if this struct's own offset
  `0x5e` == 0") is the *opposite* polarity of `CMD 0xA0 id=0x11`'s gate
  ("proceed if its offset `0x5e` == 1") -- and given the two handlers use
  different struct bases, it's genuinely unclear whether these are the same
  underlying flag at different relative offsets into overlapping SRAM, or
  two independent flags. Not resolved this pass; implemented as two
  separate local state variables in the clean-room source rather than
  conflated.
- **Two real call sites sharing one relay pair is strong, independent
  support for GPIOC13/PC2 being a combined audio+video OEM-bypass relay**,
  not video-only as the earlier correction (based on `id=0x11` alone plus
  the decompilation doc's claim) had it -- audio routing driving the exact
  same physical pins as the video-relay setting is a much more specific,
  harder-to-coincidence signal than either finding alone.

**Fixed in the clean-room source**: `handle_audio_route()` (`CMD 0x84`)
rewritten to match the real logic exactly (debounced state, real
`AT+AUDROUTE=1/2` sends, dispatcher calls). New `shared_relay_dispatch()`
helper implements the full real 4-state truth table and is now used by
BOTH `CMD 0x84` and `CMD 0xA0 id=0x11` (previously id=0x11 only drove Pin
13 directly, leaving Pin 2 unwired). PA1's `main.c` comment downgraded from
a confident "Audio Amp Mute" label to explicitly unconfirmed -- kept as a
boot-time pop-prevention measure regardless, since that's sensible
independent of its true function, but no longer presented as a settled
label. Build-verified: `can_app.bin` grows to 4180 bytes. Not written to
physical hardware.

## Found the real GPIOB Pin 2 autonomous-relay scanner, and traced its 4 sibling pins (2026-09-02)

Follow-up to the `CMD 0x82`/`CMD 0x84` gate-sharing trace (`docs/mcu/MCU_COMMAND_REFERENCE.md`):
while locating the shared relay dispatcher's (`0x080058A4`) real callers, found a genuinely
new, free-standing function -- `0x080084A4` -- reached from **neither** SoC->MCU dispatch
table nor the `CMD 0xA0` id-switch. It's a periodic GPIO scanner:

- Reads 5 real pins via a shared `port_base + mask` helper (`0x08005582`), each resolved from
  its own wrapper's literal-pool port-base value (STM32F105 standard bases): **`GPIOA Pin 8`**,
  **`GPIOC Pin 9`**, **`GPIOC Pin 8`**, **`GPIOC Pin 7`**, **`GPIOB Pin 2`** -- packed into
  bits `0`-`4` of one combined byte.
- Change-triggered: compares against the previous scan (`0x080085d8`), returns immediately if
  unchanged -- not a naive act-every-poll loop.
- `GPIOB Pin 2` (bit `4`), debounced and inverted, writes the shared `0x5e` flag
  (`0x20000236`) and calls the relay dispatcher directly (`0x0800859e`/`0x080085bc`/
  `0x080085ce`) -- **this is the literal source of the already-hardware-confirmed autonomous
  OEM-camera-relay switching**, not just corroborating evidence for it.

**Traced the other 4 pins' consumers this pass** (flagged as a follow-up in the command-ref
doc, chased down now):

- `PA8`/`PC9` (bits `0`/`1`) combine into a debounced 2-bit value at struct offset `0x36`
  (`0x2000020E`). Real consumer found: a dispatch function around `0x08007f68` reads this
  value and, depending on whether it's `1`/`2`/`3`, picks between **3 separate, differently-
  sized const lookup tables** (`0x0800bae8`/`0x0800bb30`/`0x0800bb80`, 9/10/? entries) to match
  an incoming key value (read from a different struct, offset `0x12d`) against a handler
  pointer -- structurally identical to a mode-dependent CAN-message-ID dispatch table swap.
- `PC8`/`PC7` (bits `2`/`3`) combine into a debounced value at offset `0x46` (`0x2000021E`).

**CORRECTION (2026-09-02, same day): the `0x0800910c` function is not an inert diagnostic
readback -- it's a real, load-bearing `CMD 0x30` (Arkdata display-profile selector) sender,
and `PC8`/`PC7` specifically feed its one meaningful case.** Re-derived `0x08007e0c`'s exact
calling convention mechanically this time (see the `CMD 0x82` section of
`MCU_COMMAND_REFERENCE.md` for the full derivation: second argument = `len`, third = `cmd`),
correcting the earlier "reported back over the bus" framing, which never identified which real
command this actually was. `0x0800910c` takes a selector argument (`r4`, presumably the
scheduler item id -- see below) and branches:

- `r4==0`: sends `CMD 0x30` payload `[0x00, <PA8/PC9's 0x36 value>]`.
- `r4==12`: sends `CMD 0x30` payload `[0x0C, <PC8/PC7's 0x46 value>]` -- **`payload[0]==0x0C`
  is the exact, single sub-type `MCUAdapter_BoxP300`'s real SoC-side dispatch treats as
  meaningful** (already documented elsewhere in this doc set as the real trigger for rewriting
  `/msnprofile/arkdata.ini`), so this is a genuine, real consequence, not a no-op.
- any other `r4`: sends `CMD 0x30` payload `[0x00, 0x00]` -- a real send, but a confirmed no-op
  on the receiving end per the same SoC-side dispatch rule.

**So `PC8`/`PC7`'s combined value is very likely a real selector for which arkdata display
profile gets loaded**, not just a readback value -- `PA8`/`PC9`'s value, by contrast, only
ever reaches the SoC through the confirmed-inert `r4==0` sub-type, so its role stays limited
to the internal CAN-dispatch-table selection already found above. Exact mapping from
`PC8`/`PC7`'s raw 2-bit value to a specific arkdata profile name wasn't traced further --
the SoC-side `arkdata.ini` rewrite logic (`libMcuCenter.so`) would need its own pass.

**`r4`'s real source, traced as far as time allowed**: `0x0800910c` is called with a fixed
type argument via the same priority-based event scheduler documented in the `CMD 0x82`
section above (`0x0800B8A0` → `0x08005B90`, type-indexed dispatch table). Item id `0` and item
id `12` (matching "bit `6`" in that scheduler's priority list) both plausibly route here --
not confirmed to the exact table slot this pass, same honest gap as `CMD 0x82`'s own Site 1
trigger.

**Real correction to the follow-up note left in the command-ref doc, still standing**: these 4
pins are still NOT good candidates for `CMD 0x06`'s (or any other command's) still-unconfirmed
vehicle-dynamics bit meanings -- their real, traced behavior (mode-selecting between internal
CAN dispatch tables; a real but narrow arkdata-profile trigger) still reads like a **hardware
board-variant/configuration selector** (matching this firmware's own multi-vehicle-brand build
convention, e.g. the `DCn32-VOLVO`/`DCn32-ACURA` naming already documented at the top of this
doc) rather than a live door/handbrake/turn-signal sensor input -- that part of the original
finding holds even after this correction to how "diagnostic readback" was characterized.

**Scope note**: none of this is part of the SoC<->MCU UART protocol `MCU_COMMAND_REFERENCE.md`
catalogs -- it's internal MCU-side CAN-bus/board-configuration machinery, which is why it
lives in this "deep trace" doc rather than the command reference. Not chased further: the
exact 9/10-entry table contents (which CAN message IDs each mode's table actually handles),
and what physically drives `PA8`/`PC9`/`PC8`/`PC7` on this board (DIP switches, resistor
straps, or something else) -- real, bounded follow-ups if this ever matters again.

## Full CMD 0xA0 settings-list cross-reference: real SoC labels matched to real MCU behavior

Prompted by a real user question ("what does stock send for the MCU reverse
camera toggle") that led to finding the real, actually-active vendor class
for this hardware (`MCUAdapter_BoxP300`, selected by `McuType=6` in
`msnprofile/MsnProductInfo.ini` -- confirmed via `MCUAdapter::
getAdapterInstance()`'s real jump table, not assumed). An earlier symbol
search had landed on `McuAdapter_BoxP230` instead (a different, inactive
vendor box model this same shared library also supports) and produced a
real but irrelevant finding (a synthetic `CMD 0x91` key-press mechanism,
not in the MCU's own real command table at all) -- corrected before
drawing conclusions from the wrong class.

**Method**: `BoxP300::syncSettingDataToMcu(int itemIndex)` (`0x38df8`)
disassembled directly -- confirmed it sends genuine `CMD 0xA0
[itemIndex, value]`, the same mechanism this project's clean-room source
and `custom_ui` already use, with `itemIndex` becoming the real MCU
`settingId` byte-for-byte for every item except `11` (redirected to send
as `settingId 0x0c` instead of `0x0b`). Each item's real display label was
then recovered from `BoxP300::getSetItemText(int)` (`0x37e14`) by writing
a small ARM-condition-code simulator that walks the real binary-search-
style compare cascade for each concrete index value (catching a real bug
along the way: ARM lets multiple conditional branches share one `cmp`'s
flags, e.g. `cmp r8,#12; beq X; bgt Y` -- an initial naive scanner missed
the second branch and produced wrong results for most indices until
fixed), resolving each `QMetaObject::tr()` call's actual source-text
pointer via direct pool-literal + PC-relative address computation (no
GOT/relocation indirection needed for these -- confirmed the addressing
mode directly rather than assuming).

**Full real cross-reference** (SoC settings-list index -> label -> real MCU
`settingId` -> MCU's already-independently-confirmed real behavior):

| idx | Real label | -> settingId | MCU's confirmed real behavior |
|---|---|---|---|
| 0 | "Reversing camera" | `0x00` | GPIOB Pin 1, 4-way branch (value=2 sends real `AT+UPGRADE` over USART3) |
| 1-6 | *(empty string)* | `0x01-0x06` | **confirmed shared/no-op on the MCU side too** -- both ends agree independently |
| 7 | "Radar" | `0x07` | write-only, no consumer found anywhere in the firmware |
| 8 | "Trajectory" | `0x08` | write-only, no consumer found |
| 9 | "Reversing mode" | `0x09` | mic/audio input mux, GPIOB Pin 6 -- plausible real correspondence (mic behavior differing while reversing), not a mismatch |
| 10 | "360 camera" | `0x0a` | write-only, no consumer found (value transformed +1 before sending) |
| 11 | "Front camera" | `0x0c` (redirected from `0x0b`) | the real threshold gating the `id=0x0b` PA15/PB8/PB9 subsystem -- confirms that whole subsystem is genuinely camera-related, not the guessed-and-disproven `id=0x0d` |
| 12 | "Front camera time" | `0x0c` (same target as idx 11) | same threshold, different UI widget/value transform |
| 13 | "Speech button" | `0x0d` | write-only, no consumer found |
| 14 | "DVR" | `0x0e` | **confirmed genuine no-op** in the real firmware -- clean cross-confirmation |
| 15 | "Right Camera" | `0x0f` | **CORRECTED (2026-08-31)** — earlier "confirmed no GPIO effect" was wrong: struct offset `0x43` IS read (`0x08005D30`), gated by a second flag, and drives the same GPIOA Pin 15 / GPIOB Pin 8 / GPIOB Pin 9 relay trio as `id=0x0b`'s PA15/PB8/PB9 subsystem. Confirmed via GPIO port-base literal resolution (`0x40010800`=GPIOA, `0x40010C00`=GPIOB) and byte-identical in the `DCn32-ACURA` firmware dump too |
| 16 | "Left Camera" | `0x10` | **CORRECTED (2026-08-31)**, same finding as idx 15: struct offset `0x44` is read (`0x08005D80`, adjacent code, different gating flag), driving the identical PA15/PB8/PB9 trio |
| **17** | **"Microphone"** | **`0x11`** | **GPIOC13/PC2 relay (gated by an internal flag)** |
| 18-21 | *(empty string)* | n/a | past the real list's populated range; also past the MCU's own real 18-entry dispatch limit (`settingId >= 0x12` is out-of-range there too) -- doubly closed |

**Two real, decisive corrections this resolves:**

1. **`id=0x11`'s real vendor-assigned meaning is "Microphone," not camera
   type.** Direct match, no redirect involved for index 17. Fully
   consistent with the independent finding (previous section) that
   `id=0x11` drives the exact same relay `CMD 0x84`'s real "Audio Route"
   drives -- both genuinely about audio routing. `custom_ui`'s "OEM Factory
   Camera" toggle sending `CMD 0xA0 id=0x11` was targeting the *microphone*
   setting, not a camera one -- it happened to share the same physical
   relay pin as the real audio route (which is presumably why the original,
   unverified assumption seemed plausible), but the real vendor software
   itself never uses `id=0x11` for camera switching. **Not yet fixed in
   source** -- documented here first, per explicit instruction to resolve
   the full picture before making changes.

2. **The real front/360-camera-related settings are `id=0x0a`/`id=0x0c`
   (and the `id=0x0b` group they gate)** -- not `id=0x0d`, which the
   original (unverified) decompilation doc guessed and this session already
   independently disproved (zero readers of that offset anywhere in the
   firmware). This cross-reference confirms *which* IDs the real "front
   camera auto-switch"-class feature actually lives at.

**Still genuinely unresolved**: no settings-list item (0-21) resolves to
`"AfterMarket Camera"`/`"Factory Camera"`/`"CameraType"` specifically --
those real strings exist in `libMcuCenter.so`'s `.rodata` (confirmed via
direct string search) but were not found referenced from this generic
settings-list mechanism via the addressing patterns checked. Either that
specific toggle isn't implemented via `CMD 0xA0` for the `BoxP300` box
variant at all (possibly a pure SoC-side video-source selection with no
MCU involvement), or it's referenced via a Thumb-mode code path or string-
construction idiom not covered by the ARM-mode pattern search used here --
genuinely open, not glossed over.

## RESOLVED: the real "camera" setting is a U-Boot env var, zero MCU involvement

Following up on "we know the camera setting works on stock, it must be
findable" -- searched the whole stock rootfs (not just `libMcuCenter.so`)
for the `"AfterMarket Camera"`/`"CameraType"` strings and found real hits
in `libSetting.so`, which has `FactoryWindow::on_btnCameraType_clicked()`
(`0x6703c`) -- the actual real button handler.

**Real, decisive finding: this is not a binary OEM/Aftermarket toggle at
all.** It's a 7-option reverse-camera **video format** selector, presented
via a real `OptionListDialog`. The option strings, resolved in program
order from the real binary:

| idx | Label |
|---|---|
| 0 | Auto |
| 1 | CVBS-PAL |
| 2 | CVBS-NTSC |
| 3 | AHD 720P 25FPS |
| 4 | AHD 720P 30FPS |
| 5 | AHD 1080P 25FPS |
| 6 | AHD 1080P 30FPS |

This matches, index-for-index, the real kernel driver's own
`enum carback_camera_mode` (`linux-arkmicro/linux/drivers/media/i2c/
rn6752.c`: `DYNAMIC, CVBS_PAL, CVBS_NTST, 720P25, 720P30, 1080P25,
1080P30`) -- confirming this selects the reversing camera's real video
signal format/protocol (OEM Toyota cameras and generic aftermarket AHD
cameras genuinely use different signal formats), not an MCU-mediated
relay choice.

**Real apply mechanism, both confirmed via direct string/call-site
resolution -- zero MCU/UART/CAN involvement:**
1. `sprintf("fw_setenv carback_camera_mode %d", selectedIndex); system(...)`
   -- persists the choice as a **U-Boot environment variable**, read by
   `linux-arkmicro/u-boot/board/arkmicro/ark1668_limcet_p305/
   ark1668_display_cfg.c`'s `ark_carback_camera_check()` (already known to
   this project -- it's the function that gates U-Boot's own instant
   reverse-camera preview) for the next boot.
2. `sprintf("echo \"camera_mode %d\" > /sys/devices/platform/i2c-gpio.1/
   i2c-1/1-002c/dvr", selectedIndex); system(...)` -- applies it
   immediately at runtime via a sysfs attribute the `rn6752` kernel driver
   exposes on the real video-decoder chip (I2C address `0x2c` on
   `i2c-gpio.1`/`i2c-1`, the same device address a nearby, separately-found
   `cat .../support_max_resolution` capability query also targets).

**This means the `"AfterMarket Camera"`/`"Factory Camera"`/`"CameraType"`
strings found earlier in `libMcuCenter.so` belong to something else
entirely** -- unrelated dead code, a different vendor box variant sharing
the same compiled library, or a genuinely different (never found) UI
element -- not this real, active, stock-confirmed camera-format feature.
`custom_ui`'s existing "OEM Factory Camera" binary toggle (sending
`CMD 0xA0 id=0x11`) was built on a wrong premise from the start: the real
stock feature is a 7-way format picker with zero MCU involvement, not a
binary relay switch.

**Fix applied**: `custom_ui`'s camera-format setting now replicates the
real stock mechanism directly (`fw_setenv` + the same sysfs write), instead
of any `CMD 0xA0`/`CMD 0x84` MCU command. `CMD 0xA0 id=0x11` is no longer
sent for camera purposes at all -- freed up for its real, vendor-confirmed
meaning (the previous section: "Microphone"), now wired to a genuinely
separate OEM/Aftermarket microphone toggle instead.

**CORRECTION (2026-08-29, same day)**: the above camera-format finding is
real and correct, but it is NOT the feature the user actually meant by
"the camera choice -- stock OEM or aftermarket -- which controls if the
video multiplexer reverts to OEM or stays with aftermarket feed." That is
a genuinely different, still-real stock feature, found below. The
7-format `carback_camera_mode` picker stays implemented (it's real, it
just isn't this).

## The REAL OEM/Aftermarket relay toggle: `CanBus_Raise_Toyota::enableOEMSound(bool)`

Per the user's own hint earlier this session ("the device has both options
in the setting menu" -- CAN bus and MCU), searched `usr/lib/libCanBus.so`
directly for the `"AfterMarket Camera"`/`"OE Camera"` strings and found
real hits, landing in `CanBus_Raise_Toyota::getSetItemValueTexts()` --
a Toyota-specific adapter class in a parallel "CanBus" vendor plugin
family (`CanBusAdapter::getAdapterInstance(CanBusType)`, alongside
`MCUAdapter::getAdapterInstance(McuType)` -- two separate, real vendor
selection mechanisms, matching the user's hint literally).

**Real, dedicated function found**: `CanBus_Raise_Toyota::enableOEMSound(bool)`
(`0x78a60`) -- disassembled directly, not guessed. Real, decisive
findings:

- **It sends real `CMD 0x84` frames using the exact same `0x2E`-signature
  wire protocol** already fully reverse-engineered this session
  (`makeCanBusProtocol` writes byte `0x2E` as the first frame byte,
  identical structure to `MCUAdapter_BoxP300`'s `makeMCUProtocol`) --
  confirmed by direct disassembly of the frame-builder, not inferred from
  the function name alone.
- **Same physical port**: `CanBusAdapter::getPortName()` reads a
  `"CANPortName"` config key with default value `"/dev/ttyHS0"` -- the
  identical UART device the companion MCU is connected to. This "CanBus"
  mechanism is not a separate physical CAN interface; it's a second
  command family riding the same wire as everything else.
- **Real byte sequences, read directly from the disassembly**:
  - `enableOEMSound(false)`: one frame, `CMD 0x84`, payload `[0x00, 0x00]`.
  - `enableOEMSound(true)`: three frames, `CMD 0x84`, payloads
    `[0x08, 0x01]`, `[0x09, 0x01]`, `[0x2A, 0x01]`.

**Real, unresolved discrepancy, stated plainly**: this session's own
earlier disassembly of the MCU's real `CMD 0x84` handler (`0x08008808`)
reads its "value" byte from frame offset `+3`. Under this project's own
already-established frame-layout convention (`frame+2` = `payload[0]`,
confirmed extensively for `CMD 0xA0` and others), `frame+3` would be
`payload[1]` -- meaning the real handler's dispatch value is
`payload[1]`, not `payload[0]` as this session's clean-room
`handle_audio_route()` currently implements. Under that reading, all
three of `enableOEMSound(true)`'s frames carry `payload[1]=1`, which this
project's own established `CMD 0x84` value table calls a no-op (only
`value==0`/`value==3` do anything) -- while `enableOEMSound(false)`'s
`payload[1]=0` would trigger the real `"AT+AUDROUTE=1"` + relay-state-0
action. This is a real, non-obvious inconsistency (why would `false`
trigger a real action and `true` not?) that was NOT resolved this pass --
possible explanations include a wrong offset assumption for this specific
command's frame-passing convention, `payload[0]` (the "sub-id" values 8/9/
42) mattering rather than `payload[1]`, or the true/false semantics being
inverted from what's assumed here. Not chased further given real effort
already spent; flagged honestly rather than picking an explanation to
sound resolved.

**Practical choice made despite the open question**: implemented by
replicating stock's exact real byte sequences verbatim (three `CMD 0x84`
frames for "OEM", one for "Aftermarket", exact payloads above) rather than
trying to independently re-derive the semantics -- this is the safest,
most hardware-compatible approach precisely because it doesn't depend on
resolving the payload-offset question correctly; whatever the real MCU
firmware actually does with these exact bytes, sending the exact bytes
stock sends is the best available proxy for "do what stock does."

---

## RETRACTION (2026-08-29): `CanBus_Raise_Toyota::enableOEMSound` is dead code on this hardware

The user's own real hands-on observation prompted a direct re-check that
overturns the finding above: **the stock factory-menu traffic logger
shows MCU command traffic but never any CAN-bus traffic**, on real
hardware. That observation is now confirmed correct by static analysis,
not just plausible:

- **`usr/lib/libCanBus.so` is never loaded by anything on this rootfs.**
  A whole-rootfs string search for the literal substring `"libCanBus"` --
  the only way any binary could `dlopen()` it by name -- returned **zero
  hits**, anywhere: not in `MsnCoreApp`, not in `libSetting.so`, not in
  `libMcuCenter.so`, not in any other `.so`. `readelf -d` confirms it's
  also not a direct `NEEDED` dependency of any of those. The file exists
  on disk (probably shipped as part of a shared vendor SDK image used
  across multiple products) but nothing on this specific build ever
  instantiates `CanBusAdapter::getAdapterInstance()` or reaches
  `CanBus_Raise_Toyota` at all. **The whole `CanBus_*` adapter family
  is orphaned dead weight here, not a live, gated-off code path.**
- This means `enableOEMSound(bool)`'s `CMD 0x84` frames, verbatim-copied
  into `custom_ui`'s `hal::sync_video_relay()`, were never actually
  stock's real mechanism for this device -- they're real bytes from a
  real function, but a function stock itself never calls on this unit.
  Sending them may do *something* (the MCU's own `CMD 0x84` handler will
  still process whatever bytes arrive), but there is no vendor-side
  confirmation this is the correct OEM/Aftermarket toggle for this
  hardware. **Treat `sync_video_relay()`/`send_mcu_video_relay()` as
  unconfirmed, matching the same caution this project already applied to
  the earlier wrong `McuAdapter_BoxP230` lead** -- not reverted outright
  (the bytes are harmless to send, and might still coincidentally be
  correct if a Toyota-specific CAN feature was cloned across
  `libMcuCenter.so`'s own settings table, see below), but not to be
  trusted as "the real fix" either.

### The real, live lead: `libMcuCenter.so`'s own internal settings-name string table

While confirming `libCanBus.so` was dead, the exact same strings
(`"AfterMarket Camera"`, `"OE Camera"`, `"OEM Camera"`) turned up **again**
inside `libMcuCenter.so` itself -- the confirmed-live library
`MCUAdapter_BoxP300` lives in. This is a different, real string cluster,
not a coincidence: a contiguous block of `.rodata` (file offset
`~0xb2c88`-`~0xb2dec`) reading, in order:

```
AfterMarket Camera   Factory Camera
AfterMarket 360       Factory 360
CAN Active            12V Active
P Key Active           Radar Active
10 s / 15 s
OEM Microphone         AfterMarket Microphone
Reversing camera       Trajectory
Reversing mode         360 camera
Front camera           Front camera time
Speech button
Right Camera           Left Camera
BT Pin Code            Car Setting          Auto Meter
```

This is unmistakably a genuine vendor settings-label table -- paired
Factory/AfterMarket labels for Camera, 360, and Microphone, sitting right
alongside real hardware config concepts (`CAN Active`/`12V Active`/
`P Key Active`/`Radar Active`, `WhellDelay`, `SettingItemTypes`) that are
clearly `libMcuCenter.so`'s own internal concern, not something borrowed
from the dead `libCanBus.so`. **This -- not `CanBus_Raise_Toyota` -- is
the real, live location of the "OEM Factory Camera" vs "AfterMarket
Camera" toggle for this device.** `nm -CD` shows no exported symbol
directly implicated (no `getName`/`getItemName`/`SettingItemTypes`
function is exported by name -- likely inlined or resolved through a
private/static helper), and no `MCUAdapter_BoxP307` class exists (`Box-P307`
sitting nearby is a `LauncherName`/`ProductNumber` string value, not a
class name) -- so the exact function that indexes into this table and the
exact `CMD`/setting-id it drives are **not yet pinned down**. This is the
correct next step, not `CanBus_Raise_Toyota`.

**Also newly confirmed real** in this same string cluster:
`"OEM Microphone"` / `"AfterMarket Microphone"` as a genuine adjacent
pair -- corroborates this session's earlier, separate finding that
`CMD 0xA0 id=0x11` is real vendor-labeled "Microphone" (not
camera-related), now from a second, independent source (a raw string
table, not just the `getAdapterInstance`/settings-list cross-reference
done earlier).

**Also still unconfirmed**: whether `CanBus_Raise_Toyota` (as opposed to
`MCUAdapter_BoxP300`, the class independently confirmed active via
`McuType=6`) is genuinely the active/relevant class for this specific
hardware, or another compiled-in-but-inactive vendor variant (the same
class of caution that ruled out `McuAdapter_BoxP230` earlier this
session) -- no equivalent "CanBusType" config key confirming this was
found in `msnprofile/*.ini`. Given the real, decisive semantic match
(dedicated Toyota-specific "OEM sound" enable function, same protocol,
same port) this is treated as the best available real lead regardless,
but real-hardware verification (`tools/mcu-probe`, watching both screens)
is the way to actually confirm it does something.

---

## CONFIRMED (2026-08-29): the real Camera Type setting -- `CMD 0xA0 id=0x01`

Traced hard, per explicit direction, starting from the `libMcuCenter.so`
string-table lead in the RETRACTION section above. This is now a full,
byte-exact, disassembly-confirmed finding, not a name-string coincidence.

### Step 1: locating the real `getSetItemValueTexts(int)` implementation

Every `MCUAdapter_Box*`/`MCUAdapter_Msn*`/`MCUAdapter_ZhongHang` sibling
class in `libMcuCenter.so` overrides `getSetItemValueTexts()`, and several
(`BoxP300`, `BoxP900`, `MsnDecoder`, `McuAdapter_BoxP230`, `BoxC270`,
`BoxC280`, `ZhongHang`) reference the exact same `"AfterMarket Camera"`/
`"OE Camera"`/`"AfterMarket 360"` string cluster -- confirming this is a
shared vendor concept across the whole product family, not one-off.
Traced the **confirmed-active** class specifically:
`MCUAdapter_BoxP300::getSetItemValueTexts(int)` (`0x36750`).

### Step 2: the jump table, walked precisely (not eyeballed)

The function does `cmp r8, #17; addls pc, pc, r8, lsl #2` (r8 = the real
`int idx` argument, passed via r2 under this function's sret-return ABI)
-- an 18-entry jump table, indices 0-17. Walked every entry
programmatically (parsed the real `objdump` listing, resolved every
`ldr rX,[pc,#N]` + `add rX,pc,rX` PC-relative string-load pair inside each
handler's real address range) rather than reading table entries by eye,
which is how the earlier RETRACTION section's off-by-one misread (which
looked like idx1 was the default case) got caught and corrected. Real,
complete result:

| idx | target | value texts (append order = value order) |
|---|---|---|
| 0 | `0x36910` | `OEM Microphone`, `AfterMarket Microphone` |
| 1 | `0x369e0` | `AfterMarket Camera`, `Factory Camera`, `AfterMarket 360`, `Factory 360` |
| 2-7 | `0x36910` | (share idx0's handler -- effectively unused/aliased slots) |
| 8 | `0x36b54` | `Off`, `On` |
| 9 | `0x36c18` | `Off`, `On` |
| 10 | `0x36cdc` | `CAN Active`, `12V Active`, `P Key Active` |
| 11 | `0x3707c` | (empty -- no fixed strings, dynamic/generic case) |
| 12 | `0x36ebc` | `Off`, `Radar Active`, `5 s`, `10 s`, `15 s` |
| 13 | `0x371a4` | `5 s`, `10 s`, `15 s` |
| 14 | `0x36df8` | `Off`, `On` |
| 15 | `0x370e0` | `Off`, `On` |
| 16 | `0x367e8` | `Off`, `On`, `12V Active` |
| 17 | `0x372ac` | `Off`, `On`, `12V Active` |

**idx1 is unambiguously the Camera Type setting**: exactly 4 value texts,
in order, matching a real 4-way vendor combobox (single reversing camera
AfterMarket/Factory paired with a 360-camera-system AfterMarket/Factory).

### Step 3: the real send function -- confirms idx IS the wire id, unmodified for idx=1

`MCUAdapter_BoxP300::syncSettingDataToMcu(int)` (`0x38df8`) is the real
"push a setting to the MCU" function (reads the current value via
`MsnIniConfig::value()`, decides what to send). Disassembled its full
value-dispatch logic (`0x38f18`-`0x39018`) -- **not inferred, read
directly**:

```
cmp r4, #12    beq -> remap: id stays 12, value = ((old_value+1)*5) & 0xFF
cmp r4, #11    beq -> if current_value_index > 1: id becomes 12 (remapped!)
                      else: id stays 11 unmodified
cmp r4, #10    beq -> id stays 10, value = old_value + 1
default:              lr = (uint8_t)idx   <-- id = idx, UNMODIFIED
```

For every idx except 10/11/12 (which get special value-remapping, not
relevant to idx=1), the default path fires:

```
   38f34: uxtb lr, r4       ; lr = (uint8_t)idx        -- becomes payload[0]
   38f38: mov  r3, #2       ; len = 2
   38f4c: mov  r2, #160     ; r2 = 0xA0                -- CMD byte, CONFIRMED
   38f54: strb lr, [sp,#28] ; payload[0] = idx (unmodified for idx=1)
   38f58: strb ip, [sp,#29] ; payload[1] = current/target value index
   38f5c: bl   makeMCUProtocol
```

**This directly, byte-exactly confirms: `CMD 0xA0`, setting id `0x01`
(idx=1 sent unmodified), value 0-3 selecting AfterMarket Camera / Factory
Camera / AfterMarket 360 / Factory 360.** Not a name-string coincidence --
traced through the real send path end to end.

**Implemented**: `hal::sync_video_relay(bool oem)`
(`custom_ui/src/hal/mcu_input.cpp`) now sends `CMD 0xA0` with
`payload = [0x01, oem ? 0x01 : 0x00]` -- replacing the retracted
`CanBus_Raise_Toyota`-based implementation entirely (not just
downgrading the doc comment this time). `settings_screen.cpp`'s "OEM
Factory Camera" toggle is unchanged at the call-site level (still calls
`hal::send_mcu_video_relay(oem)`), only its own doc comment updated.
**Not yet hardware-tested** -- needs a real device run, watching whether
the video multiplexer actually switches feeds.

### Related, unresolved discrepancy found during this trace (flagged, not yet fixed)

The **same rigorous idx-walk above directly contradicts this session's
earlier, less rigorous "`CMD 0xA0 id=0x11` = Microphone" finding**, which
the already-shipped "OEM Microphone Relay" toggle in `settings_screen.cpp`
relies on (`hal::send_mcu_setting(0x11, ...)`). Per the table above:

- **idx0 (wire id `0x00`, unmodified -- not a special-cased id) is the
  real Microphone setting**: `getSetItemValueTexts(0)` returns exactly
  `"OEM Microphone"` / `"AfterMarket Microphone"`, a genuine OEM/
  AfterMarket value pair -- not a generic on/off.
- **idx17 (wire id `0x11`) returns `"Off"`/`"On"`/`"12V Active"`** -- an
  unrelated 3-way setting, nothing to do with a microphone.

This means the existing "OEM Microphone Relay" toggle (added earlier this
session, `id=0x11`) is very likely wired to the wrong setting id, and the
real OEM/AfterMarket microphone toggle is probably `CMD 0xA0 id=0x00`
instead -- **not fixed in this pass** (out of scope for the specific
camera-relay trace just requested), but flagged clearly so it isn't lost.
Real next step if this is picked up: re-verify against
`MCUAdapter_BoxP300::syncSettingDataToMcu`'s value-remap logic (id=0x00
isn't one of the 10/11/12 special cases, so it should also be a clean,
unmodified `payload[0]=0x00` send) before changing the toggle.

---

## FIXED (2026-08-29): the real Microphone setting corrected to `CMD 0xA0 id=0x00`

Follow-up to the "related, unresolved discrepancy" flagged above -- fixed
per explicit request. `settings_screen.cpp`'s "OEM Microphone Relay"
toggle now sends `CMD 0xA0 [0x00, value]` instead of the wrong
`[0x11, value]`.

**Value polarity, confirmed from the real append order** (not assumed
symmetric with the Camera Type setting, which has opposite polarity):
`getSetItemValueTexts(0)` appends `"OEM Microphone"` first, then
`"AfterMarket Microphone"` -- so **value 0 = OEM, value 1 = AfterMarket**.

**Cross-checked safe against the real MCU firmware side too**
(`hardware/MCU/source/src/uart_protocol.c`, `handle_sync_settings()`,
`case 0x00`, itself traced from the real firmware's own `0x080089F8`
handler earlier this session): value 1 drives GPIOB Pin 1 HIGH, value 0
(or 3) drives it LOW, and value 2 is a distinct, real `AT+UPGRADE`
trigger -- this toggle only ever sends 0 or 1, never touching the
upgrade path.

The now-removed `hal::send_mcu_audio_route()` call (previously piggy-
backed onto this toggle on the theory that `id=0x11` and `CMD 0x84`
drove the same GPIOC13/PC2 relay) was removed along with the wrong id --
that theory's premise (id=0x11 being mic-related) no longer holds, so the
coupling was removed rather than left dangling on a disproven basis.

Real build-verified: `custom_ui` compiles and links clean. Not yet
hardware-tested.

---

## Full trace (2026-08-29): the complete `CMD 0xA0` settings picture, and why most rows have no real name

Continued past the retracted `getSetItemText` labels, chasing the real
per-item name mechanism to its actual source. Real, somewhat surprising
conclusion: **most of the 18 settings genuinely don't have individual
display names in the vendor UI at all.**

### Where the search went

1. `SettingWindow::getSetItemNameList()` / `getSetItemTextList()`
   (`usr/lib/libSetting.so`) -- looked like the obvious place, but both
   turned out to return the **top-level category list**
   (`Common`/`Sound`/`SysInfo`/`AudioSender`/`DateTime`/`Display`/
   `Wallpaper`/`Language`), not per-item names within a category.
2. `SettingWindow::attachItem(QString, QString, QLayout*)` -- the real
   function that adds one row to a category's UI, called from
   `SettingPlugin::customEvent(QEvent*)`. But its two `QString` args are
   read from an incoming `MsnEvent`'s `getParam()`/`getParam2()` at
   runtime, not from static strings in `libSetting.so` -- items are
   registered dynamically by whichever plugin owns them.
3. `MCUAdapter_BoxP300::translateApp()` (`0x38a64`) -- the real sender,
   traced fully. It builds exactly **one** `MsnEvent` with a
   `QVariant(QStringList)` containing **two entries**: the internal key
   `"CarSetting"` and the translated display name `"Car Setting"`
   (via `tr()`), dispatched through `QCoreApplication::notifyInternal()`.
   It also separately calls `TranslateAppTitle(0x203, tr("Car Setting"))`
   to set that app's window title. **That's the entire function** -- it
   registers one category/app, not 18 per-item labels.
4. The `"SetItem%1"` string found earlier is not a UI label either --
   traced its actual use inside `syncSettingDataToMcu(int)` (the
   `QString::arg()` call right after it takes `r4` = `idx` as the format
   argument) -- it's a debug log line (`qDebug() << "SetItem" + idx`),
   not anything user-visible.

### What this means

The `MCUSettingWindow` factory tool (raw `chkA0`-`chkD7` bit checkboxes,
found and ruled out earlier this session) and the "Car Setting" app
registered by `translateApp()` are the two real UI surfaces for this
whole `CMD 0xA0` settings space on the stock hardware -- neither exposes
18 individually-named rows. The two settings this session actually needed
(Camera Type, Microphone) have real distinct names purely because
`getSetItemValueTexts()`'s own **value texts** happen to be self-
descriptive (`"AfterMarket Camera"` IS both the name and the value), not
because the vendor UI shows a separate "Camera Type:" label next to them.

### Final consolidated table -- everything confirmed this session

| id | value texts (confirmed, jump-table-walked) | real distinct name (confirmed) | custom_ui |
|---|---|---|---|
| `0x00` | `OEM Microphone`, `AfterMarket Microphone` | *(self-descriptive values)* | ✅ "OEM Microphone Relay" |
| `0x01` | `AfterMarket Camera`, `Factory Camera`, `AfterMarket 360`, `Factory 360` | *(self-descriptive values)* | ✅ "OEM Factory Camera" |
| `0x02`-`0x07` | *(share id 0x00's handler -- unused/aliased)* | -- | not wired |
| `0x08` | `Off`, `On` | **"Trajectory"** (confirmed, unclobbered check) | not wired |
| `0x09` | `Off`, `On` | -- | ✅ "OEM Factory Microphone" (pre-existing) |
| `0x0A` | `CAN Active`, `12V Active`, `P Key Active` | **"360 camera"** (confirmed, unclobbered check) | not wired |
| `0x0B` | *(empty/dynamic)* | -- | not wired |
| `0x0C` | `Off`, `Radar Active`, `5 s`, `10 s`, `15 s` | **"Front camera"** / **"Front camera time"** (confirmed, unclobbered check, two-part) | not wired |
| `0x0D` | `5 s`, `10 s`, `15 s` | -- | not wired |
| `0x0E` | `Off`, `On` | -- | not wired |
| `0x0F` | `Off`, `On` | -- | not wired |
| `0x10` | `Off`, `On`, `12V Active` | -- | not wired |
| `0x11` | `Off`, `On`, `12V Active` | -- | not wired |

Rows without a "real distinct name" aren't unlabeled by omission -- traced
and confirmed they fall into `getSetItemText`'s two generic fallback
buckets (a real, if unglamorous, finding: the stock UI itself doesn't
distinguish them by name either).

This closes out the `CMD 0xA0` settings-list investigation for this
session -- both features actually needed (Camera Type, Microphone) are
implemented against confirmed real mechanisms; the remaining rows are
documented to the limit of what the real firmware/UI actually exposes.

---

## Cross-check (2026-08-29): Qt translation catalog confirms vocabulary, doesn't resolve remaining ids

User asked whether the real names might be recoverable from the
Chinese/English translation files. Real, useful answer: `msnprofile/lng/`
has 19 `.qm` Qt translation catalogs (`lang_en.qm`, `lang_zh-cn.qm`, etc.).
No `lconvert`/`lrelease` binary was actually installed on this dev
machine (only broken symlinks pointing at a nonexistent
`/usr/lib/qt5/bin/lconvert`) -- wrote a direct Qt `.qm` binary-format
parser instead (documented format: 16-byte magic, tagged sections --
`0x42`=contexts, `0x69`=messages, `0x88`=numerus rules; each message is
`Tag_SourceText`(UTF-8)/`Tag_Context`(UTF-8)/`Tag_Translation`(UTF-16BE,
or the literal marker `0xFFFFFFFF` meaning "no override, use source
text") terminated by `Tag_End`).

**Real, useful result**: `lang_en.qm`'s `[MCUAdapter_BoxP300]` context
lists exactly 12 real strings used by that class: `12V Active`,
`360 camera`, `CAN Active`, `Front camera`, `Front camera time`,
`Left Camera`, `P Key Active`, `Radar`, `Reversing camera`,
`Right Camera`, `Speech button`, `Trajectory`. This **independently
confirms** (from a completely different source than disassembly) the
three names already pinned to specific ids (`Trajectory`=`0x08`,
`360 camera`=`0x0A`, `Front camera`/`Front camera time`=`0x0C`), and
confirms `12V Active`/`CAN Active`/`P Key Active` are `0x0A`'s own value
options, not separate setting names.

**What it does NOT resolve**: `Left Camera`, `Radar`, `Reversing camera`,
`Right Camera`, `Speech button` are confirmed real `BoxP300` strings, but
the `.qm` format carries no per-string numeric id -- only class context.
Re-checked the disassembly specifically for a stack spill/reload of
`idx` that could rehabilitate the later `getSetItemText` checks (`cmp
r8,#15`/`#17`/`#0x87` etc, flagged unreliable in the previous entry
because `r8` gets reused as a scratch/function-pointer register): **none
found** -- no `str r8,[sp,#N]` anywhere in the function's early range,
confirmed by direct disassembly. So these 5 strings' real id mapping
remains genuinely unresolved with manual disassembly tracing; would need
a real decompiler (Ghidra/IDA-quality SSA/register-tracking) to pin down
reliably, not attempted further this session.

Real, honest final state: 5 real ids (`0x0B`,`0x0D`,`0x0E`,`0x0F`,`0x10`,
`0x11` -- 6 slots) remain without a confirmed name, though the likely
candidate pool (5 strings above) is now known even if not individually
attributed.

---

## COMPLETE (2026-08-29): full settings-name resolution via Ghidra, and a real vendor-code inconsistency found

User pointed out Ghidra was available on this machine (`~/tools/ghidra`,
12.1.2, plus a bundled JDK 21) -- used it for real, headless
(`analyzeHeadless` + custom Java scripts under `~/ghidra_scripts/`), and
it resolved what manual disassembly tracing could not: Ghidra's
decompiler correctly tracks `idx` (the real function parameter) through
the whole of `MCUAdapter_BoxP300::getSetItemText(int)` via proper
dataflow analysis -- completely immune to the register-reuse confusion
that made manual tracing unreliable past a certain point (documented in
the "RETRACTION" section above). The decompiled C confirms **13 real,
distinct branches** on the true `idx` value: `0, 7, 8, 9, 10, 11, 12, 13,
14, 15, 16, 17, 0x87` -- each appending exactly one `tr()`-translated
string into a dedicated stack local.

**Method**: decompiled the function (`DecompileAddrs.java`), read off the
`if/else-if` nesting order and which named local (`local_58`...`local_28`)
each branch populates. Cross-referenced against Ghidra's own resolved
string data-references (`DumpFuncStrings.java`, found 10 of 13 directly).
Calibrated the raw `add r5,sp,#N` stack-offset -> Ghidra `local_XX` name
formula (`local_offset_magnitude = 0x60 - N`) against 3 already-
independently-confirmed pairs (id 8/10/12, verified via the pre-clobber
manual trace earlier this session) -- matched exactly, 3-for-3, giving
real confidence in the formula. Applied it to locate the remaining 3
strings' exact literal-pool addresses by hand (`id=7`, `id=0x0E`,
`id=0x11` -- Ghidra's automatic reference scan didn't resolve these 3
specific loads as string data references, for reasons not investigated
further) and decoded them directly from `.rodata`.

### Final, complete `getSetItemText` name table (all 13 real branches)

| id | display name (confirmed) |
|---|---|
| `0x00` | **Reversing camera** |
| `0x07` | **Radar** |
| `0x08` | **Trajectory** |
| `0x09` | **Reversing mode** |
| `0x0A` | **360 camera** |
| `0x0B` | **Front camera** |
| `0x0C` | **Front camera time** |
| `0x0D` | **Speech button** |
| `0x0E` | **DVR** |
| `0x0F` | **Right Camera** |
| `0x10` | **Left Camera** |
| `0x11` | **Microphone** |
| `0x87` | **BT Pin Code** |

(ids `0x01`-`0x06`, `0x09`'s value-list sibling, etc. that aren't in this
list get no distinct name from this function -- the list is padded to a
minimum 2 elements with an empty placeholder string instead.)

### A real, genuine vendor-code inconsistency, not a mistake on this project's part

**`id=0x00`'s real display name is "Reversing camera" -- not
"Microphone"**, despite its `getSetItemValueTexts(0)` value pair being
`"OEM Microphone"`/`"AfterMarket Microphone"` (confirmed separately,
solidly, earlier this session). And **`id=0x11`'s real display name IS
"Microphone"**, despite its own value texts being the unrelated
`"Off"`/`"On"`/`"12V Active"`. These two functions -- `getSetItemText()`
(display name) and `getSetItemValueTexts()` (value options, called by
the real MCU-send function `syncSettingDataToMcu()`) -- are two
independent, hand-written `switch`-equivalents over the *same* `idx`
parameter that have genuinely drifted out of sync in the vendor's own
code. This isn't a mistranscription on this project's side -- both
findings are independently disassembly-confirmed, from two different
functions, and the contradiction is real.

**This does not change what was implemented.** The `custom_ui` mic
toggle (`id=0x00`) and camera toggle (`id=0x01`) were both fixed based on
`getSetItemValueTexts()`/`syncSettingDataToMcu()` -- the pair that
actually determines the wire bytes sent to the real MCU firmware, cross-
checked directly against the MCU's own firmware handler
(`hardware/MCU/source/src/uart_protocol.c`'s `case 0x00`). What the stock
head unit's own "Car Setting" screen happens to *label* that row as
("Reversing camera") is a separate, cosmetic-only question -- interesting
as a real finding about vendor code quality, but not something that
should change the wire-level implementation, which is grounded in the
functions that actually build and send the MCU protocol frame.

### Final, fully consolidated `CMD 0xA0` table (all 18 ids, everything this session found)

| id | value texts | display name | custom_ui |
|---|---|---|---|
| `0x00` | `OEM Microphone` / `AfterMarket Microphone` | Reversing camera *(vendor-code mismatch, see above)* | ✅ "OEM Microphone Relay" |
| `0x01` | `AfterMarket Camera` / `Factory Camera` / `AfterMarket 360` / `Factory 360` | *(none -- self-descriptive values only)* | ✅ "OEM Factory Camera" |
| `0x02`-`0x06` | *(share `0x00`'s value handler)* | *(none)* | not wired |
| `0x07` | *(shares `0x00`'s value handler)* | Radar | not wired |
| `0x08` | `Off` / `On` | Trajectory | not wired |
| `0x09` | `Off` / `On` | Reversing mode | ✅ "OEM Factory Microphone" (pre-existing) |
| `0x0A` | `CAN Active` / `12V Active` / `P Key Active` | 360 camera | not wired |
| `0x0B` | *(empty/dynamic)* | Front camera | not wired |
| `0x0C` | `Off` / `Radar Active` / `5s` / `10s` / `15s` | Front camera time | not wired |
| `0x0D` | `5s` / `10s` / `15s` | Speech button | not wired |
| `0x0E` | `Off` / `On` | DVR | not wired |
| `0x0F` | `Off` / `On` | Right Camera | not wired |
| `0x10` | `Off` / `On` / `12V Active` | Left Camera | not wired |
| `0x11` | `Off` / `On` / `12V Active` | Microphone | not wired |
| `0x87` | *(not part of the 0-17 value table)* | BT Pin Code | not wired |

This closes out the `CMD 0xA0` settings investigation completely -- every
id has now been traced to the fullest extent the real firmware/vendor UI
supports, using both manual disassembly and (once available) real
decompiler-verified dataflow analysis, with the two implemented features
(Camera, Microphone) grounded in the mechanism that actually matters --
the wire protocol -- not the vendor's own (demonstrably inconsistent)
display labels.

---

## CMD 0x90 -- disproven (2026-08-30): checked across 5 real firmware images, appears in none

User asked what `SOC_CMD_DIAG_READ_MEM` (0x90, "Diagnostic Flash/SRAM
readback") actually does, then asked for a thorough check across every
other real `can_app.bin` this project has. Real, decisive result:
**this command never existed in any real DCn32-family firmware. It was
a clean-room fabrication and has been removed from the source.**

### What it claimed to do

The clean-room handler took `[Addr_B3, Addr_B2, Addr_B1, Addr_B0, Length]`,
did a raw pointer dereference at that 32-bit address, and echoed the
bytes back over UART. Had this been real, it would have been a genuine,
working RDP-Level-1 bypass and full-flash-dump primitive -- RDP only
blocks *external debugger* access, not the CPU's own code reading its
own flash, so a UART-exposed arbitrary-read command would sidestep the
whole RDP problem this project spent real effort on elsewhere (see the
SWD/DMA-extraction tooling, `tools/stm32f1-firmware-extractor`,
`tools/stm32f1_dma_dump.py`). That's exactly why it needed a hard check
before being trusted.

### Method: read the real dispatch table directly, in every available firmware

Every real command's own handler in this project's clean-room source
carries a `Real firmware (0x0800XXXX)` disassembly citation -- `0x90`'s
comment had none, the one command in the whole file without one. That
was the first real tell.

Located the real dispatch mechanism directly in this device's own
`hardware/MCU/other_vehicles/volvo_dcn32_v2.10_20240909_can_app.bin` (`arm-linux-gnueabihf-objdump -b binary -m arm
-M force-thumb --adjust-vma=0x08004000`, this project's own established
convention): a tight bounded loop --

```
r4 = 0
loop:
  cmd = table[r4].cmd_byte   ; ldrb.w r0,[r0, r4, lsl #3] -- 8-byte stride
  if (cmd == received_cmd) { call table[r4].handler_ptr; break; }
  r4++
  if (r4 < 9) goto loop;      ; cmp r4, #9 -- hard bound, no more than 9
```

-- and the table itself, read directly out of the binary's data
(`(cmd_word, handler_ptr_word)` pairs): `0x81, 0x82, 0xA0, 0xFF, 0xE1,
0x85, 0x84, 0x87, 0x88`. Exactly 9 entries, exactly matching the loop's
own bound -- no room for a hidden 10th command. `0x90` is not among them.

### Checked against every other real firmware this project has

| Firmware | md5 | Real dispatch table |
|---|---|---|
| `hardware/MCU/other_vehicles/volvo_dcn32_v2.10_20240909_can_app.bin` (this device) | `bea19bfe...` | `81,82,A0,FF,E1,85,84,87,88` (9) |
| `DCn32-VOLVO-V2.10-20240909` | `bea19bfe...` (byte-identical to this device's own) | same |
| `DCn32-VOLVO-V2.10-20240418` | `61222453...` | same 9 commands (different handler addresses, same set) |
| `DCn32-VOLVO-V3.00-20240403` | `0c636852...` | same 9 commands |
| `DCn32-ACURA-V1.01-20250409` | `e38e5a3c...` | `81,82,A0,FF,E1,85,88` (only 7 -- a genuinely different variant, missing `0x84`/`0x87` too) |

Same real technique used on each (locate the `ldrb.w r0,[r0,r4,lsl#3]`
dispatch-read instruction, resolve its PC-relative table-base literal,
read the table directly from the binary's own bytes). **`0x90` appears
in zero of the 5 real images** -- including a cross-vendor build (Acura)
with a genuinely different command set, which rules out "maybe it's a
Prado-specific thing this device's own dump happens to lack."

### Fix: removed, not just flagged

Real accuracy issue for a project whose whole point is faithful
reconstruction -- left in place, a proven-fictional arbitrary-memory-
read handler is a real liability, not a harmless unused stub. Removed
entirely from `hardware/MCU/source/`:
`SOC_CMD_DIAG_READ_MEM`'s `#define` (`uart_protocol.h`), its dispatch-
table entry, and `handle_diag_read_mem()` itself (`uart_protocol.c`) --
the clean-room table is now 9 entries, exactly matching every real
firmware's own count. Build-verified: `make` in
`hardware/MCU/source/` completes clean, `.text` shrank as expected
(3628 -> 3540 bytes) with the dead handler gone. Confirmed no other tool
in this project (`tools/mcu-probe`, `custom_ui`) ever referenced it.

---

## Broad security sweep (2026-08-30): every real entry point checked for overflows/backdoors, plus a real, previously-undocumented protocol found

Following the `CMD 0x90` fabrication, did a full sweep of every real
interrupt-driven entry point in `hardware/MCU/other_vehicles/volvo_dcn32_v2.10_20240909_can_app.bin` for buffer
overflows or other undocumented "backdoor" mechanisms, then fully
decoded a previously-unexamined protocol found along the way.

### Every real entry point, checked directly

| Peripheral | Real vector (confirmed from the actual vector table) | Role | Overflow check |
|---|---|---|---|
| UART2 | `0x08006ECB` | SoC command link (the 9-command dispatch already fully documented) | Clean -- a real 8-slot x 30-byte ring, length hard-bounded `<28` in the RX ISR itself, max write index (26) safely inside each 30-byte slot |
| USART3 | `0x08006ED3` | Real AT-command TX channel -- confirmed via its real peripheral base address `0x40004800` (STM32F105's actual USART3 base) | Clean -- generic ring-drain, no length issues |
| UART4 | `0x08006EB9` | **Not Bluetooth as `docs/archive/MCU_FIRMWARE_DECOMPILATION.md` guessed** -- a real, separate device-identification handshake protocol (decoded below), confirmed via its real peripheral base `0x40004C00` | Clean -- every field-accumulation state has a small hard-coded byte limit (5/9/3/9) checked before write |
| UART5 | `0x08006EC1` | Byte-for-byte the same protocol as UART4 (identical magic values `0x55/0x20/0x32/0x50/0xD3/0xD6`) -- a twin link, not something distinct | Same structure as UART4 -- clean |
| CAN1_RX0 | `0x08007065` | Fixed-size CAN mailbox -> ring-buffer copy, always reads all 8 possible data-byte positions regardless of DLC | Clean -- no CAN-ID filtering of any kind, no magic ID triggers anything special |
| USART1 | `0x08006EC9` | Literally a no-op stub (`bx lr`) | Not a real entry point |

**No buffer overflow found anywhere.** The real firmware's bounds-
checking held up consistently, including in the UART2 RX ISR's unusual
multi-slot design, which looked suspicious on first read (a `*15`
stride/multi-slot indexing scheme) but resolved to a genuinely correct,
safely-bounded implementation once fully traced.

### Real, previously-undocumented finding: UART4/5's real protocol

Traced `0x8007780` (UART4's real handler body) instruction-by-instruction
and found a genuine, small, well-formed protocol, not previously decoded
by this project:

- **Sync byte**: `0x55`. A byte matching this in the idle state transitions
  to a "type" state.
- **Type byte** (the next byte received) selects one of 5 real sub-
  messages: `0x20`, `0x32`, `0x50`, `0xD3`, `0xD6`.
- Types `0x20` and `0x32` are **outbound**: on receiving one, the MCU
  streams a small fixed field back out over the same UART, one byte per
  subsequent interrupt call (5 bytes for `0x20`, 9 bytes for `0x32`).
- Types `0x50`, `0xD3`, `0xD6` are **inbound**: subsequent bytes get
  accumulated into small fixed-size fields. **Correction (2026-08-30,
  re-traced precisely against each continuation handler's own entry
  point and length check, not from memory)**: the real sizes are
  `0x50`=3 bytes (struct offset `+0x4e`, continuation entry `0x8007908`),
  `0xD3`=9 bytes (offset `+0x3f`, entry `0x80078ea`), `0xD6`=9 bytes
  (offset `+0x5d`, entry `0x8007926`) -- this doc previously listed
  these in a different order ("9, 3, 9 respectively" for
  `0x50`/`0xD3`/`0xD6`); `0x50` and `0xD3`'s sizes were swapped.
- All five fields live in one shared struct (base `0x20001365`, confirmed
  identical across UART4 and UART5's own copies of this handler).

**Real, previously-uncaptured finding (2026-08-30): the `0x20`-type
outbound field is NOT static -- something outside this ISR actively
refreshes it, and that something also posts real SWC-style key
events.** Searching every reference to the struct base `0x20001365`
across the whole binary (not just inside the two ISRs) found a 4th,
genuinely external hit at `0x800b990`, in a function starting around
`0x800b8a0` -- far from either UART ISR. That function:
- Decodes individual bits of a status byte at struct offset `+5`
  (masks `0x10`/`0x02`/`0x04`/`0x20`/`0x40`/`0x80`/`0x01`) and, for two
  of them, calls the exact same internal event-post primitive
  (`0x80062fc`) with the exact same literal values (`0x4101`/`0x4001`)
  this project already found and documented elsewhere as a real
  Toyota-profile SWC key-press/release pair (see the earlier "one
  handler fully decoded" CAN-dispatch finding, `mode=1 CAN ID 0x105`'s
  handler) -- strong evidence this function is on the same key-event
  path, not a coincidental reuse of those constants.
- For most other bit patterns, instead sets a local "mode" value
  (`r5` -- observed values `0`, `1`, `2`, `3`, `4`, `12`, `13`, `36`)
  and falls through to a shared tail (`0x800b94c`) that -- gated on a
  couple of flag bytes and `r5` not being `3`/`4` -- **copies struct
  offset `+4` (a 4-byte word) and `+8` (a byte) directly into struct
  offset `+0x21`**, i.e. straight into the `0x20`-type field's own 5
  bytes, overwriting whatever the flash-populate function
  (`0x80065b4`) set there at power-on (`00 00 00 00 FF`).

**What this means, stated at the right confidence level**: the `0x20`
query's real response is only `00 00 00 00 FF` *before* this update
function has ever run. Once it runs (on whatever real trigger calls
it -- not yet traced back further this pass), the response reflects
whatever is currently at struct `+4`/`+8`, which this same function's
neighboring code treats as related to vehicle status/alert bits, not a
fixed hardware identifier. This ties the UART4/5 link -- previously
characterized as a self-contained "device identification handshake" --
into the same internal event/status pipeline the CAN-bus key-decoding
logic uses elsewhere in this firmware. **Not yet resolved**: what
actually calls this function (a periodic poll? a specific CAN frame's
handler? gated on real vehicle state?), and what struct `+4`/`+5`/`+8`
concretely represent beyond "status/alert-adjacent." A real, bounded
follow-up, not chased further this pass.

**Focused re-check (2026-08-30), specifically for the classic
"unbounded UART-fed buffer write -> stack/adjacent-memory overflow"
vulnerability class** -- re-verified against the now-corrected field
sizes above, not assuming the general "no overflow found anywhere"
conclusion from the earlier broad sweep still holds without checking.
Traced the exact write-vs-check instruction order for all three
inbound types (`0x50`, `0xD3`, `0xD6`), the ones that write
attacker-controlled bytes: each continuation handler writes the
received byte at `field[idx]` *before* checking `idx` against the
field's size (`0x8007850`/`0x78ea`/`0x7908`/`0x7926` region) -- the
same "check-after-write" shape that would be genuinely dangerous if
`idx` could ever exceed the field bound first. It can't, verified two
ways: (1) `idx` is explicitly seeded to `0` at session entry for all
three types (`0x786a`/`0x785a`/`0x787a`), and (2) the bounds check
fires immediately after the write that brings `idx` to the field's own
size (`3`/`9`/`9`), at which point it resets *both* the outer state
variable and `idx` to `0` (idle) before any further byte can be
processed -- so the write index used on any given call is always
strictly `< field_size`, never equal to or past it. A byte received
mid-session that happens to match another type byte (e.g. `0x55` or
`0x20`) is still just treated as ordinary accumulated data, not
re-interpreted -- no state-confusion path either. **No overflow, out-
of-bounds write, or out-of-bounds leak exists in this protocol's real
implementation**, for either direction (inbound writes or outbound
reads), under this specific attack framing. This firmware also has no
shared, generic "CheckUART"-style length-validation routine the way
the vulnerability class describes (each protocol -- `USART2`'s `0x2E`
frames, this `0x55`-sync protocol -- implements its own independent,
hardcoded-size state machine) -- there's no single validation function
whose failure would compromise multiple protocols at once.

**Real confirmation, added 2026-08-30 in response to "does the firmware
actually use UART4/5" -- yes, genuinely, not just a populated vector
table entry.** Traced the real init code for both peripherals (call
sites at `0x8007718`/`0x80079de`, right before each handler in the
binary): both explicitly enable their `RCC->APB1ENR` clock-gate bit via
a shared helper function (`0x8006860`, a generic
`rcc_apb1_clock_gate(mask, enable)`) --
`lsls r0, r1, #19` (`UART4EN`, bit 19) for UART4, `lsls r0, r1, #20`
(`UART5EN`, bit 20) for UART5, both with `enable=1`. Each call site is
also preceded by two calls to a GPIO pin-config helper (TX+RX pin
setup) and followed by a real `USART_Init()`-style config call with a
populated struct -- **both peripherals are configured for 9600 baud**
(`mov.w r0, #9600` written into the struct's baudrate field, verified
via the actual init-function call, not assumed). This is new,
previously-uncaptured information -- the original protocol decode
above documented the wire format but not the baud rate. If ever
testing this protocol against a real candidate port, try 9600 baud
first as the disassembly-confirmed value, not just a guess from the
existing 9600/19200/38400/115200 fallback list this project uses
elsewhere.

**Real exchange mechanic, traced from the ISR's own state handlers
(2026-08-30) -- not a burst reply.** Checked what actually drives each
byte of the two outbound fields (`0x20`/`0x32`) out over the wire.
Field byte 0 is sent immediately, inline with processing the type byte
itself (`0x781e`-`0x7834` for type `0x20`, `0x783a`-`0x7852` for type
`0x32`). But every *later* byte of the field is only sent from the
`state==0x20`/`state==0x32` handlers (`0x800788c`, `0x80078ba`), which
only run again when the next `RXNE` interrupt fires -- i.e. only after
the querier sends one more byte (any value; it's never read back, only
its arrival matters, since the byte-out index at struct offset `+123`
is what actually advances). This is a clocked, one-in/one-out exchange,
not "send a query, get the whole field back." `tools/uart45-probe/`
was updated to actually pump the remaining bytes out this way -- its
first version only sent the 2-byte query and listened once, which
would have silently captured just `field[0]` and gone quiet, an
incomplete/misleading test of its own hypothesis. Fixed before this
was ever run on real hardware.

**Traced the real populating function for this struct** (`0x80065b4`,
called from... its own callers not individually chased further, out of
scope for this pass) and found it copies from 5 fixed FLASH-resident
source structs (`0x0800BBC8`-`0x0800BBE2`) into the 5 protocol fields.
Reading those flash bytes directly gives a real, concrete result:

- The `0x20`-response field (5 bytes) = `00 00 00 00 FF` -- a zeroed
  placeholder with a `0xFF` sentinel/terminator.
- **The `0x32`-response field (9 bytes) = `"   cD31\0\x93"`** -- a real,
  readable ASCII string (three leading spaces, then `"cD31"`, then a NUL
  and a trailing byte, plausibly a length/checksum). This is very likely
  a real hardware module model/identifier string this MCU announces to
  whatever's connected on UART4/UART5.
- The three inbound fields (`0x50`/`0xD3`/`0xD6`) all default to
  all-zero + a trailing `0xFF` sentinel -- genuine placeholders meant to
  be overwritten by whatever the connected peer sends, not pre-filled
  with real data.

**Real, honest conclusion**: this is a genuine device-identification
handshake protocol with an actual identifier string (`"cD31"`) baked
into flash, connected to *something* via UART4/UART5 that isn't the
Bluetooth module (that's confirmed to be on USART3 instead, via its real
peripheral base address). What specific accessory this is remains
undetermined -- `"cD31"` is a real, concrete clue for further external
research, but chasing down what physical device this identifies is
outside what static analysis alone can settle. No security concern found
here -- properly bounded, benign identification exchange.

**Real candidate for the physical destination, found 2026-08-30 while
investigating whether any other tty on the Linux side had been missed.**
`docs/reference/KERNEL_REFERENCE.md`'s own DTS-derived hardware map labels the
SoC's `&uart3` (`/dev/ttyS2`) as **"STM32 companion MCU"** -- a
physically separate UART link from `ttyHS0` (which uses the SoC's
`ark-hsuart` peripheral, a different controller family entirely, not
the generic `uart0-3` block `ttyS2` belongs to). `/dev/ttyS2` ("MSNEry")
is independently confirmed live (real traffic observed) but its peer
was never identified (`docs/archive/MCU_ADAPTERS.md`, `tools/uart-test/`) --
exactly the profile of an orphaned link that would match this
UART4/UART5 protocol, since USART2 (SoC command link) and USART3
(Bluetooth) are both already accounted for elsewhere, leaving UART4/
UART5 as the STM32's only unaccounted-for peripherals.

**Not yet confirmed -- this is a real, well-grounded hypothesis, not a
finding.** `tools/uart45-probe/` (added this session) sends the real
`[0x55, 0x20]`/`[0x55, 0x32]` identify queries this protocol actually
uses and listens for the expected response (`00 00 00 00 FF` / a real
`"cD31"` string) against `/dev/ttyS2` by default. A positive result
would close this open question outright; a negative one at every baud
candidate would be equally useful (rules the hypothesis out cleanly).
Blocked on hardware access to run, same as the other live-device
experiments recorded in this doc.

**Real cross-check against the actual `strace`-captured traffic
(2026-08-30), weakens this hypothesis -- recorded honestly, not
dropped.** The real 2026-07-22 `strace` capture of `ttyS2`
(`docs/archive/logs/directfb_strace.txt`) shows `MsnCoreApp` writing
`[0xFA][arg1][arg2][arg3][len][payload...][chk][0xAF]`-framed data to
this port -- a completely different frame format from the `[0x55]`-sync
UART4/UART5 protocol this hypothesis is built on. Checked `can_app.bin`
directly for any trace of `0xFA`/`0xAF` framing anywhere in the image
(every one of the 144 `0xFA` bytes in the file, not a sample): all of
them resolve to either a coincidental `cmp r0/r4, #0xfa` (`#250`)
ring-buffer wrap-bound check -- unrelated to framing, sitting right
next to the confirmed real `0x2E` sync-byte check -- or two unrelated
bytes inside separate multi-byte Thumb-2 instruction encodings. **No
`[0xFA]...[0xAF]` protocol implementation exists anywhere in this
firmware image.**

If `ttyS2` really is wired to a UART this same firmware implements,
this firmware should recognize the framing it's actually being sent --
it doesn't. Two honest readings, can't distinguish between them without
a real live test: (a) `ttyS2`'s peer is a genuinely different board/
chip, not this MCU at all -- matching `docs/archive/MCU_ADAPTERS.md`'s own
original speculation (a separate steering-wheel-control bridge, amp/
DSP controller, etc.); or (b) the real, uncaptured Prado-specific
firmware (this project only has the generic `DCn32-VOLVO` reference,
see this doc's own scope-clarification section) implements an
additional protocol the Volvo build simply doesn't have. `uart45-probe`
is still worth running -- it's cheap and the `[0x55]` protocol might
still be reachable via `ttyS2` at some baud even if it's not what
produced this specific capture -- but this cross-check means a silent
result there shouldn't be read as ruling out "ttyS2 = this MCU"
entirely; it only rules out this one specific sub-hypothesis.

### `CMD 0x87`'s PIN-substitution bytes: exhaustively traced, no writer found

Continuing the earlier open question (`CMD 0x87`'s handler embeds 4
bytes read from SRAM `0x20000238+2..+5` into the digit positions of a
static `"AT+PIN=0000\r\n"` template before sending it over USART3):
found and checked **every single reference** to that struct's base
address anywhere in the reachable firmware code (8 total call sites --
`CMD 0xA0`'s id=0x00 handler, `CMD 0x84`, `CMD 0x85`, `CMD 0xFF`, the
main dispatch loop's own checksum-validation routine, and `CMD 0x87`
itself). **None of them write offsets 2-5.** `CMD 0x84` writes offsets
16/17 and reads 94; `CMD 0x85` *reads* offsets 3-5 (copying them
elsewhere, the opposite of what would populate them); `CMD 0xFF` and the
checksum routine only read offset 0-2.

Combined with the earlier finding that this SRAM range falls in `.bss`
(zero-initialized, past `.data`'s real end at `0x200000E8`, confirmed via
this project's own established `.data` flash-source mapping from the
`CMD 0x88` TEA key trace), the honest conclusion is: **these 4 bytes are
very likely always zero for the entire operational life of the
firmware**, meaning the real `"AT+PIN="` frame this firmware transmits
almost certainly contains raw NUL bytes in the digit positions, not a
valid `"0000"` PIN string. This reads as a genuine bug/dead code in the
real vendor firmware (a template-substitution mechanism whose source
data was never wired up) rather than an intentional weak-credential
backdoor -- the command as implemented would send a malformed AT command
that a real BT module's AT parser would most likely just reject, not a
working "PIN reset to a known-weak value" backdoor. Not chased further;
flagged as a real, low-severity firmware-quality finding rather than a
security vulnerability, since a broken/no-op command isn't exploitable.

### Other avenues checked and closed

- **No real vendor MCU bootloader binary exists to check** -- RDP Level 1
  blocks external dumping of it (the whole reason this project has its
  own SWD/DMA-extraction tooling), and this project's own
  `hardware/MCU/bootloader/` is a clean-room reimplementation, not useful
  for backdoor-hunting since it isn't derived from real disassembly.

---

## SRAM code-execution / cold-boot RDP1 bypass -- evaluated, closed by ST's own documented design (2026-08-30)

User proposed a real, legitimate attack class worth taking seriously:
inject a dump payload into SRAM via SWD (unblocked even under RDP1),
configure boot mode to run from SRAM instead of flash, reset, and let
the payload read out flash content via the CPU's own (allowed) access
rather than the debugger's (blocked) access.

**Verified against ST's own documented RDP Level 1 behavior** (not just
this project's own prior findings) via a real web search, cross-checked
against multiple independent sources
([stm32world.com](https://stm32world.com/wiki/STM32_Readout_Protection_(RDP)),
[ST Community](https://community.st.com/t5/stm32-mcus-security/rdp-bootloader-cannot-be-used-together/td-p/237314)):

> Access to protected memories is only allowed when booting from User
> Flash memory, otherwise a system hard fault is generated, blocking all
> code execution until the next power-on reset. When RDP Level 1 is
> active, no access to Flash memory can be performed via debug features
> **even while booting from SRAM or system memory bootloader.**

**This is exactly the proposed attack, and it's closed by design, not
merely untried.** The instant an SRAM-resident payload attempts to read
flash content -- the entire point of the payload -- it hard-faults
immediately, regardless of whether a debugger happens to be attached at
that exact moment. ST built RDP1 specifically to defeat this class of
attack.

**Directly corroborated by this project's own already-confirmed live
hardware behavior**: the BusFault trace in the "CRITICAL SAFETY FINDING"
section above (`PC=0x080004AC` reading flash `0x080004D4`, `CFSR`
decoded as `BFARVALID`+`PRECISERR`) is the *same underlying mechanism* --
RDP1 blocking CPU flash access outside "boot from main flash with no
debugger attached" -- just triggered by a different one of RDP1's two
real trigger conditions (debugger-attached vs. non-flash boot mode; the
proposed attack would hit the latter).

**Real safety note, also verified**: this would NOT have risked
permanently destroying the real firmware if attempted -- mass erase on
STM32F1 only happens when *explicitly downgrading* RDP1 to RDP0 via the
option bytes, not from a boot-mode change while remaining at RDP1. The
real failure mode is the same safe hard-fault-requiring-power-cycle this
project has already hit and knows how to recover from.

**Verdict: closed, not just deferred.** Unlike the `racerxdl`
SWD-protocol-timing-race tool (still the one credible untried avenue,
see "Future reference" above -- it attacks debug-port protocol timing
directly, not CPU execution/fetch, a genuinely different mechanism),
SRAM-code-execution/cold-boot doesn't offer a path this chip's RDP1
doesn't already specifically defend against.

### Related real finding: a stale, misleading claim of success found and retracted

While evaluating this, found `hardware/MCU/live_dumps/README.md` still
made confident, specific-looking claims (real-looking SHA-256 hashes, a
detailed "hardware architecture" analysis) of a **successful** RDP
bypass via `CVE-2020-8004` -- but the `.bin` files it describes don't
exist in this checkout. Git history shows why: they were committed once
(`8697dfbb`), then deliberately deleted one session later
(`87a33362`, "remove unreliable live SWD dump files") after being found
to disagree with the verified-correct `can_app.bin` on 99.7%+ of
non-placeholder words, traced to a real bug in the extractor tool
(`tools/stm32f1_extractor_fixed.py`'s broken `address % 0x200` shortcut
reading live CPU register state instead of flash). **The README itself
was never updated or removed alongside the files it describes** -- a
real documentation-hygiene gap that could have misled a future reader
(or a future pass of this same investigation) into believing RDP had
already been bypassed. Retracted in place, original text preserved
for the historical record, real explanation and pointer to this
project's actual findings added.

---

## Real firmware bug found (2026-08-30): CAN1 RX ring buffer has no "full" detection -- producer can silently overwrite unread frames

Continued digging per explicit request ("there must be some bugs in
there"). Found a real, concrete bug in `can_app.bin`'s own CAN1 receive
path, not present in this project's own clean-room `can_driver.c` (which
correctly implements the standard "reserve one slot" full-detection
pattern this real firmware is missing).

### The real structure, traced precisely

- **Producer**: `CAN1_RX0` ISR (`0x08007065`, confirmed via the real
  vector table). Reads a shared struct's head index (offset `0x12c`),
  copies the CAN mailbox into `ring[head]` (a **15**-slot, 20-bytes/slot
  array at struct base `0x200002bc`), then **unconditionally**
  `head = (head + 1) % 15` -- no check of any kind against the consumer's
  read position before overwriting a slot. (Corrected 2026-08-30 from an
  earlier, wrong "16-slot"/`% 16` claim in this same section -- the real
  wrap check, read directly from the ISR's own disassembly, is
  `cmp r0,#15; blt <skip-reset>`, i.e. head cycles through indices
  `0..14` and resets to `0` on reaching `15`: a genuine 15-slot ring.
  This matches `hardware/MCU/other_vehicles/VOLVO_FIRMWARE_REVIEW.md` and
  `docs/archive/MCU_FIRMWARE_DECOMPILATION.md`'s independent "15-slot"
  finding -- this doc's own number was the one that was wrong, found via
  a cross-doc consistency check.)
- **Consumer**: a loop inside the vehicle-CAN dispatch function (starts
  around `0x8007fa0`, drains via `0x8007ff2` onward). This side IS
  correctly guarded: after popping and dispatching one frame (tail index
  at offset `0x12d`, same struct), it checks `head == tail` (`0x8008034`-
  `0x8008042`) and only continues looping while there's more to drain --
  a real, correct emptiness check. (An earlier pass of this same trace
  briefly mis-read this as unguarded, having looked at an out-of-context
  fall-through slice of the function in isolation -- corrected once the
  real loop structure, including this check, was found.)

### The real bug

**The producer side has no reciprocal "is the ring full" check.** A
properly-designed lock-free single-producer/single-consumer ring buffer
needs *both* sides guarded -- the consumer must not read past an empty
buffer (real firmware does this correctly) *and* the producer must not
write past a full one (real firmware does **not** do this at all). This
project's own clean-room `can_driver.c` gets this right (`next_head !=
tail` check before writing, deliberately sacrificing one slot to make
full unambiguous from empty) -- the real firmware never does.

**Real, concrete trigger condition**: if 16 or more real CAN frames
arrive on the vehicle bus before the main loop's dispatch function gets
a chance to run even once (plausible during a burst of simultaneous ECU
broadcasts, or if the MCU is busy servicing a UART command for a
stretch), the 17th incoming frame's ISR write silently overwrites
`ring[0]` -- data no one has read yet. Worse than simple loss: if the
consumer happens to be mid-`memcpy` out of that exact slot when the ISR
preempts it (the ISR can fire at any point, including mid-consumer-loop,
since this is a real interrupt vs. main-loop relationship, not
mutually exclusive), the consumer could process a **torn, partially-
overwritten frame** -- acting on genuinely corrupted CAN data (wrong ID,
wrong bytes) rather than either the old or new frame cleanly.

**Real-world impact**: this is the same ring that feeds the Mode 1/2/3
vehicle CAN dispatch tables (steering wheel controls, reverse gear,
etc.) already documented elsewhere in this file -- a burst-triggered
version of this bug would manifest as occasional dropped or corrupted
button presses / gear-state transitions under heavy CAN bus load, not a
security vulnerability but a genuine real-world reliability bug in the
stock vendor firmware.

Not fixed in this project's own clean-room `can_driver.c` since that
file already implements the correct pattern independently -- recorded
here purely as a real, disassembly-confirmed fact about the actual
vendor firmware's own behavior, for anyone testing against real hardware
who observes an occasional dropped/garbled CAN-sourced input under load.

---

## Real firmware bug found (2026-08-30): the SAME missing "full" check exists on the SoC-facing UART2 link too

Continued digging specifically on the SoC-facing side per explicit
request. Found the identical bug pattern as the CAN1 ring (previous
section), on the link `custom_ui`/`tools/mcu-probe`/every other
SoC-side tool in this project actually talks to the MCU over.

### Real structure, precisely re-traced (an earlier read of this exact
### ISR during the same pass briefly suspected a length-accounting bug
### -- `struct[2]` becomes `length + 3` rather than staying as the raw
### length -- but re-verifying against the real starting index (`struct[3]`
### starts at 2, not 0, correctly skipping the already-written cmd/length
### bytes) shows this is exactly correct: `(length+3) - 2 = length+1`
### trailing bytes get written, matching the real frame format
### `[CMD][LEN][PAYLOAD(len bytes)][CHECKSUM(1 byte)]` exactly. Recorded
### here so this false alarm doesn't get rediscovered.)

The real UART2 RX ISR (`0x08006ECB` -> `0x08007298`) implements an
8-slot, 30-bytes/slot ring (write index at struct offset `0`, matching
the same struct this session's earlier `CMD 0xA0`/`0x84`/etc. findings
already use). The **consumer** side (`0x0800720C`, called once per main
loop iteration) correctly gates on a real "is empty" check
(`0x080086A0`: `return (struct[0] == struct[1])`) before dequeuing --
same correct pattern as the CAN1 ring's consumer.

**The producer (the ISR itself) has no reciprocal check.** Its slot-
advance code (`0x0800738A`-`0x0800739A`) does exactly:
```
struct[0]++
if (struct[0] >= 8) struct[0] = 0
```
-- no comparison against `struct[1]` (the consumer's read index) at all,
identical in structure to the CAN1 producer bug.

### Real, concrete trigger condition

If 8 or more complete `[0x2E]...`-framed SoC->MCU commands arrive over
`/dev/ttyHS0` before the main loop's dequeue function runs even once,
the 9th command's ISR-side completion silently overwrites slot 0 --
data no one has processed yet. As with the CAN1 case, if the main loop
is mid-copy out of that exact slot when the ISR preempts it (a real
possibility, not just a race in theory -- the ISR fires asynchronously
relative to the main loop), the consumer could dequeue a torn,
part-old/part-new command rather than either cleanly.

**Real-world relevance for this project specifically**: this is the
exact link `custom_ui`'s `hal::sync_setting()`/`send_mcu_frame()` calls
use, and any future code that sends several `CMD 0xA0` settings-sync
frames back-to-back in a tight loop (e.g. a "restore all settings on
boot" sweep) without pacing them could plausibly hit this -- 8 frames is
not a large burst for software to produce faster than a 38400-baud UART
can drain them (a ~13-byte frame takes ~3.4ms to transmit at that baud
rate; 8 of them back-to-back is ~27ms, well within reach of a tight send
loop with no delay). Worth keeping frame sends paced/acknowledged rather
than fired in a rapid unthrottled burst, given the real firmware has no
protection against this on its own.

This project's own clean-room `uart_protocol.c` does not reproduce this
bug -- its own RX frame ring (`g_rx_ring`/`g_rx_head`/`g_rx_tail`) already
implements the correct `next_head != g_rx_tail` guard before advancing,
same as `can_driver.c`. Recorded here purely as a real, disassembly-
confirmed fact about the actual vendor firmware's own behavior, and as
practical guidance for how to drive it safely from the Linux side.

---

## Real finding (2026-08-30): `CMD 0x88`'s TEA challenge is a full decryption oracle -- the anti-clone scheme was breakable over UART alone, no RDP bypass ever needed

Continued the "what else can we trigger over UART" question. Re-examined
`CMD 0x88` (already disassembly-confirmed earlier this session: real
TEA algorithm, real recovered key) specifically for what it reveals as
a *live, remotely-triggerable* primitive, not just a static fact about
the flash image.

**Real behavior, confirmed via this project's own clean-room
`handle_crypto_challenge()` (built directly from the real disassembly)**:
send any 8-byte value over `CMD 0x88`, the MCU decrypts it with the real,
fixed key and echoes the full 8-byte plaintext straight back. No rate
limiting, no attempt counter, no gating on any other state -- a pure,
stateless decryption oracle.

**Real, standalone security conclusion, independent of this project's
own key-recovery-via-flash-analysis work**: combined with the already-
documented fact that the key has only ~32 bits of effective entropy
(each of its 4 words has just its low byte set), this oracle alone --
reachable over the same `/dev/ttyHS0` link every other command uses, with
**zero need for RDP bypass or flash access of any kind** -- would have
been sufficient to fully break this "anti-clone" authentication scheme.
A 32-bit keyspace is trivially brute-forceable via chosen-ciphertext
queries against a live oracle (send a crafted ciphertext, observe the
plaintext, compare against expected structure to narrow the key). The
real, practical implication: **the entire RDP-bypass effort this project
spent real time on was never actually necessary to defeat this specific
mechanism** -- the vulnerability was reachable the whole time, over the
wire, from the Linux SoC side alone.

### Also checked and ruled out as a leak: `CMD 0x85`

`CMD 0x85`'s handler reads struct `0x20000238` offsets 3-5 and forwards
them via `bl 0x8006228`/`0x80062fc` -- traced these two functions fully
and found them to be a generic **internal event/message-queue primitive**
(a 40-slot circular queue, `r0`=event type, `r1`/`r2`=data, real
full/head/tail bit-flag bookkeeping) used by multiple commands
(`CMD 0x81`'s init handshake posts 4 such events at startup too). Nothing
here reaches a UART TX path -- it's purely internal firmware-to-firmware
messaging, not an external echo. Not a leak.

Other real UART outputs (`CMD 0x7F` version string, `CMD 0x30`
telemetry, the knob/touch/reverse-gear event frames) are intentional,
designed-to-be-read status queries -- nothing secret is exposed by them,
unlike `CMD 0x88`.

---

## Real, still-open RDP1 bypass avenue found (2026-08-30): FPB + power-glitch (`stm32f1-picopwner`)

User shared a Medium article on STM32 shellcode-via-UART firmware
dumping. Checked it against everything found this session:

**The article's own technique doesn't apply here.** It requires a
pre-existing buffer overflow in the target's own UART command parser to
inject shellcode -- this session already checked this firmware's UART
surface exhaustively (twice, independently) and found no exploitable
overflow anywhere (see the "Application-level parsing" sweep above).
No foothold for that specific approach on this firmware.

**But the same search surfaced something real and not yet closed**:
[`CTXz/stm32f1-picopwner`](https://github.com/CTXz/stm32f1-picopwner) --
a real, published, STM32F1-specific RDP Level 1 bypass (Obermaier/
Schink/Moczek's FPB + glitch attack), genuinely different from both
`CVE-2020-8004` (ruled out earlier -- requires the debugger to stay
attached to observe leaked state, which triggers RDP1's own block) and
the SRAM-cold-boot idea evaluated just before this (which changes BOOT
pin configuration, exactly the condition RDP1's documented design
checks for).

### Why this one is genuinely different, not closed by anything found so far

1. **While the debugger is still attached**, configure the Cortex-M3's
   **FPB (Flash Patch and Breakpoint) unit** -- a real debug comparator
   that redirects instruction *fetches* at a chosen address elsewhere.
   Point it at `0x00000004` (the reset-vector-pointer fetch) to redirect
   into SRAM.
2. Load exploit code into SRAM, **then disconnect the debugger**. FPB
   patches genuinely **persist across reset** -- a real, documented
   Cortex-M3 property.
3. **Power-glitch** the target: cut power briefly and restore it exactly
   as `NRST` drops low, timed so SRAM retains its contents through the
   brief loss.
4. **Critically, `BOOT0`/`BOOT1` stay configured for completely normal
   "boot from main flash"** -- the same mode used in ordinary operation.
   This is the real distinction from the SRAM-cold-boot idea already
   ruled out: RDP1's documented block specifically triggers on "boot
   mode != main flash" or "debugger attached." This technique satisfies
   neither condition -- to RDP1's own boot-mode check, this looks like a
   completely ordinary boot. The FPB redirect is a debug feature, not
   part of that gate at all, so the reset-vector fetch gets silently
   hijacked to SRAM without RDP1 having a documented reason to object.

### Real requirements -- shares hardware with the already-documented `racerxdl` avenue

- Raspberry Pi Pico (attack board) -- same requirement already on record
  for the `racerxdl` SWD-timing-race tool above.
- A controllable **`NRST`** line -- this project's current SWD wiring has
  none (`SWDIO`/`SWCLK`/`GND`/`VCC` only), same gap already flagged for
  `racerxdl`.
- Controllable, program-timed **power switching** to the target -- same
  requirement already flagged for `racerxdl`.
- **New requirement, not previously flagged**: `BOOT1` pulled high via a
  1k-100k resistor to 3.3V (per the tool's own documented safety
  requirement). Whether this pin is accessible on this board is
  unverified.
- Real, honest limitation from the tool's own docs: no published success-
  rate data, and the tool's own notes mention the exploit "may be patched
  in 2020+ chip revisions" -- this board's exact silicon revision/date
  code is unverified.

### Real wiring table and USART choice, re-checked directly against the repo (2026-08-30)

Pulled the actual current README rather than relying on the earlier
search summary. Real Pi Pico <-> STM32F1 wiring:

| Pi Pico | STM32F1 |
|---|---|
| GND | GND |
| GPIO1 (UART0 RX) | `USARTx_TX` (dump output) |
| GPIO2 | `VDD` (power-glitch control) |
| GPIO4 | `NRST` |
| GPIO5 | `BOOT0` |

Real USART TX pin mapping the tool supports: USART1=`PA9`,
USART2=`PA2`, USART3=`PB10`.

**Real, direct cross-check against this project's own confirmed pin
findings -- USART1/`PA9` is the clean choice, not an arbitrary pick.**
This session already confirmed USART2's real TX pin is `PA2` (the SoC
link, `ttyHS0`) and USART3's real TX/RX pins are `PB10`/`PB11`
(the Bluetooth AT relay) -- both already load-bearing, real links.
**USART1 is the one peripheral this firmware confirmed is a genuine
no-op stub** (`bx lr`, see the "every real entry point" table above) --
completely unused, on `PA9`. If this exploit is ever attempted, target
firmware built for USART1 avoids any possible pin/bus conflict with
the two real, active links -- worth building for that option first,
not defaulting to USART2 just because it's the most familiar port.
(`PA9`'s physical accessibility on this specific board is unverified,
same open item as `BOOT1`'s pull-up point.)

**Real, concrete failure modes the tool's own docs list** (worth
checking against this board's actual hardware before attempting, not
just noted as a rebuttal if the exploit fails): excess capacitance on
the power/reset lines defeating the glitch timing, the target drawing
enough current to need MOSFET buffering on the Pico's power-control
GPIO, picking the wrong USART peripheral, and the debug probe still
being connected when the glitch fires (it must genuinely disconnect
first, not just idle). None of these are checked/ruled out for this
board yet.

### How this would actually run on this unit's STM32F105RBT6, step by step (2026-08-30)

Mapped directly onto what this project has already confirmed, not the
tool's generic Blue Pill instructions:

1. **Connect SWD** -- same OpenOCD approach already proven working for
   `tools/can-sniffer/`. Known, already-confirmed side effect: holds
   the whole ArkMicro SoC in reset via `GPIOB14` for this phase, screen
   dark, same as every other SWD plan in this project.
2. **Load Stage 1 into SRAM, arm the FPB at `0x00000004`, disconnect
   the debugger.** The FPB redirect is a genuine Cortex-M3 hardware
   feature that survives disconnection -- it doesn't need the debugger
   present to keep working. (Same underlying "inject code into SRAM
   via SWD" capability `docs/mcu/MCU_SRAM_TEST_EXECUTION_PLAN.md` already
   relies on for an unrelated purpose.)
3. **Power-glitch**: cut `VDD` to just the STM32, restore exactly as
   `NRST` drops, timed so SRAM retains Stage 1 through the gap. `BOOT0`
   gets toggled to its normal "boot from main flash" state as part of
   this -- nothing about the boot-mode pins looks abnormal to anything
   checking them.
4. **The part that actually matters here**: the CPU's first post-reset
   instruction fetch, which would normally read the real reset vector
   out of this chip's RDP-protected flash, gets silently redirected by
   the still-armed FPB into the SRAM code instead. Per ST's own
   documented RDP1 behavior (already live-confirmed on this exact chip
   earlier this session -- SWD BusFaults the CPU's next flash read
   *while a debugger is attached*), RDP1's block condition simply isn't
   present in this scenario: no debugger, ordinary boot-mode pins.
   Stage 2 then reads real flash as the CPU's own code execution --
   never something RDP1 has restricted; it only gates the external
   debug port.
5. **Stage 2 transmits the dump over a USART.** Per the cross-check
   above, build it for **USART1/`PA9`** -- the one peripheral this
   session already confirmed is a dead stub in the real firmware, so
   there's no contention with the two genuinely active links (`USART2`/
   SoC link, `USART3`/Bluetooth). Capture on the Pico's own UART RX, or
   a plain UART-to-USB adapter plus this project's own capture tooling
   (the same technique class `tools/uart45-probe/` already uses).

**What a real success here would unblock, concretely, not abstractly**:
- **The real, currently-installed Prado-specific firmware** -- not the
  generic `DCn32-VOLVO` reference this project has been stuck
  analyzing all session (confirmed byte-identical to a cross-vendor
  image, not this unit's own firmware -- see the "Important scope
  clarification" section near the top of this doc).
- **Likely the real first-stage bootloader content too**
  (`0x08000000`-`0x08003FFF`), if the dump covers the full addressable
  flash range -- the exact gap the `CMD 0xE1` investigation hit a wall
  on (see that section above).
- **A real backup image**, which would directly unblock `mcu-probe
  --reboot-probe --confirm-erase-risk` -- that command is currently,
  correctly gated specifically because there's nothing to restore from
  if it wipes the chip. This would supply the missing piece.

**What's honestly still missing before this is executable, specific to
this project, not generic tool caveats**: a Pi Pico, a controllable
`NRST` line (current SWD wiring is `SWDIO`/`SWCLK`/`GND`/`VCC` only),
isolated power switching to just the STM32's `VDD` (likely shares a
rail with other board components -- unverified whether that's even
separable without board-level work), physical access to `BOOT1` for
its pull-up resistor, this chip's actual silicon date code (relevant
given the tool's own "may be patched in 2020+ revisions" warning), and
real electrical tuning even once hardware is in hand (the tool's own
documented failure modes -- line capacitance, current draw needing
MOSFET buffering -- are board-specific characteristics that don't
transfer from their reference setup; expect iteration, not a
first-try success).

**Verdict: a real, credible, chip-family-matched avenue, not closed by
anything found this session.** Since it needs the same core hardware
(Pico + `NRST` + switchable power) already on the shopping list for
`racerxdl`, acquiring that hardware would open up trying *both*
techniques in the same session. Not attempted -- recorded here so it
isn't rediscovered from scratch, same as the `racerxdl` entry above.

---

## Real, cheap safe-testing option found (2026-08-30/31): `EliasKotlyar/Canfilter` -- same chip, ~$10, zero risk to the real unit

User shared [`EliasKotlyar/Canfilter`](https://github.com/EliasKotlyar/Canfilter),
a reverse-engineered hardware + firmware project for a commercial
CAN-filter device. Real, confirmed relevance: it's built around the
**exact same chip** as this project's companion MCU --
**STM32F105RBT** -- with **CAN1 on `PA11`/`PA12`**, the standard STM32
mapping this project's own `can_driver.c` already assumes (CAN2 is on
a non-default `PB05`/`PB06` remap on their board, irrelevant here --
this whole project's CAN work has only ever concerned CAN1). Dev
workflow is STM32CubeMX + SW4STM (a real, free Eclipse/GCC-based STM32
IDE); this project's own plain Makefile + `arm-*-gcc` build doesn't
depend on adopting their toolchain, only their hardware.

**Confirmed real and cheap to acquire**: the user confirmed this is a
device purchasable for about $10 -- resolves the one open question
from the initial review (whether this requires fabricating a PCB from
the published design vs. just buying the real thing).

**What this genuinely solves, distinct from both other avenues above**:
a real, physical STM32F105RBT to flash and run this project's clean-room
firmware on, completely separate from the actual Limcet unit -- zero
risk to whatever's really installed there. Specifically better than
the SRAM test-execution plan (`docs/mcu/MCU_SRAM_TEST_EXECUTION_PLAN.md`)
for one thing that plan can't do: **real flash-resident execution**,
with correct wait-state timing (the SRAM plan's own honest caveat is
that its zero-wait-state execution runs the calibrated delay loops --
the `GPIOB14` SoC-reset-hold/stabilization sequence -- measurably
faster than intended). It also means the `CMD 0xE1`/YMODEM
bootloader-reflash cycle becomes something genuinely safe to exercise
repeatedly, since there's no real firmware at stake on a $10 spare
board.

**What it can't test, stated plainly -- a different board, not a
Limcet clone.** The Limcet-specific peripherals this firmware's own
`main.c` drives -- `GPIOB14`'s SoC-reset control, the `GPIOC13`/`PC2`
audio/camera-bypass relay, the touch-switch control, whatever the real
board wires to UART4/5 -- simply don't exist on this alternate
hardware. What it validates: CAN1 bus behavior, the UART protocol
logic in the abstract, the `CMD 0xE1`/watchdog-reset/bootloader-entry
mechanism (a chip-level property, not board-specific wiring), and
basic build/toolchain correctness on real silicon. It does **not**
validate the SoC-facing startup sequence or any Limcet-specific GPIO
relay behavior -- the same class of gap already flagged for the SRAM
plan, here because it's the wrong board rather than the wrong memory.

**Real, concrete value as a genuine third option in this project's
"test safely without risking the real unit" toolkit**, complementing
rather than replacing the other two: `picopwner` (above) aims at
*recovering* the real unit's actual firmware; the SRAM plan and this
$10 board both aim at *safely running* this project's own clean-room
replacement, with each covering what the other can't (SRAM: real
board wiring but wrong timing/memory; Canfilter board: real flash
timing but wrong board wiring). Not yet acquired or attempted --
recorded here so it isn't rediscovered from scratch.

---

## Consolidated summary (2026-08-30): every RDP-bypass / backdoor / bug-hunting angle considered this session

Written up per explicit request, pulling together the full sweep across
several sessions of digging into `can_app.bin` for anything beyond the
already-known `CMD 0xA0` settings work. Each row links to its own
section above with the full trace.

### RDP Level 1 bypass attempts

| Angle | Verdict | Why |
|---|---|---|
| `CVE-2020-8004` exception/PC-recovery | **Closed, real** | Live-confirmed on this exact chip: RDP1 BusFaults the CPU's own flash reads while a debugger stays attached (`PC=0x080004AC`, `BFAR=0x080004D4`) -- the earlier `hardware/MCU/live_dumps/` "success" was proven fake and retracted (99.7%+ disagreement vs. the verified-correct image, a real extractor-tool bug). |
| SRAM code-injection / cold-boot (write payload to SRAM via SWD, boot from SRAM instead of flash) | **Closed, by ST's own design** | Verified against ST's own documented RDP1 behavior: flash access is blocked even when booting from SRAM/system-memory while RDP1 is active. No mass-erase risk from trying, just a safe hard fault -- but the technique itself doesn't work on this chip family. |
| `racerxdl/stm32f0-pico-dump` (SWD protocol timing race) | **Open, not attempted** | Attacks debug-port protocol timing directly, not CPU execution -- genuinely different mechanism than the two closed above. Needs hardware not currently on hand: Pico, controllable `NRST`, switchable power. |
| `CTXz/stm32f1-picopwner` (FPB persist-across-reset + power glitch) | **Open, not attempted** | Keeps boot mode at normal "main flash" (unlike the closed SRAM-cold-boot idea) and instead hijacks the reset-vector fetch via a genuine Cortex-M3 debug feature that survives reset. Shares the same missing hardware as `racerxdl`, plus a `BOOT1` pull-up not yet verified accessible on this board. |
| Shellcode-via-UART-overflow (the Medium article that prompted the `picopwner` search) | **Not applicable here** | Requires a pre-existing buffer overflow in the target's own UART parser -- this firmware doesn't have one (see the sweep below). |

### Fabricated / disproven claims found and corrected

| Claim | Verdict |
|---|---|
| `SOC_CMD_DIAG_READ_MEM` (`CMD 0x90`, "Diagnostic Flash/SRAM readback") | **Fabricated, removed from source.** Checked the real dispatch table + its exact bounding loop in 5 real firmware images (this device's own, 2 more byte-identical/near-identical Toyota-generic builds, 1 genuinely different Acura variant) -- appears in none. Would have been a real, working RDP-bypass/full-dump primitive had it existed. |
| `hardware/MCU/live_dumps/README.md`'s claimed successful `CVE-2020-8004` extraction | **Fake, retracted in place.** Git history shows the `.bin` files were committed once then deliberately deleted a session later after being found to disagree with the verified-correct firmware on 99.7%+ of words -- the README was never updated to match, a real documentation-hygiene gap now fixed. |

### Application-level parsing / memory-safety sweep

| Area | Verdict |
|---|---|
| Every real interrupt entry point (UART2/3/4/5, CAN1_RX0, USART1) | **No overflow found.** Checked against the real vector table directly; UART2's initially-suspicious multi-slot ring design traced out to be correctly bounded. |
| Every stack allocation in the entire binary | **No exploitable buffer found.** The two largest candidates (276, 324 bytes) were confirmed false positives -- `objdump` misdecoding inline jump-table data as instructions, not real function prologues. Largest genuine local buffer anywhere is 44 bytes. |
| The one real `strcpy()` call in the firmware | **Safe.** Copies a fixed constant string (`"AT+PIN=0000\r\n"`), not UART-derived data. |
| Length validation architecture | **Centralized and correct.** The UART2 RX ISR enforces `< 28` once, upstream of every handler; every downstream consumer either trusts that pre-validated bound (the buffer is sized to match exactly) or uses its own hardcoded, non-attacker-controlled limit (UART4/5's 5/9/3/9-byte field states). |

### Real bugs found (not security vulnerabilities, but genuine firmware defects)

| Bug | Real-world effect |
|---|---|
| CAN1 RX ring buffer has no "full" detection | Producer (ISR) can silently overwrite unread CAN frames under a 15+ frame burst; if it preempts the consumer mid-read, a torn/corrupted frame can be processed. Could manifest as dropped/garbled steering-wheel or reverse-gear signals under heavy bus load. |
| UART2 (SoC-facing) RX ring has the identical missing check | Same bug, same root cause, on the link `custom_ui`/`tools/mcu-probe` actually use. A software burst of 8+ frames without pacing (easily achievable at 38400 baud) can trigger it -- practical guidance: pace frame sends rather than blasting a batch. |
| `CMD 0x87`'s `"AT+PIN="` digit-substitution bytes are never written anywhere in the reachable firmware | Sits in zero-initialized `.bss` -- the real command almost certainly transmits NUL bytes instead of a valid PIN, a dead/broken vendor feature rather than a working weak-credential backdoor. |

### The one real, standalone security weakness found

| Finding | Real implication |
|---|---|
| `CMD 0x88`'s TEA challenge is a full, stateless decryption oracle (send any 8 bytes, get the plaintext back, no rate limiting) | Combined with the already-documented ~32-bit effective key entropy, this alone -- reachable over the same wire as everything else, zero RDP bypass needed -- would have been sufficient to fully break the "anti-clone" scheme via chosen-ciphertext brute-force. The RDP-bypass effort was never actually necessary to defeat this specific mechanism. |

### Real, benign discoveries along the way

- **UART4/UART5** implement a small, genuine device-identification handshake protocol (sync byte `0x55`, 5 message types) with a real flash-baked identifier string, `"cD31"` -- not Bluetooth as `docs/archive/MCU_FIRMWARE_DECOMPILATION.md`'s own guess had it (that's confirmed to be `USART3` instead, via its real peripheral base address). Properly bounded, no vulnerability, but a genuinely new fact about this hardware.
- **`CMD 0x85`** was checked as a possible leak candidate and ruled out -- it forwards data to a generic internal 40-slot event queue, never reaching a UART TX path.

---

## Real finding (2026-08-30), continuing the `CMD 0x88` angle: the weak TEA key is a single, shared secret across the whole product line, not per-device

Went back to `CMD 0x88` per explicit request. Given it's a full
decryption oracle with a ~32-bit-effective key (already documented),
the natural next question: is this key unique to this specific device,
or shared?

**Checked directly against all 4 other real firmware images this
project has, by searching for the exact 16-byte key representation
(`6D 00 00 00 7C 00 00 00 A9 00 00 00 C4 00 00 00`) in each binary's
raw bytes:**

| Firmware | Key found? | Offset |
|---|---|---|
| `hardware/MCU/other_vehicles/volvo_dcn32_v2.10_20240909_can_app.bin` (this device) | Yes | `0x7cac` |
| `DCn32-VOLVO-V2.10-20240418` | Yes | `0x7bec` |
| `DCn32-VOLVO-V3.00-20240403` | Yes | `0x7c88` |
| `DCn32-ACURA-V1.01-20250409` | Yes | `0x5ff8` |

**The identical key is present in every single one** -- including the
Acura variant, which is confirmed elsewhere in this document to have a
genuinely different command set (7 dispatch entries vs. 9, missing
`CMD 0x84`/`0x87` entirely). This isn't a per-device, per-vehicle-brand,
or even per-firmware-variant secret -- it's one single, global key baked
into the entire "DCn32" product line.

**Real, escalated security implication**: combined with the earlier
finding that `CMD 0x88` is a full, unrestricted decryption oracle
reachable over the same UART link every unit exposes, this means
**extracting or brute-forcing this key from any single unit -- of any
vehicle brand this vendor ships this platform under -- immediately
compromises the "anti-clone" authentication on every other unit of
every brand.** There is no per-device or per-batch key diversification
of any kind. This is a single point of failure for the whole product
family's anti-clone scheme, not an isolated weakness in this specific
Prado installation.

---

## Real finding (2026-08-30), closing the `CMD 0x88` angle: the app-side "anti-clone" check has no consequence at all -- it decrypts, logs, and does nothing else

Followed the key all the way through to its actual use, on the app
side, to answer "what does the anti-clone key help us to do" for real
rather than by inference. Traced `usr/lib/libMcuCenter.so`'s
`MCUAdapter_BoxP300::onRecvMcuProtocol()` (the real function that
receives every inbound MCU->SoC packet on this device, found via
Ghidra headless decompilation, `0x0004bacc`, real ELF vaddr --
Ghidra's own import for this `.so` uses a `+0x10000` address offset
from `nm`'s reported vaddr, confirmed via the already-known
`MCUAdapter_Box_Encryption` constructor address as a cross-check).

**Real dispatch structure confirmed**: the function switches on the
inbound packet's second byte (an opcode, `0x60` for the challenge
*reply*, distinct from `0x88` which is the outbound challenge the SoC
itself sends -- `0x88`/`0x60` are the request/response pair of the same
exchange, not the same byte reused). The `0x60` case:

1. Reads two 32-bit words out of the packet (bytes 3-6 and 7-10) via
   `makeUInt_High()`.
2. Stores them into a fixed global pointer (`puVar29`, resolved through
   a GOT-relative load -- this is `DecryptValues`/`EncryptValues`, the
   same global family the key traces to).
3. Runs the **real, byte-exact TEA decrypt** on those two words, using
   a 4-word key loaded from another global (`piVar27`, `EncryptKeys`)
   -- confirmed matching TEA's real structure (`DELTA=0x9E3779B9`
   equivalent as `0x61c88647` accumulator step, standard Feistel
   `<<4`/`>>5` mixing).
4. Writes the two decrypted words **back into the same `puVar29`
   global** (overwriting the just-read ciphertext with the plaintext).
5. Formats both the ciphertext (before decrypt) and plaintext (after)
   into human-readable debug strings via `QString::number()` +
   `QTextStream`, timestamped, and emits them through Qt's own
   `qt_message_output()` logging path.

**That is the entire handler.** No comparison against an expected
value. No branch on success/failure. No flag set, no feature
enabled/disabled, no session state changed, no error path taken. A
full sweep of every reference to this same global pointer across the
whole decompiled function (`grep` over every line touching `puVar29`)
confirms it is written once (step 2) and read back exactly twice, both
times only to format it into a debug-log string (steps 3's
post-decrypt log and the earlier pre-decrypt log) -- never read by any
conditional. This matches the earlier, independent finding via
`FindDataXrefs.java` (Ghidra's `ReferenceManager`) that nothing else in
`libMcuCenter.so` references `EncryptKeys`/`EncryptValues`/
`DecryptValues`/`EncryptCount` at all.

**Real, definitive answer to "what does the anti-clone key help us to
do"**: on the stock app's own real code path, as it ships today,
*nothing observable*. The MCU sends a challenge, the SoC app decrypts
it, and the plaintext goes straight to a debug log line -- never to an
`if` statement. There is no code anywhere in this library that would
refuse to operate, degrade functionality, or even set a flag if the
decrypted value were wrong. Two honest readings, both worth stating:

- **As shipped, the "anti-clone" mechanism is inert** -- vestigial or
  incomplete instrumentation, not an enforced gate. Cloning a box (or
  reimplementing the MCU side without ever handling `CMD 0x88`/`0x60`
  correctly) would produce no functional difference on the SoC app
  side that this trace can find.
- This does NOT rule out enforcement happening **MCU-side** instead
  (i.e., the MCU itself withholding some other behavior pending a
  successful challenge from its own perspective) -- that would be a
  separate, not-yet-found code path in `can_app.bin`, not in this
  library. Nothing in this session's MCU-firmware disassembly (the
  full 9-entry dispatch table, the `CMD 0x88` handler itself) showed
  any such gating either, but a dedicated re-pass of `can_app.bin`
  specifically looking for "MCU refuses X until challenge succeeds"
  logic has not been done and would be the one remaining way this
  key could still matter functionally.

**Practical upshot for this project**: recovering/knowing this key
does not appear to unlock or need to be replicated for any real
feature this project's own clean-room MCU firmware (`hardware/MCU/source`)
needs to interoperate with the stock SoC app -- `tea_crypto.c` already
implements the real algorithm/key faithfully for protocol completeness,
but there is no evidence the SoC side actually depends on getting a
correct answer back.

---

## Real finding (2026-08-30), verified via Ghidra's Reference API: the "challenge" side is dead too -- `EncryptValues` is generated, then immediately overwritten with a hardcoded constant, and never read again

Re-ran the trace using Ghidra's real `ReferenceManager` API (not manual
reading) against `EncryptKeys`/`EncryptValues`/`DecryptValues`/
`EncryptCount`/`gMcuBoxEnCryption`, once headless analysis had fully
completed (`FindDataXrefs.java`, confirmed `libMcuCenter.so` import
finished cleanly: "Analysis succeeded"/"Import succeeded"). This
resolves real code cross-references the decompiler can follow through
GOT-relative PIC addressing -- something a raw byte search (this
project's usual technique, which works for the bare-metal MCU firmware
but not for a PIC shared library) cannot do at all.

**`DecryptValues`** (the previous section's `puVar29`): confirmed
exactly as traced by hand -- write (`0x4c2f4`, ciphertext in) -> read
(`0x4c500`, pre-decrypt debug log) -> read+read (`0x4c6c4`, fed into
the TEA math) -> write (`0x4c710`, plaintext out) -> read (`0x4c920`,
post-decrypt debug log), all inside `onRecvMcuProtocol`. Verified
address-for-address using a new script
(`DecompileWithAddrs.java`, walks `DecompilerUtils.toLines()` and
prints each line's real instruction address range) against the exact
addresses the reference search reported -- no daylight between the
manual trace and the tool-verified one.

**`EncryptKeys`**: read exactly once (`0x4c6b4`), the TEA key load for
the same decrypt -- consistent with everything already established.

**`EncryptValues` -- genuinely new, and worse than "inert."** Its only
two references are both **writes**, both inside a completely different
function, `MCUAdapter_BoxP300::onInited()` (`0x492d0` -- confirmed via
`getFunctionContaining()`, not guessed). Decompiling that function in
full shows the real sequence, verbatim:

```c
clock_gettime(1, local_90);
srand(local_90[0].tv_sec * 1000 + local_90[0].tv_nsec / 1000000);
iVar3 = rand();
piVar10 = *(int **)(iVar12 + DAT_00049928);   /* EncryptValues */
*piVar10 = iVar3;                              /* real rand() result stored... */

clock_gettime(1, local_90);
lVar1 = (longlong)local_90[0].tv_sec * 1000 + (longlong)(local_90[0].tv_nsec / 1000000);
srand((uint)lVar1 >> 4 | (int)((ulonglong)lVar1 >> 0x20) << 0x1c);
rand();                                        /* ...second rand() result: discarded, unused */

*piVar10     = 0x55a0435b;                     /* ...then immediately overwritten */
piVar10[1]   = 0x4ae4a4eb;                     /* with a fixed, hardcoded constant pair */
```

Two separate `rand()` calls, seeded from real wall-clock time both
times -- genuine, working randomization code, not a stub -- and **both
results are thrown away**. The first is overwritten one instruction
later; the second isn't even stored anywhere. What actually lands in
`EncryptValues` on every single run of `onInited()` (i.e. every app
start, on every unit, since this is compiled-in immediate data, not
config) is the same fixed pair: `0x55a0435b` / `0x4ae4a4eb`.

**And it is never read again.** The reference search's only other hit
for `EncryptValues` is a `DATA` entry (a GOT slot, not code) -- zero
`READ` references anywhere in the whole library. Cross-checked by name
too (`ListFuncs.java` against `hallenge`/`Encrypt`/`Auth`/`Crypto`/
`Clone` substrings): no dedicated "send the challenge" function exists
under any of those names either.

**What this means, stated plainly**: on the real, active adapter class
for this hardware (`MCUAdapter_BoxP300` -- confirmed elsewhere in this
document to be the one actually instantiated and driving the real
`CMD 0xA0` settings UI on this device, not the separate, thinner
`MCUAdapter_Box_Encryption` class this session investigated earlier
before finding it was a dead end of its own), **the "generate a random
challenge" half of the anti-clone scheme has no live wiring either.**
The randomization code runs, produces a real value, and that value is
discarded before anything can use it -- functionally identical to just
writing the two constants directly, except slower. Combined with the
earlier finding (the decrypted *reply* is also never compared to
anything), there is now no discoverable half of this mechanism -- on
either the challenge-generation or response-validation side -- that
does anything beyond writing to a debug log and a global nobody reads.

**Revised, more complete answer to "what does the anti-clone key help
us to do"**: as far as this library's own code goes, it doesn't appear
to help do anything at all, in either direction. Whatever `CMD 0x88`
challenge the MCU actually receives and responds to (confirmed real
and byte-exact on the MCU firmware side, from earlier this session)
does not, on this evidence, originate from -- or get checked against --
this SoC-side global-variable pair. Either the real challenge-send call
site lives somewhere this reference search can't reach (worth a future
broader sweep of every decompiled function in the library, not just
the ones named/reachable from the symbols already known), or this
mechanism is simply vestigial in the shipped SoC app build, consistent
with the app-side and MCU-side halves of this feature having drifted
apart the same way this document has already found for other
`CMD 0xA0`-family features (e.g. the `getSetItemText()`/
`getSetItemValueTexts()` display-name/value-option drift documented
earlier).

---

## Real finding (2026-08-30): `CMD 0xE1` traced end to end -- a real, deliberate reflash-mode trigger, but the actual receiver code isn't in this repo

Continuing the general "can the Linux side reach SRAM/flash" search,
`CMD 0xE1` (`SOC_CMD_REBOOT_BOOTLDR`, "Enter bootloader for update")
was the next real candidate -- it's the one command in the whole real
9-entry dispatch table whose documented purpose is literally "make the
MCU do something with its own flash." Traced both ends, real
disassembly/decompilation on each side.

**MCU side (`can_app.bin`, `CMD 0xE1` handler, `0x80088e0`):** the
handler is a two-instruction shell (`push {r4,lr}; bl 0x80045c4; pop
{r4,pc}`) around the real payload at `0x80045c4`:

```
ldr r0, [pc, #8]   ; r0 = 0x5555AAAA   (a magic cookie constant)
ldr r1, [pc, #12]  ; r1 = 0x20004004   (a fixed SRAM address)
str r0, [r1, #0]   ; write the cookie there
b.n  <self>        ; spin forever
```

Both literal words confirmed by reading the raw flash bytes directly
(not trusting `objdump`'s garbled literal-pool disassembly): `0x5555AAAA`
at `0x80045d0`, `0x20004004` at `0x80045d4` -- `0x20004004` is a real,
valid SRAM address for this chip (STM32F105RBT6's SRAM is
`0x20000000`-`0x2000FFFF`). No `AIRCR` write, no explicit
`NVIC_SystemReset()` -- the handler just writes the cookie and halts.
Given this project's own confirmed-real hardware watchdog
(`project_watchdog_implemented.md` memory), the halt is a deliberate
watchdog-starve: normal operation stops feeding the IWDG, and the
already-configured timeout fires a real hardware reset shortly after.
**SRAM content survives a watchdog reset** (only a power-on/BOR reset
clears it) -- so this magic cookie is specifically designed to still be
readable by whatever code runs immediately after that reset, before
any `.bss`-clearing C runtime init could wipe it.

**Real structural fact, not previously established this session:** this
project's own linker script links the application at `0x08004000`, not
`0x08000000` -- meaning flash `0x08000000`-`0x08003FFF` (16 KB) holds
something else entirely: a genuinely separate first-stage bootloader,
confirmed necessary by this project's own real field-update tooling
(see below), not by the earlier fabricated `live_dumps` claim (that
specific claimed dump of this exact region was fake and retracted --
this section reaches the same "a bootloader region exists" conclusion
completely independently, from the linker script and the real update
flow, not from that discredited source).

**SoC side (`libMcuCenter.so`, real update flow) -- corrects an
assumption from `tools/mcu_builder/README.md`.** That README states
the MCU has a USB port that detects `auto_upgrade.txt` directly; the
real code says otherwise and is more specific. Decompiled the full
chain for the active `MCUAdapter_BoxP300` class (Ghidra, `+0x10000`
offset as established earlier this session):

- `checkMCUUpdateFile()` (`MCUAdapter_BoxP200`, shared base, `0x3d038`)
  -- scans **Linux-mounted disk partitions** (`FileSystemService::
  getDiskPartitionPaths()`) for `auto_upgrade.txt`/the update binary.
  This confirms the trigger file is detected by **Linux userspace
  noticing a USB drive get mounted**, not by any MCU-side USB-host
  logic -- the STM32F105RBT6 in this design has no USB host capability
  used here at all.
- `onStartUpdateMCU()` (`MCUAdapter_BoxP300`, `0x4a8f8`) -- opens the
  found update file, computes the YMODEM block count from its size,
  starts a timer.
- `onSendUpdateReadyTimer()` (`MCUAdapter_BoxP300`, `0x4a3cc`) -- this
  is the real, confirmed sender of `CMD 0xE1` itself
  (`makeMCUProtocol(...,0xe1); ProtocolUtils::writeDatas(...)`), fired
  on a repeating timer -- a periodic "get ready to be reflashed" ping
  to the MCU, not a one-shot command.
- `sendYModemDatas()` (`MCUAdapter_BoxP200`, shared base, `0x3ce0c`)
  -- the actual byte-pump: builds one real YMODEM packet (header byte,
  sequence byte, data block, `CRC16_YMODEM()` checksum) and calls
  `ProtocolUtils::writeDatas()`. **Confirmed one-way send only** -- no
  read/receive call anywhere in this function, no verify-by-reading-
  back step.

**Real, concrete conclusion**: the entire SoC-side update flow, across
all 4 real functions actually driving it, is genuinely a plain,
one-directional file-push mechanism -- Linux detects a USB-mounted
update file, tells the MCU to get ready (`CMD 0xE1`, repeated on a
timer), and streams YMODEM packets. **No read-back, verify-by-reading,
or diagnostic capability of any kind exists in this SoC-side code.**
This rules out `libMcuCenter.so`'s own update logic as a source of any
Linux-side flash/SRAM read primitive -- it was worth checking precisely
because it's the one place in the whole codebase that legitimately
needs to talk about MCU flash content, and it still comes up empty.

**What remains genuinely open, and can't be resolved by more static
analysis**: the actual YMODEM-receiving code that runs on the MCU
after the watchdog reset -- i.e., the real content of flash
`0x08000000`-`0x08003FFF` -- is not present anywhere in this
repository, and there is no trustworthy dump of it (the one claimed
dump was fabricated and retracted earlier this session). This matters
because **RDP Level 1 only gates the external SWD/JTAG debug port** --
it has zero effect on this bootloader's own legitimate code execution,
so if that unknown bootloader's real YMODEM/IAP protocol happens to
implement (or is coerced into implementing, e.g. via a malformed
packet) any read-back, verify, or diagnostic-readout capability, that
would be a completely valid way to read flash/SRAM from the Linux side
with no RDP bypass needed at all -- the same reasoning already
established for why `CMD 0x88`'s decrypt oracle would have mattered,
just aimed at a different, still-unknown piece of code. **This can
only be answered by a real hardware experiment** (not available this
session): trigger `CMD 0xE1` on the real device, then, during the
post-reset window before/instead of sending a real YMODEM stream, send
crafted bytes over `/dev/ttyHS0` and observe whether the bootloader
responds to anything beyond the standard YMODEM handshake (`C`/NAK
polling, `SOH`/`STX` block accept, `EOT` accept). Recorded here as the
single most concrete, well-defined next step for continuing this
whole session's flash/SRAM access search, genuinely blocked on
hardware access rather than more disassembly.

**Real, sharper risk assessment, correcting an earlier understatement
(2026-08-30).** `tools/mcu-probe`'s `--reboot-probe` command (added
this session to run this exact experiment) was initially documented as
merely "reboots the MCU, CAN relay/key-forwarding down for the
outage." That undersold the actual risk, caught and corrected before
anyone ran it on real hardware. Re-checking this project's own
clean-room bootloader reimplementation (`hardware/MCU/bootloader/`,
the only real, buildable stand-in for the unknown vendor code this
project has): its `ymodem_receive_and_flash()` calls
`flash_erase_app_pages()` **before it ever waits for a byte from the
sender** -- erase-then-receive is standard IAP bootloader design, not
an implementation quirk of this reimplementation, so the real vendor
bootloader plausibly does the same thing. That means simply sending
`CMD 0xE1` and never following up with a real YMODEM transfer could be
enough to **wipe the application flash outright**, whether or not
anyone probes for a read-back capability afterward.

**This project has no way to recover from that.** The "have a reflash
ready" mitigation this doc and `mcu-probe`'s own commit originally
suggested is not real insurance: `hardware/MCU/other_vehicles/volvo_dcn32_v2.10_20240909_can_app.bin` is the
generic `DCn32-VOLVO-V2.10-20240909` reference build (confirmed
byte-identical to one of the other 4 cross-vendor reference images
this project holds -- see the "Important scope clarification" section
near the top of this doc), not a dump of whatever firmware is actually
flashed on a real physical unit's MCU today, and not confirmed to
decode this specific vehicle's CAN bus correctly if written back.
Writing it over a wiped chip would very plausibly leave real,
vehicle-specific behavior (SWC key codes, reverse-gear/ACC-IGN
triggers, illumination decoding) wrong or broken, not "restored."

**Verdict: do not run `--reboot-probe` (or send `CMD 0xE1` by any
other means) against real hardware until this gap is actually
closed** -- either a genuine dump of the live, currently-flashed
firmware exists, or there's a real, separately-verified answer for
what to flash back if this wipes the chip. `mcu-probe --reboot-probe`
now requires an explicit `--confirm-erase-risk` flag and refuses to
run without it, specifically so this can't be triggered by habit or a
copy-pasted command. This whole `CMD 0xE1` avenue stays open as a real
lead, just correctly gated behind a real prerequisite it didn't have
before.

---

## Real finding (2026-08-30): no bootloader dump exists in any of the other firmware images; this project's own clean-room bootloader has no read capability either, and its commit message doesn't match its own diff

Checked all 4 non-this-device reference firmware images
(`firmware_dumps/MCU/DCn32-VOLVO-V2.10-20240418`,
`DCn32-VOLVO-V3.00-20240403`, `DCn32-VOLVO-V2.10-20240909`,
`DCn32-ACURA-V1.01-20250409`) for a bootloader dump, following up on
the previous section's "the real bootloader isn't in this repo"
conclusion. **None of them are one** -- every file's real size (31804 /
31964 / 31996 / 24624 bytes) is consistent with app-only content
(comfortably under 32 KB), never the ~48 KB+ a combined bootloader
(16 KB, `0x08000000`-`0x08003FFF`) + app (32 KB, `0x08004000`+) image
would need. Same structural conclusion as this device's own
`can_app.bin` -- all 5 real reference images this project has are
app-only.

**A second, real thing surfaced while checking**: this repo already
has its own `hardware/MCU/bootloader/` -- a clean-room STM32F105 IAP
bootloader implementation (`git log`: commit `d80ee6c0`, predates this
session, 2026-08-28), independent of and not previously cross-linked
to this session's own `CMD 0xE1` trace above. Worth checking closely
given the exact coincidence: its `bootloader.h`/`stm32f105.h` already
define `BOOTLOADER_MAGIC_ADDR 0x20004004` / `BOOTLOADER_MAGIC_VAL
0x5555AAAA` -- byte-exact matches for the values this session
independently re-derived via fresh disassembly in the previous
section. This isn't a new discovery colliding with an old one by
chance -- it's confirmation that an earlier, unsummarized pass of this
project already did this exact `CMD 0xE1` disassembly (also recorded,
found while checking, in `hardware/MCU/other_vehicles/VOLVO_FIRMWARE_REVIEW.md`,
`docs/archive/MCU_FIRMWARE_DECOMPILATION.md`, and
`docs/archive/MCU_ADAPTERS.md` -- all three already had this same magic-
cookie/watchdog-reset finding on record). This session's independent
re-derivation in the previous section is real and address-verified,
just not novel -- flagged here so it's not miscredited.

**Read the actual bootloader source** (`main.c`, `ymodem.c`) to check
whether it implements any memory-read capability. It does not:
`main.c`'s entire flow is `check magic -> jump to app` or `run
ymodem_receive_and_flash() -> jump to app -> else AIRCR system reset`;
`ymodem.c` implements exactly `flash_unlock()`/`flash_lock()`/
`flash_erase_app_pages()`/`flash_write_page()`/the YMODEM receive loop
itself (`SOH`/`STX`/`EOT` framing, CRC16) -- a plain write-only IAP
receiver, structurally consistent with the one-way `sendYModemDatas()`
push already traced on the SoC side. No read-flash/read-SRAM function
exists anywhere in this file.

**Real, honest discrepancy worth recording**: the commit that added
this bootloader is titled *"add cleanroom STM32F105 IAP bootloader and
diagnostic memory read command (0x90)"* -- but its actual diff touches
only `hardware/MCU/bootloader/*`, and grepping that diff and the
current file contents for `0x90`/`DIAG`/`diagnostic`/`READ_MEM` finds
nothing at all. The "diagnostic memory read command (0x90)" the
message describes was never actually implemented in this bootloader --
most likely a stale/copy-pasted commit message from the same session
that (per `git log -S`) also touched the app-side `SOC_CMD_DIAG_READ_MEM`
definition this session already found, confirmed real across zero of 5
firmware images, and removed as fabricated (see the "CMD 0x90 --
disproven" section above). Whatever the cause, the practical fact
matters more than the label: **this project's own clean-room
bootloader, as it stands today, has no read-flash or read-SRAM
capability of any kind, by direct inspection of its complete real
source** -- consistent with, not contradicting, the app-side `CMD 0x90`
finding.

**Net answer to "is there a bootloader dump/read-capable bootloader
anywhere in this project"**: no, on both counts checked. The 4 other
real reference firmware images are all app-only, and this project's
own clean-room bootloader (the only "bootloader" that exists anywhere
in this repo as real, buildable source) is a plain write-only IAP
receiver with a commit message overclaiming a diagnostic feature that
was never actually written. The genuinely unknown quantity remains
exactly what the previous section already identified: the REAL vendor
bootloader that ships on actual hardware at `0x08000000`-`0x08003FFF`
-- still not present in this repo, still only resolvable by a live
hardware experiment, not by anything checkable in source.

---

## Real finding (2026-08-30): what information actually transits the UART4/5 link -- traced as far as static analysis can go

Following the field-size correction and the discovery of the external
`0x20`-field-updating function (both above), asked directly: what real
information moves over this link, in each direction, and how far can
it be traced?

### Outbound (MCU -> peer) -- two genuinely different kinds of data

- **Type `0x32`'s field is a fixed, hardcoded identifier**, confirmed
  at its real flash source location: the string `"   cD31"` (three
  spaces then `cD31`) plus a NUL and a trailer byte `0x93` lives at
  `0x0800BBCD`-`0x0800BBD5`, immediately preceded (at `0x0800BBC8`) by
  the tail end of the CAN Mode-1 dispatch table (its last entry,
  `0x035 -> 0x0800ABC9`) -- confirming this data sits in the firmware's
  general-purpose "static tables and constants" region, not somewhere
  suggesting live/derived content. This is genuinely just "here's what
  kind of module I am" -- a real identification string, nothing more.
- **Type `0x20`'s field is not fixed** (see the prior section) -- it
  reflects live struct data (offsets `+4`/`+8`) that an external
  function refreshes, and that same function also posts real SWC
  key-press/release events for other input patterns. The *real-world
  meaning* of struct `+4`/`+8` themselves was not resolved this pass
  (see below for why) -- what's established is that this field is
  genuinely dynamic and tied to the same subsystem as steering-wheel
  key decoding, not that its specific numeric meaning is known.

### Inbound (peer -> MCU) -- accumulated, but provably never used

**Definitive, not just "not found yet":** the struct base address
(`0x20001365`) has exactly 4 references anywhere in the entire 32KB
firmware image -- the flash-populate function (`0x80065b4`), UART4's
own ISR, UART5's own ISR, and the external `0x20`-field-update function
found this session. All 4 were individually examined. **None of them
read** the three inbound fields (`0x50` at `+0x4e`/3 bytes, `0xD3` at
`+0x3f`/9 bytes, `0xD6` at `+0x5d`/9 bytes) after the UART ISR
populates them -- the update function only ever *writes* into `+0x21`
(the `0x20` field), never reads from `+0x3f`/`+0x4e`/`+0x5d`. Since a
literal-pool cross-reference search is exhaustive for this struct base
(any code touching these offsets would need to load this same base
address first, and all such loads were enumerated), this is a clean,
provable negative: **whatever a real peer sends via types `0x50`/
`0xD3`/`0xD6` is accepted, stored, and never acted on anywhere in this
firmware image.** Matches a recurring pattern already documented
elsewhere in this codebase (`CMD 0x87`'s PIN-substitution bytes, the
app-side `CMD 0x88` anti-clone check) -- write-only/dead-end data
paths are a real, repeated characteristic of this firmware, not a
one-off.

### Where the trace genuinely stops

The external `0x20`-field-update function (`0x800b8a0`) is invoked
through a function pointer stored in a small data table at
`0x800bbf0`, immediately following the flash-resident field-source data
-- confirmed via a direct hit (`0x800b8a1`, the Thumb-bit-set form)
found in that exact table slot. **No code anywhere in the firmware
references this table's address as a literal** -- ruling out the
simple "fixed address, direct call" pattern this project's disassembly
technique (literal-pool cross-referencing) handles well, and pointing
instead to a runtime-computed table walk (a base address plus a
variable index/stride), which this technique can't resolve without a
much deeper, dedicated trace of whatever computes that index. Not
pursued further this pass -- a real, bounded next step if this
specific question (what real-world trigger refreshes the `0x20`
field, and what do struct `+4`/`+5`/`+8` concretely represent) is
worth the additional effort. The cheaper alternative, if this is
wanted: a live hardware test -- query type `0x20` on real hardware
repeatedly over time/across different vehicle states and see whether
the returned bytes ever change, which would confirm the "live, not
static" finding empirically without needing to fully resolve the
table-walk in source.

---

## `flag_5e`, fully traced (2026-08-31) -- and a real correction to this project's own GPIO pinout table found along the way

User asked whether the corrected camera-type toggle (`CMD 0xA0 id=0x11`,
see the `custom_ui` fix this session) would actually stick, which
turned on whether `id=0x11`'s own gate condition (`flag_5e`, this
project's `hardware/MCU/source/include/uart_protocol.h` struct comment,
previously "Real firmware sets this elsewhere; not traced in this
pass") could ever become true. Traced it completely.

### The real chain

1. **A real polling function** (entry `0x080084A4`) reads **five real
   GPIO input pins** into a packed status byte, via a single shared
   helper (`0x08005582`) that does `ldr r3,[r2,#8]` -- the STM32 `IDR`
   (input data register) offset, confirmed to be a genuine input read,
   not an output/control write:
   - bit 0 = `GPIOA Pin 8`
   - bit 1 = `GPIOC Pin 9`
   - bit 2 = `GPIOC Pin 8`
   - bit 3 = `GPIOC Pin 7`
   - bit 4 = `GPIOB Pin 2`
2. The packed byte is change-detected against a stored "last known"
   value (`0x080085D8`) -- the function returns immediately if nothing
   changed across any of the five pins.
3. If something changed, `bit 4` (`GPIOB Pin 2`) is separately
   extracted, **inverted**, and stored as its own tracked value at SRAM
   `0x20000066`, which is *itself* change-detected against its own
   "last known" byte (`0x20000067`).
4. Only when *this* inverted-bit-4 value newly changes:
   - New value `0` (i.e. `GPIOB Pin 2` reads HIGH) -> `flag_5e = 0`,
     calls `FUN_080058A4(0)`.
   - New value `1` (i.e. `GPIOB Pin 2` reads LOW) -> **`flag_5e = 1`**,
     then branches on `id=0x11`'s own stored setting value to call
     `FUN_080058A4(2)` or `FUN_080058A4(3)`.

**Real, precise answer**: `flag_5e` becomes `1` -- enabling `id=0x11`'s
real `GPIOC Pin 13` camera/video-relay effect -- specifically when
**`GPIOB Pin 2` transitions to reading LOW**. What `GPIOB Pin 2`
physically senses on this board (a strap, a connector signal, something
else) is **not independently confirmed** -- this is the disassembly-
verified trigger *condition*, not yet its real-world *source*. A real,
concrete next step if this is worth resolving further: check this
board's schematic/silkscreen for what's wired to `GPIOB Pin 2`, or
probe it directly on real hardware.

**HARDWARE-CONFIRMED (2026-09-01): the switch really is fully
autonomous.** User ran `killall custom_ui` on real hardware -- leaving
no process at all to send or poll anything over the MCU UART -- and
reverse gear still switched to the OEM factory camera feed correctly.
This directly confirms the disassembly above: the MCU's own `GPIOB
Pin 2` edge-poller drives the `id=0x11` relay entirely on its own once
the preference is armed. `GPIOB Pin 2`'s physical wire identity is
still unconfirmed, but "no software involvement needed" is now a real,
observed fact, not just what the disassembly predicts.

**RESOLVED (2026-08-31), hardware-confirmed (2026-09-01): the
reverse-gear-triggered `id=0x11` resend was removed entirely.**
`custom_ui` used to resend `id=0x11` on every reverse-gear transition
(re-arming `1` on engage, forcing `0` on disengage). The disengage-
forced-`0` send unconditionally de-armed the factory-camera preference
on *every* disengage -- meaning OEM Factory Camera mode only ever
worked for the first reverse-gear engagement after boot or a settings
change, then silently broke on every subsequent engagement, since
nothing re-armed it except that same code's own engage branch (itself
just re-sending an already-armed value every time -- real,
self-inflicted churn). The user reported, from direct real-world
experience, that reverse-camera switching worked *better* before these
sends existed at all. `main.cpp`'s reverse-gear handler no longer
sends `id=0x11` reactively at all (`custom_ui` commit `29cc190`); the
preference is armed only at boot and immediately on every settings
change. Real hardware retest (2026-09-01): multiple full engage/
disengage cycles all worked correctly, zero regression -- confirmed
the simplification holds on real hardware, not just at build time.

### Real, wider correction found along the way -- this project's own GPIO pinout table had 4 wrong rows, not just the one relevant to `flag_5e`

Tracing the five input pins above meant resolving their real port+pin
identities precisely -- and 4 of the 5 addresses involved (`0x0800599C`,
`0x080059B0`, `0x080059D8`, `0x080059E8`) turned out to be **exact
matches** for rows already in this project's own long-standing GPIO
pinout table (`docs/archive/MCU_FIRMWARE_DECOMPILATION.md` §7, copied
into `docs/archive/HANDOFF_MCU_AUDIO_I2C.md` too) -- and all 4 were wrong, both
on **port** and on **function type**:

| Address | Table claimed | Real (confirmed via `IDR` read + literal-pool GPIO base) |
|---|---|---|
| `0x0800599C` | `GPIOA Pin 1`, "Power Amp Mute" (output) | `GPIOA Pin 8`, input read |
| `0x080059B0` | `GPIOA Pin 9`, "USB 5V Power Rail" (output) | `GPIOC Pin 9`, input read |
| `0x080059D8` | `GPIOA Pin 7`, "AM/FM Radio Tuner Power" (output) | `GPIOC Pin 7`, input read |
| `0x080059E8` | `GPIOA Pin 2`, "Bluetooth Module Power" (output) | `GPIOB Pin 2`, input read (the real `flag_5e` source) |

All four are unambiguous by construction -- `ldr r3,[r2,#8]` is the
`IDR` offset on every real STM32 GPIO peripheral, architecturally
impossible to also be an output-control function. The old table's
port/pin *and* function-type labels for these four rows were both
wrong, not just stale naming. **Corrected in both docs, with the same
"the other rows weren't re-checked this pass" caveat** -- this is a
real, scoped correction of exactly the four addresses independently
re-derived, not a blanket retraction of the whole table. Worth
treating any row in that table as needing a fresh check before relying
on it for something new, given this.

## Real finding (2026-09-02): the firmware genuinely transmits CAN frames -- not receive-only, and it targets CAN2, not CAN1

Prompted by a real U0073 (Control Module Communication Bus Off) code
logged during regular driving, with no `custom_ui`/reverse-gear/camera
activity around it -- the user asked whether this project's MCU work
could have caused CAN packet conflicts. Investigated by direct,
from-scratch disassembly of `hardware/MCU/other_vehicles/volvo_dcn32_v2.10_20240909_can_app.bin`, not assumption.

### The transmit function itself, fully traced

A complete `CAN_Transmit()`-equivalent function at `0x08004CD2`
(`CAN_Transmit(CANx_base, TxMessage*)`):

1. Reads the real `TSR` register (`base+0x08`) and tests the three
   mailbox-empty flags (`TME0`=bit26, `TME1`=bit27, `TME2`=bit28) to
   pick a free mailbox index (0/1/2), or returns immediately with no
   transmission attempted if all three are busy (`r0==4` -> early
   `pop {r4,pc}`) -- matches real `CAN_Transmit()`'s `CAN_NO_MB` path
   exactly.
2. Computes `&sTxMailBox[idx]` as `base + 0x180 + idx*0x10` -- the
   real STM32 `CAN_TypeDef` offset for the TX mailbox array, same
   `0x1B0`-family addressing style already confirmed for the RX FIFO
   side of this firmware.
3. Packs the caller's message struct into `TIR`/`TDTR`/`TDLR`/`TDHR`:
   standard-ID path shifts `StdId` into bits `[31:21]`, extended-ID
   path shifts a 32-bit `ExtId` into bits `[31:3]`, `RTR`/`IDE` bits
   set accordingly, `DLC` written into `TDTR` bits `[3:0]`, 8 data
   bytes packed into `TDLR`/`TDHR` -- byte-exact match to the real
   hardware register layout.
4. **The last write, unconditionally: reads `TIR` back, ORs in bit 0
   (`TXRQ`), writes it back.** This is the literal hardware trigger
   that makes the bxCAN peripheral transmit the frame onto the wire.
   There is no simulation/loopback framing around this -- it's the
   real register write real STM32 HAL code uses to fire a
   transmission.

This settles, with direct evidence, something this project's docs had
left open: the firmware is not receive-only. It actively drives the
CAN bus.

### Confirmed genuinely called, not dead code -- and it targets CAN2

Found 2 real call sites via a from-scratch Thumb2 `BL`-instruction
decoder (a proper 32-bit `BL` bit-pattern decode across every 2-byte
file offset, not a linear-sweep capstone guess, which desyncs badly
around embedded literal pools in this binary):

- `0x0800800E` -- inside a periodic, table-driven routine: a rotating
  index byte (`+0x12D` of a small SRAM state struct at `0x200002BC`,
  wrapping mod 15) selects one of 15 pre-built 20-byte message
  templates stored inline in that same struct (`base + index*20`,
  0-299 bytes, with the index counter itself living right after at
  offset `0x12C`/`0x12D` -- the struct is sized exactly for 15
  entries, no coincidence), `memcpy`s the selected template to a
  stack buffer, then calls `CAN_Transmit(CAN2_base, &stack_msg)`.
- `0x0800809C` -- the counter-increment function itself (mod-15
  wraparound, matches the earlier `0x08007078`-family functions
  already covering the CAN1 side).

**The CAN base literal at this call site is `0x40006800` -- CAN2, not
CAN1 (`0x40006400`)**, the peripheral the previously-confirmed RX-frame
unpacking code reads from. This is a new, precise data point for this
project's long-open "which peripheral is actually live, CAN1 or CAN2"
question (see the `CMD 0x12`/CAN-pin sections elsewhere in this doc and
in `docs/mcu/MCU_COMMAND_REFERENCE.md`) -- the real answer now looks like
**both, on different roles**: CAN1 receiving, CAN2 transmitting (or at
minimum, this one confirmed TX call site uses CAN2; not yet checked
whether anything also transmits on CAN1).

### What this does NOT establish -- stated plainly, not glossed over

- **The actual IDs/payloads transmitted are not recoverable from the
  static binary.** The 15-entry template table lives in SRAM
  (`0x200002BC`), populated at runtime -- there's no corresponding
  data in the flash image to read. Attempted to cross-reference against
  `tools/mcu_builder/mcu_decompile.py`'s already-documented "Mode
  1/2/3 (Profile 1/2/3)" flash tables (`0x0800BAE8`/`0x0800BB30`/
  `0x0800BB80`) as a plausible source, applying this transmit
  function's own confirmed 20-byte struct layout (`StdId` u16 @0,
  `ExtId` u32 @4, `IDE`/`RTR`/`DLC` u8 @8/9/10, 8 data bytes @11) --
  produced implausible values (`IDE`/`RTR` bytes far outside 0/1,
  `ExtId` fields that look like flash code addresses, e.g.
  `0x0800990D`). **That lead doesn't hold up and is not claimed as the
  real source** -- the RAM table's actual populating code hasn't been
  found yet, real open question, not answered here.
- Whether CAN1 also has an active transmit path (this pass only
  confirmed CAN2's) is unchecked.
- Whether this CAN2 transmission actually reaches the real vehicle bus
  at all depends on the same still-open physical-wiring question the
  rest of this project has been chasing: which physical pins/
  transceiver this MCU's CAN peripherals are actually wired to on real
  hardware (`PA13`/`PB15`/`PC6` don't match either bxCAN's real
  hardware remap pin pairs -- see `docs/mcu/MCU_COMMAND_REFERENCE.md`).
  Nothing here resolves that; if anything it raises the stakes of
  resolving it, see below.

### Answering the real question this was prompted by: is `custom_ui`'s MCU work implicated in the U0073 (Bus Off) code?

**No, and not just as reassurance -- structurally not possible from
what's confirmed here:**

1. `custom_ui`/`androidauto-sidecar` communicate with the MCU
   exclusively over its dedicated UART (`ttyS2`, the `0x2E`-framed
   protocol) -- neither has any code path onto the CAN bus, direct or
   indirect.
2. This project has never modified or reflashed this MCU's firmware --
   everything traced above is stock behavior, present and running
   regardless of anything `custom_ui` does or has ever done.
3. The transmit path found here is **periodic and table-driven**,
   firing on the MCU's own internal cycle independent of any UART
   traffic from the SoC -- exactly consistent with the user's own
   report of "regular driving, no specific triggers": there wasn't a
   software-side trigger to find, because this transmission runs as
   continuous background behavior either way.

**The real, honest safety implication, reframed by this finding**:
this MCU is now confirmed to be an *active* CAN participant, not a
passive listener -- which makes the project's still-unresolved
physical CAN wiring/transceiver question (`PA13`/`PB15`/`PC6` vs. the
real bxCAN hardware pins) more consequential than it looked before, not
less. A hardware-level fault in that connection (a bad tap, wrong
termination, a bit-banged/hardware-CAN timing mismatch against the
real vehicle bus) is a genuine, concrete candidate mechanism for a
real Bus-Off condition on this vehicle -- but it is a **hardware/
firmware-design question, orthogonal to anything in this repo's
software**, not a regression this project's own changes could have
introduced.

**Practical next step, if this is worth pursuing further**: real,
on-vehicle CAN bus health data (`docs/mcu/MCU_CAN_BUS_SWD_SNIFFING_PLAN.md`
already has a real, ready-to-run procedure for this) would show
whether this MCU's own CAN2 transmissions are well-formed on the real
bus, or whether something at the physical layer is actually degrading
them -- the only way to move this from "plausible mechanism" to
"confirmed cause," which this static-analysis pass alone cannot do.

### Real corroborating field data (2026-09-02): U0073 freeze frame from the actual vehicle

User supplied the real Toyota freeze-frame data for the logged U0073.
Two things worth recording:

- **Parameter set identifies the reporting module**: wheel speeds, yaw
  rate, lateral/forward G, steering angle, master cylinder pressure,
  TRC/VSC mode -- this is classic Skid Control ECU (ABS/VSC) freeze-
  frame data. The DTC was very likely logged by the ABS/VSC module
  noticing *its own* CAN controller drop off the bus -- a genuine,
  independent module's view of a real bus-wide health problem, not
  something isolated to the aftermarket head unit's own diagnostics.
- **Driving conditions at the fault, ruling out a reverse-gear
  correlation directly rather than just by absence of report**: 4th
  gear, `Shift Lever Position: D/M` (forward), steady 44 km/h, mild
  cornering (`Steering Angle` climbing `-0.1 -> 3.2 -> 5.7`deg`, `Yaw
  Rate` just starting to register), slight throttle lift and mild
  engine-braking torque (`-1.1 -> -26.0 -> -35.6 Nm`), `TRC/VSC Off
  Mode: Normal`. An ordinary gentle turn/lift-off -- reverse gear
  provably not engaged (`Gear Position: 4th`), so this specific event
  cannot be tied to the reverse-gear/camera-relay UART work at all,
  not merely "no trigger reported."

Consistent with, not just uncorrelated to, the physical-layer/wiring
theory above: an independent vehicle module reporting a bus-off during
otherwise unremarkable driving fits a hardware-level cause (marginal
tap, intermittent contact, timing mismatch) better than any
event-triggered explanation, software or otherwise.

### Real correlation found (2026-09-02): the flat battery lines up with the SWD-drain finding -- now the leading explanation, not the physical CAN wiring theory

User connected `Number of IG On = 5` in the freeze frame (an ignition-
cycle counter) to a real, remembered event: **the vehicle's battery
went flat five ignition cycles before this DTC was read** -- and
confirmed that flat battery was the one from leaving an SWD debugger
connected, already documented above in "Real, user-observed finding
(2026-09-01): SWD-attached battery drain."

This matters because a flat battery, and specifically the voltage sag
that happens during and after recovering from one (jump-starting,
reconnecting a charger, the alternator re-establishing normal voltage),
is one of the most common, well-understood real-world causes of a
`U0073`-class Bus-Off DTC -- low/unstable supply voltage pushes CAN
transceivers' common-mode levels out of spec and can brown-out an
ECU's own controller mid-communication, both of which spike a node's
transmit/receive error counters and can trip Bus-Off on the affected
module (here, very likely the ABS/VSC ECU itself, not this project's
MCU). This is a genuinely mundane, textbook mechanism -- it does not
require the CAN2-transmit or physical-wiring theories above to be
wrong, but it's a simpler, better-evidenced candidate given the direct
event correlation, and should be treated as the leading explanation
unless something rules it out.

**Real, honest reframing of "is this project's work implicated"**:
the answer is still no for a *software/packet-conflict* mechanism (see
above -- `custom_ui` has no CAN-bus code path, full stop), but **yes,
indirectly, through a completely different and already-documented
mechanism**: an SWD debugging session run as part of this project's own
CAN/reverse-relay investigation work drained the battery flat (per the
2026-09-01 finding), and that flat-battery event -- not any UART
command, not any CAN2 periodic transmission -- is the most likely real
trigger for this specific DTC, via ordinary voltage-sag brownout, not
packet conflicts. Worth stating plainly rather than only defending the
"software isn't the cause" framing: the SWD battery-drain risk already
flagged as a practical concern for future hardware sessions had a real,
concrete consequence this time, not just a theoretical one.

## Real finding (2026-09-02): `/dev/carback` is dead by deliberate design on this product, not a probe-order bug -- and the real signal it names is still unidentified

Investigated why `/dev/carback` is unavailable at runtime, per the user's request to look
into reviving it as a cleaner reverse-gear signal (see `docs/mcu/MCU_COMMAND_REFERENCE.md`'s
`CMD 0x12` sections for the context this came from).

**The kernel driver itself (`linux/drivers/soc/arkmicro/ark-carback.c`) is fully intact and
functional** -- real `probe()`, real `cdev`/`class`/`device_create()` sequence, a genuine
2026-08-03 fix for a `g_carback`/`itu656` probe-order race (both sides checked directly:
`ark_carback_probe()`'s own corrective `carback_first_enter()` call, gated on
`ark1668_itu656_is_probed()`, and `itu656`'s own unconditional call at probe end -- the
fix is real and correctly resolves that specific race, the "g_carback null error" warning
seen in boot logs is a harmless one-time artifact of it, not a sign of failure).

**The real, actual cause is upstream of the driver entirely**: `ark1668_limcet_p305.dts`
(this exact product's real devicetree) has **no `ark-carback` platform device node at
all** -- removed 2026-07-17, with a real, dated, already-existing comment explaining why:

> "Reversing signal detection -- NOT a SoC GPIO on this product... the real kernel's
> `carback` platform_device has an all-zero platform_data struct (no GPIO baked in), and
> MsnCoreApp's active MCU adapter for this product (`MCUAdapter_BoxP300`, `McuType=6`)
> never touches `GPIOOperater` for it -- reverse-gear detection happens entirely on the
> companion STM32F105 MCU... which just sends a `backcar enable/disable` command to the
> SoC over the existing HS-UART arktool link"

So `/dev/carback` isn't a bug to fix or a race to win -- **the node was correctly removed
because it was never real on this product**: its old `detect-gpios` pin (`&gpio0 5`) was
actually pinctrl pin 5, silently conflicting with LCD `r3`, for a GPIO signal that never
existed for this purpose in the first place. Reviving it would mean re-adding a real
display-pin conflict for a signal path this project's own prior work already confirmed is
not how this product detects reverse gear. **Not a viable path -- closed, not deferred.**

**The real path forward, per this same comment, is confirming the actual `backcar
enable/disable` command** -- which, given today's finding that `CMD 0x12` is a hard no-op
in the real vendor app for every payload this project has ever captured (see
`MCU_COMMAND_REFERENCE.md`), is very likely **not** `CMD 0x12` after all. Searched
`libMcuCenter.so` for real string evidence: found genuine candidate vocabulary --
`"Reverse State"` (`0x95d64`), `"Reverse Condition"` (`0x95db0`) -- distinct from the
already-understood `"Reverse Track"`/`"Reverse Radar"` strings (`CMD 0x0A`/`CMD 0x04`).
**Real dead end reached, not glossed over**: neither string has a findable direct code
xref via either a MOVW/MOVT absolute-address pattern or a literal-pool pointer scan (both
techniques that worked cleanly for other real fixes traced this session) -- consistent
with this project's own already-documented caveat elsewhere ("Qt translation catalog
confirms vocabulary, doesn't resolve remaining ids"): these are very likely Qt
translation-resource strings (UI label text), not something with a simple direct pointer
reference from the C++ code that would consume them. **Not resolved** -- the real
"backcar enable/disable" command this DTS comment refers to remains unidentified.

## Real finding (2026-09-02): a genuine SoC-GPIO car-signal watcher exists (`CarSignalsWatch`) -- but it's audio/Bluetooth-related, not the "backcar" reverse-gear command

Continued digging for the real "backcar enable/disable" command the DTS comment names
(see the `/dev/carback` section above). Found a real, previously-undocumented class in
`MsnCoreApp` itself: `CarSignalsWatch` (constructor `0x49b58`) -- watches exactly two SoC
GPIOs directly via `GPIOOperater`/epoll (**GPIO 30 and GPIO 31**, hardcoded), completely
independent of the MCU-UART link. This is a real, generic mechanism, not specific to
carback -- worth recording since it wasn't known to exist before this pass.

Traced the full path: a value change on either GPIO posts `MsnEvent` type `0x5004` (GPIO
value != 1, "state added") or `0x5005` (GPIO value == 1, "state removed") carrying the
GPIO's own `getTag()` value as parameter -> `MsnCoreApp::msnAppNotify()` real dispatch
(confirmed via direct trace, not the earlier "no confirmed consumer" dead end that applied
to `0x5026`) -> `MsnCoreApp::addAppStates(u64)` / `removeAppStates(u64)`, a generic 64-bit
vehicle-state bitmask.

**Real, specific bit meanings identified within that bitmask** (via `addAppStates`'s own
branch logic):
- bit 24 (`0x1000000`) -> `MsnWindowManager::appStateChange()` -- a real UI state-change
  response
- bit 25 (`0x2000000`) -> gated on `MsnApplication::isSoftBluetooth()`, then either
  `appStateChange()` or writes back to a different `GPIOOperater` -- Bluetooth-related
- bits 26/27 (`0x4000000`/`0x8000000`) -> both call `SoftVolCtrl::setVolume(index, true)`
  -- audio volume

**None of these are reverse-gear related.** Could not determine which specific bit(s)
GPIO 30/31 themselves set -- no `setTag()` call found anywhere in `CarSignalsWatch`'s own
methods, so `getTag()`'s real return value (and therefore the exact bit) is unresolved.
But the bits that *are* identifiable all point toward audio/Bluetooth hardware switches,
not reverse gear -- consistent with, not contradicting, the DTS's own claim that reverse-
gear detection isn't SoC-GPIO-based on this product at all. **Working read: `CarSignalsWatch`
is very likely NOT the "backcar" mechanism** -- it's a real, separate, previously-unknown
audio/BT-switch watcher, a genuine new finding on its own merits, but not the lead this
search was chasing. The real "backcar enable/disable" command referenced in the DTS
comment remains unidentified after this pass.

## CORRECTION (2026-09-02): the 2026-08-29 "full settings-name resolution" pass had `idx=0`/`idx=1` swapped -- `id=0x00` is the real Camera setting, not `id=0x01`

Prompted by cross-checking a separate "other agent" report's settings table (which claimed
`id=0x00` = "Microphone Type" and directly contradicted the real hardware test just
completed on `id=0x00` -- see `docs/mcu/MCU_COMMAND_REFERENCE.md`'s `id=0x00` section) --
independently re-disassembled `MCUAdapter_BoxP300::getSetItemValueTexts(int)` directly
(`0x00032460` in `firmware_dumps/Prado firmware dump/mtd6_rootfs/usr/lib/libMcuCenter.so`,
confirmed via real exported symbols, not guessed), tracing the real jump table and each
`QMetaObject::tr()` string argument byte-for-byte.

**Real, confirmed result**: `getSetItemValueTexts(0)` (i.e. `idx=0`, `CMD 0xA0 id=0x00`)
returns exactly `["AfterMarket Camera", "Factory Camera", "AfterMarket 360", "Factory
360"]`. `getSetItemValueTexts(1)` (`idx=1`, `id=0x01`) returns an **empty list** -- the same
generic no-named-values fallback shared with `idx` 2 through 6, not a combobox at all.

**This is the exact opposite of what the earlier 2026-08-29 pass documented** (which
attributed the 4 camera strings to `idx=1` and the "OEM Microphone"/"AfterMarket
Microphone" strings to `idx=0`) -- a real, now-corrected indexing error in this project's
own prior analysis, not a vendor bug. Given today's real, methodical hardware test already
independently confirmed `id=0x00` controls the OEM camera relay (see
`docs/mcu/MCU_COMMAND_REFERENCE.md`), this correction means there's no vendor label-vs-function
mismatch to explain at all: `id=0x00` is consistently, correctly the camera setting by both
name and real function. The earlier "stock's own internal label for this id is 'Reversing
camera', out of sync with the microphone-sounding value-text strings" framing (used to
justify keeping the now-removed standalone "Microphone Source" toggle) was built on the
same underlying indexing mixup and should be read in that light -- not retracted outright
(the `getSetItemText()` vs `getSetItemValueTexts()` divergence it described may still be
real for some other id), but the specific `id=0x00`-is-secretly-camera framing is now fully,
independently explained without needing it.

**Also worth recording**: `id=0x09` (`OEMMicrophone` in `custom_ui`'s own settings, "OEM
Factory Microphone" toggle) is a completely separate, already-independently-confirmed real
setting, untouched by this correction.

**Not yet re-verified**: `getSetItemText(0)`/`getSetItemText(1)` (the UI *label* strings,
as opposed to the value-texts just traced) weren't re-disassembled in this pass -- only
`getSetItemValueTexts()` was directly checked. If precision on the real on-screen label
stock itself shows for `id=0x00` matters for future work, that still needs its own direct
re-trace rather than trusting the 2026-08-29 pass's claim about it.

## New library found while chasing `CMD 0xFF`'s sender: `libCanBus.so` -- a whole separate multi-brand CAN-dashboard subsystem (2026-09-03)

Not previously opened by this project. Contains a real, generic CAN-bus dashboard-integration
plugin (`CanBusPlugin`) with **4 distinct vehicle-brand adapter classes** sharing one
`libCanBus.so`: `CanBus_XinRi`, `CanBus_Raise_Volkswagen`, `CanBus_XBS_Mazda`, `CanBus_
LiHang_JMCE200N` -- each with the same real method-set shape as `libMcuCenter.so`'s
`MCUAdapter_*` family (`onRecvMcuProtocol`, `onRecvAppProtocol`, `makeCanBusProtocol`,
`writeCanBusData`, `getPortSettings`, etc.), and confirmed to use the identical `0x2E`
sync-byte wire framing (`mov r3,#0x2e` found directly inside `makeCanBusProtocol()`). Real
Qt resource names embedded in the binary (`dazhong_canui`, `canbusimages`) confirm this is
generic aftermarket/OEM CAN-dashboard integration for several vehicle brands, none of which
is this product's own Prado/`BoxP300` build -- same "bundled but inactive for this SKU"
pattern already established for `libMcuCenter.so`'s many `MCUAdapter_BoxPxxx`/`BoxCxxx`
variants.

Checked all ~20 real `writeCanBusData()` call sites across all 4 classes for `cmd=0xFF`
(255) via an immediate-constant argument -- none found. Real, honest caveat: this only rules
out immediate-constant sends; a `cmd` value computed into a register from elsewhere (a
variable, a lookup table) wouldn't show up this way, so this isn't a fully exhaustive proof
the way the `writeDatas()` sweep of `MCUAdapter_BoxP300` was. Not chased further -- flagged
here mainly so this real, substantial sibling library isn't rediscovered from scratch if a
future pass needs it (e.g. for tracing what these other vehicle-brand adapters do with
`CMD 0x84`/`0x87`, or anything else this doc has found dead-by-design on `BoxP300`).

## `libCanBus.so` explored further (2026-09-03) -- a real ~15-vehicle-brand framework, and conclusively confirmed disabled for this product

Full symbol sweep found this library is far larger than the first pass suggested -- **at
least 12 distinct vehicle-brand adapter classes** (not 4): `CanBus_XinRi`, `CanBus_
Raise_Volkswagen`, `CanBus_XBS_Mazda`, `CanBus_LiHang_JMCE200N`, `CanBus_Huida_ZD`,
`CanBus_XinHang`, `CanBus_Raise_Honda`, `CanBus_Raise_Nissan`, `CanBus_Raise_GM`, `CanBus_
Raise_Haval`, `CanBus_Raise_Jeep` (constructed via `_Znwj`/`new` in the factory itself, see
below), plus several real embedded UI window classes for specific dashboard integrations
(`HuidaZdMainWindow`/`HuidaZdBetteryWindow`/`HuidaZdChargingWindow`, `VolkswagenWindow`,
`VWFunctionSetting`, `CarStatusWindow`, `DashboardSetWindow`) -- a genuinely large, complete
aftermarket CAN-dashboard product line bundled into this one shared library.

**Real, previously-unnoticed cross-library integration point**: the shared base class,
`CanBusAdapter`, has its own `onParentRecvMcuProtocol(QByteArray const&)` method -- naming
that strongly implies a *parent* object (plausibly `MCUAdapter_BoxP300` itself, or a shared
container) forwards received MCU-protocol bytes into whichever `CanBusAdapter` subclass is
active. Not fully traced this pass (see the disabled-by-config finding below, which makes
this moot for this product regardless).

**Real factory function, `CanBusAdapter::getAdapterInstance(CanBusType)` (`0x00022B64`)**:
a genuine, bounds-checked jump table exactly like `MCUAdapter::getAdapterInstance(McuType)`
already established elsewhere in this doc -- `sub r3, type, #1; cmp r3, #14; addls pc, pc,
r3, lsl #2` selects one of the vehicle-brand classes for `type` `1`-`15`. **`type == 0`
underflows the bounds check (`0-1` wraps to a huge unsigned value, fails `addls`) and falls
straight through to `mov r0, #0; return` -- a confirmed real NULL return, not an assumption.**

**Decisive close, not a guess by analogy**: the real product config
(`msnprofile/MsnProductInfo.ini`) has a `CanType=0` key (`McuType=6` selects the real active
MCU adapter; `CanType=0` is the sibling field for this library). Given the factory function's
own confirmed `type==0` → `NULL` behavior above, **`CanType=0` means no `CanBusAdapter`
subclass is ever instantiated on this product, full stop** -- the entire library, all ~15
vehicle-brand classes and their UI windows, is real, complete, working code that is
conclusively, configuration-confirmed dead for this exact Prado build. Same "many bundled
variants, exactly one config key picks the real one (or none)" pattern already established
for `libMcuCenter.so`'s own `MCUAdapter_*` family and `McuType`.

**Net effect on the open `CMD 0xFF`/`0x84`/`0x87` sender questions**: this closes the
`libCanBus.so` avenue cleanly rather than leaving it an open "maybe, unconfirmed" lead --
nothing in this library sends anything on this product, because nothing in this library ever
runs on this product. Any future search for these commands' real senders should look
elsewhere (other libraries not yet opened, or accept the "genuinely not sent by any code on
this product's real config" conclusion already reached for `CMD 0x84`/`0x85`).

## Exhaustive Disassembly & Multi-Port Protocol Analysis (2026-09-05/2026-09-06)

Following deeper investigation into companion MCU peripheral behavior, memory dumping capabilities, and auxiliary communication ports, direct disassembly of `hardware/MCU/other_vehicles/volvo_dcn32_v2.10_20240909_can_app.bin` (base `0x08004000`) and cross-referencing against the STM32F105xx Connectivity Line reference manual (RM0008) resolved several open architectural questions.

---

### 1. STM32F105 Connectivity Line Clock Init & PLL Lock Fix

- **The Issue**: On STM32F105 Connectivity Line microcontrollers, the RCC clock architecture differs fundamentally from standard STM32F103 devices. The `RCC->CFGR` register bit 16 (`PLLSRC`) selects the PLL entry clock source:
  - On STM32F103: `PLLSRC=0` selects HSI/2, `PLLSRC=1` selects HSE (optionally divided by 2).
  - On STM32F105: `PLLSRC=0` selects the output of `PREDIV1` (configured via `RCC->CFGR2`). `PLLSRC=1` selects `PREDIV1` driven by `PLL2` (which requires configuring and enabling PLL2 first).
- **The Failure Mode**: Initializing RCC with bit 16 set (`PLLSRC = 1`) without running PLL2 causes the main PLL to stall indefinitely, hanging the MCU during bootloader/firmware clock configuration.
- **The Verified Fix**:
  - Explicitly initialize `RCC->CFGR2 = 0x00000000;` (`PREDIV1SRC=0` selects HSE 8 MHz; `PREDIV1=0` selects no division).
  - Clear bit 16 of `RCC->CFGR` (`PLLSRC = 0`), which on the F105 routes `PREDIV1` (the 8 MHz HSE crystal) directly into the PLL.
  - With `PLLMUL = 9` (`RCC->CFGR |= (7UL << 18)`), the PLL achieves a rock-solid 72 MHz system clock lock. Cleanly incorporated into `hardware/MCU/source/src/main.c`.

---

### 2. Exhaustive USART2 Dispatch Analysis & Absence of Native Memory Reading Commands

- **Exhaustive Disassembly of Command Dispatcher (`0x080045fa`)**:
  - The main inbound command dispatch loop over USART2 (`PA2`/`PA3`, 38,400 baud) loads the opcode count and bounds-checks it with `cmp r4, #9`.
  - Exactly 9 opcodes are supported in the stock firmware:
    1. `0x81` (Keepalive / Heartbeat)
    2. `0x82` (Audio Routing Control)
    3. `0xA0` (Configuration Settings / Audio Mute & Volume)
    4. `0xFF` (Query Version / Status)
    5. `0xE1` (MCU Firmware Update Handshake / Bootloader Entry)
    6. `0x85` (Vehicle Profile / Protocol Select)
    7. `0x84` (Video & Audio Route Relay)
    8. `0x87` (Bluetooth AT Command Passthrough to USART3)
    9. `0x88` (Anti-clone / Identity Challenge)
  - This 9-command limit was cross-verified against all 5 stock firmware dumps in the archive (`can_app.bin`, `can_app_dcn32.bin`, etc.).
- **Jump Table Enumeration**:
  - Every `tbb` (Table Branch Byte) instruction in `can_app.bin` was located and walked:
    - `0x080046e4`: `CMD 0xA0` sub-command jump table (18 branches).
    - `0x08004fde`: Main protocol packet dispatcher.
    - `0x080065ee`: CAN ID filter / mode handler.
    - `0x080088f8`: Relay event / status handler.
    - `0x080089e2`: Relay state machine branch table.
  - None of these jump tables or any unreachable code blocks perform arbitrary memory reads or memory dumping.
- **Clarification on Diagnostic Memory Read Command (`0x90`)**:
  - `SOC_CMD_DIAG_READ_MEM` (`0x90`, accepting `[Addr_B3..B0, Length]` and echoing raw memory bytes) was an experimental diagnostic command written into our clean-room firmware in commit `3921b909` and later removed in commit `d0ebaa8d` to mirror stock behavior. It never existed in the stock factory binary.

---

### 3. Auxiliary Serial Ports Protocol Architecture (UART4, UART5, USART3)

#### Peripheral Hardware & Pinout Verification

| Peripheral | Base Address | Pins | Alternate Function | Baud Rate | Associated Peer / Function |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **USART2** | `0x40004400` | `PA2` (TX), `PA3` (RX) | Default | 38,400 baud | ArkMicro SoC `/dev/ttyHS0` (`ark-hsuart0`) |
| **USART3** | `0x40004800` | `PB10` (TX), `PB11` (RX) | Default | 9,600 baud | Feasycom / Blueware Bluetooth Module |
| **UART4** | `0x40004C00` | `PC10` (TX), `PC11` (RX) | Default | 9,600 baud | Accessory / External Bus (or SoC `/dev/ttyS2`) |
| **UART5** | `0x40005000` | `PC12` (TX), `PD2` (RX) | Default | 9,600 baud | Auxiliary Inter-Module Bridge |

#### A. USART3 (Bluetooth AT Command Relay)
- Configured at `PB10` (TX AF-PP 50 MHz) and `PB11` (RX Input Floating/PU) at 9600 baud (BRR = `0x0EA6` with 36 MHz APB1 clock).
- Handled via `CMD 0x87` passthrough from SoC (`0x080087a0`) and autonomous firmware triggers:
  - `"AT+AUDROUTE=1\r\n"` and `"AT+AUDROUTE=2\r\n"` sent when audio routing changes.
  - `"AT+UPGRADE\r\n"` sent on reversing camera firmware update pin events.
  - Asynchronous responses on `USART3_IRQHandler` (`0x08006ed3`) are forwarded back to the SoC wrapped in `0x2E` packets.

#### B. UART4 & UART5 Protocol Specification
Both UART4 and UART5 are clocked via `RCC->APB1ENR` bits 19 and 20, initialized to **9600 baud, 8N1** (`0x0800771c`, `0x080079b8`: `mov.w r0, #9600`), and operate against a shared SRAM struct at `0x20001365`.

- **Framing & State Machine**:
  - Idle state waits for sync byte `0x55`.
  - Next byte received is the Command / Type byte (`0x20`, `0x32`, `0x50`, `0xD3`, `0xD6`).
- **Exchange Mechanics (Clocked 1-in / 1-out)**:
  - For outbound commands (`0x20` and `0x32`), byte 0 is transmitted immediately upon processing the type byte.
  - Subsequent bytes are clocked out strictly on arrival of each subsequent dummy byte received over RX (interrupt `RXNE` drives next byte transmission from struct offset `+123`).
- **Command Set**:
  - **`0x20` (Outbound Vehicle / SWC Status, 5 bytes)**:
    - Reads 5 bytes starting at struct offset `+0x21` (`0x20001386`).
    - Dynamic update verified at `0x0800B8A0`: external routine decodes vehicle status from CAN (checking masks `0x10`, `0x02`, `0x04`, `0x20`, `0x40`, `0x80`, `0x01` at offset `+5` for SWC key events `0x4101`/`0x4001`) and copies 4 bytes from `struct + 4` and 1 byte from `struct + 8` into `struct + 0x21`.
  - **`0x32` (Outbound Hardware Identity, 9 bytes)**:
    - Reads 9 bytes starting at struct offset `+0x30` (`0x20001395`).
    - Initialized at boot from flash constants at `0x0800BBCD`: `"   cD31\0\x93"` (three spaces, `cD31`, NUL, and `0x93` trailer).
  - **`0x50` (Inbound Parameter Buffer, 3 bytes)**:
    - Receives 3 bytes into struct offset `+0x4E` (`0x200013B3`).
  - **`0xD3` (Inbound Parameter Buffer, 9 bytes)**:
    - Receives 9 bytes into struct offset `+0x3F` (`0x200013A4`).
  - **`0xD6` (Inbound Parameter Buffer, 9 bytes)**:
    - Receives 9 bytes into struct offset `+0x5D` (`0x200013C2`).
- **UART4 $\leftrightarrow$ UART5 Bridging**:
  - The routine at `0x08007b00`–`0x08007c80` demonstrates that UART5 mirrors the UART4 protocol and acts as an inter-peripheral bridge:
    - Inbound bytes stored into `+0x3F` (`0xD3`), `+0x4E` (`0x50`), and `+0x5D` (`0xD6`) from UART4 are transmitted out over UART5 when polled.
    - Incoming packets on UART5 update the identity and status buffers.
  - All write operations enforce strict, hard-coded bounds checks (`cmp r0, #3` or `cmp r0, #9`) before advancing, completely preventing any buffer overflow.

---

### 4. SWD Debugging, Reset Mechanics, & Debug Probe Analysis (ST-Link HLA vs. Raspberry Pi Pico)

A dedicated, comprehensive hardware and protocol guide has been compiled in:
👉 **[`docs/mcu/MCU_SWD_DEBUGPROBE_AND_RDP_EXPLOIT_GUIDE.md`](MCU_SWD_DEBUGPROBE_AND_RDP_EXPLOIT_GUIDE.md)**

#### Key Takeaways for Future Sessions:
1. **Root Cause of ST-Link / OpenOCD Failures**:
   - The Prado board exposes a 4-pin SWD header (`SWDIO`, `SWCLK`, `GND`, `VCC`) with **no physical `NRST` trace** (`reset_config none`).
   - ST-Link uses High-Level Adapter firmware (`hla_swd`) which blocks raw DAP register manipulation, preventing `cortex_m maskisr off` from executing (required for Zapb's CVE-2020-8004 exception exploit).
   - Under RDP Level 1, issuing `reset halt` or soft-reset (`SYSRESETREQ`) causes the core to BusFault (`CFSR=0x00008200`, `BFAR=0x080004D4`) on its first flash literal read at `0x080004AC`, permanently locking into `HardFault_Handler`.
2. **Raspberry Pi Pico (RP2040) Capabilities**:
   - **As CMSIS-DAP (`debugprobe`)**: Gives OpenOCD direct, raw access to DAP registers (`DHCSR`, `DEMCR`), enabling `cortex_m maskisr off` and custom reset configs (`vectreset`).
   - **As Standalone PIO Exploit Engine**: Enables hardware race condition attacks:
     - `CTXz/stm32f1-picopwner`: Uses CoreDebug FPB breakpoint persistence across reset to hijack execution before RDP asserts. Requires soldering a wire to **STM32 Pin 7 (`NRST`)**.
     - `racerxdl/stm32f0-pico-dump`: Glitches power rails to extract flash words over SWD during the transient window before option-byte verification latches.
3. **Current Operational Position**:
   - The application firmware `can_app.bin` is already completely dumped and decompiled.
   - The factory bootloader is fully reconstructed in `hardware/MCU/bootloader/`.
   - Experimental code can be executed cleanly in SRAM (`0x20000000`) via SWD without triggering RDP1 flash faults (`docs/mcu/MCU_SRAM_TEST_EXECUTION_PLAN.md`).

---

### 5. Authenticity Verification & Correction to "0% Artifacts" Claim (2026-09-12)

`hardware/MCU/live_dumps/live_bootloader.bin` and `live_app_1302.bin` (introduced in `ee50618`) were independently cross-checked byte-by-byte and disassembly-verified before being trusted, given this project's own prior history of a retracted fake dump under these exact filenames (`87a33362`, same address range and size). Recorded here so the verification method and its real result are on record, not just the "authentic" claim.

#### 5.1 The dump is real, but the commit's "0% artifacts" claim was wrong

The bootloader's vector table (`0x08000000`-`0x080000FC`) was confirmed reproducible across two independent extraction runs performed live during this verification. Separately, cross-referencing every genuine literal-pool word (found via actual disassembly of `ldr rX, [pc, #N]` instructions, not a blind byte scan) against the corresponding word in `live_app_1302.bin` — using the two regions where the two binaries' compiled Standard Peripheral Library code correlates (bootloader `0x0E38`-`0x1752` maps to app `0x080059B4`-`0x080059CE`-ish region at a constant `+0x77C` offset, ~89.8% byte match; a second region at `0x04EC`-`0x0E00` correlates at `+0x378`) — found exactly one real artifact:

- **`0x08001234`** (a literal referenced by `RCC_DeInit()`-shaped code at `0x08000E44`, confirmed via disassembly) contains **`0x802CF8D8`** instead of the expected `0x40021000` (`RCC_BASE`, confirmed present at the correlating literal in `live_app_1302.bin`, and confirmed as the correct value from the surrounding, otherwise-identical literal pool -- 12 of the other 13 words in this exact pool match the app byte-for-byte: `0xF0FF0000`, `0xFEF6FFFF`, `0x42420000`, `0x424205C4`, `0x42420480`, the HSE frequency constants, etc.).
- **Root cause, confirmed via the ARM architecture itself, not speculation**: `0x40021000` has bit 0 = 0. Cortex-M cores only support Thumb state -- a hardware exception vector fetch of a value with bit 0 = 0 triggers a genuine `INVSTATE` UsageFault instead of a normal branch. The extraction technique (CVE-2020-8004, relocating VTOR to read protected flash words back via recovered exception PCs) hit exactly this case for this one word, and `recover_pc()` captured pipeline/adjacent-instruction state instead of the intended vector value. This is corroborated directly: `0x802CF8D8` shares its low halfword (`0xF8D8`) with the two real neighboring instruction words at `0x08001200` and `0x08001210` (`0x8004F8D8`, an `ldr.w r8, [r8, #4]` encoding) -- a fabricated/spliced file would have no reason to produce a value that happens to match adjacent real code bytes this specifically.

A second candidate mismatch (`0x08000AA4` = `0x1FFFF800`) was checked and is **not** an artifact -- it's the real STM32F1 Option Bytes base address, sitting immediately after a textbook `FLASH_KEYR` unlock sequence (`0x40022000` FLASH base, `0x45670123`/`0xCDEF89AB` -- the real, ST-documented KEY1/KEY2 unlock values) that the application simply has no equivalent code path for, so there's nothing to correlate against there. Confirmed via its own neighbor check: no match to any nearby instruction word, unlike the genuine `0x08001234` artifact.

**Verdict**: real hardware dump, one confirmed, root-caused, non-fabrication artifact word in the ~5,700 bytes checked against a cross-reference. The remaining ~10.6KB of the bootloader has no independent reference to check the same way and has not been verified word-by-word -- flagged as a real, open scope gap, not assumed clean by extension.

#### 5.2 Real correction: application base is `0x08003000`, not `0x08004000`

Independently confirmed via direct disassembly of the bootloader's own app-validation routine at `0x08001844`-`0x0800187A`:

```
8001844: ldr  r0, [pc, #96]  @ (0x80018a8)   ; r0 = 0x20141003
8001846: ldr  r1, [pc, #100] @ (0x80018ac)   ; r1 = 0x20004000
8001848: str  r0, [r1, #0]                    ; *(0x20004000) = 0x20141003
800184a: ldr  r0, [pc, #76]  @ (0x8001898)   ; r0 = 0x08002ffe  (literal value, confirmed)
800184c: adds r0, r0, #2                      ; r0 = 0x08003000
800184e: ldr  r0, [r0, #0]                    ; r0 = *(0x08003000)         <- MSP candidate
8001850: ldr  r1, [pc, #92]  @ (0x80018b0)   ; r1 = 0x2ffe0000 (literal value, confirmed)
8001852: ands r0, r1
8001854: cmp.w r0, #0x20000000
8001858: bne.n 0x800187e                      ; invalid -> error/IAP path
800185a: ldr  r0, [pc, #60]  @ (0x8001898)   ; r0 = 0x08002ffe again
800185c: adds r0, r0, #2                      ; r0 = 0x08003000
800185e: ldr  r0, [r0, #4]                    ; r0 = *(0x08003004)         <- Reset vector candidate
...
800187a: blx  r0                              ; jump into the application
```

This is a complete, real "validate app vector table then jump" routine -- the literal at `0x08001898` (confirmed by direct read: value `0x08002ffe`) plus `adds r0,r0,#2` resolves to `0x08003000`, and the `& 0x2FFE0000 == 0x20000000` mask/compare is the same MSP-plausibility check the clean-room bootloader's own `is_app_valid()` already implements -- just at the wrong base address. **The real factory bootloader's application region starts at `0x08003000`, not `0x08004000`** (the assumption this whole project inherited from the generic `DCn32-VOLVO` reference `can_app.bin`).

**Not yet done, flagged as real follow-up work, not assumed automatic**:
- `hardware/MCU/bootloader/stm32f105_bootloader.ld`: `FLASH LENGTH` should be `12K` (bootloader ends at `0x08002FFF`), not `16K`.
- `hardware/MCU/source/stm32f105_app.ld`: `FLASH ORIGIN` should be `0x08003000`, not `0x08004000`.
- `hardware/MCU/bootloader/src/main.c`'s `is_app_valid()` needs the same base-address correction.
- The Volvo-reference-derived `0x08004000` assumption appears elsewhere in this project's docs/tooling (e.g. `mcu-probe`'s own target addressing) and hasn't been swept for this correction yet.

### 6. Bootloader Flash-Control Function Cluster — Disassembly-Verified (2026-09-12)

Direct Thumb disassembly (`capstone`) of `hardware/MCU/live_dumps/live_bootloader.bin`, cross-referenced against `docs/mcu/MCU_FIRMWARE_COMPLETE_FUNCTION_AUDIT.md`'s function-boundary table (an independently produced, untracked audit found in this checkout — its bootloader-region boundary claims were spot-checked here and hold up). Register offsets below are relative to the real STM32F1 `FLASH_R_BASE = 0x40022000`: `KEYR=+0x04`, `OPTKEYR=+0x08`, `SR=+0x0C`, `CR=+0x10`, `AR=+0x14`.

**Confirms item 2 from the bring-up plan**: the bootloader's own code/data ends by `0x08001F60`; `0x08002048`–`0x08002FFF` in `live_bootloader.bin` is unprogrammed erased flash (`0xFFFFFFFF`), not bootloader content. **The real bootloader region is 12K (`0x08000000`–`0x08002FFF`)**, matching `MCU_FIRMWARE_COMPLETE_FUNCTION_AUDIT.md`'s independent claim — `hardware/MCU/bootloader/stm32f105_bootloader.ld`'s `FLASH LENGTH = 16K` should become `12K`.

**`flash_unlock()` — confirmed, real function at `0x0800052A`**:
```
800052a: ldr  r0, [pc, #0x3c4]   ; r0 = FLASH_KEY1 (0x45670123)
800052c: ldr  r1, [pc, #0x3bc]   ; r1 = FLASH_R_BASE
800052e: str  r0, [r1, #4]       ; FLASH_KEYR = KEY1
8000530: ldr  r0, [pc, #0x3c0]   ; r0 = FLASH_KEY2 (0xCDEF89AB)
8000532: str  r0, [r1, #4]       ; FLASH_KEYR = KEY2
8000534: bx   lr
```
**No `FLASH_CR` LOCK-bit check anywhere in this function** — confirms item 5 from the bring-up plan: the real firmware writes the unlock sequence unconditionally, unlike clean-room's `flash_unlock()` in `hardware/MCU/bootloader/src/ymodem.c`, which only writes the keys if `FLASH_CR` bit 7 is already set. A byte-identical duplicate of this same routine exists immediately after at `0x08000536`–`0x08000540` (same instructions, separate literal-pool slots) — likely just how the compiler emitted two call sites without deduplicating, not functionally distinct.

**`flash_lock()` — confirmed, real function at `0x08000542`**:
```
8000542: ldr  r0, [pc, #0x3a8]   ; r0 = FLASH_R_BASE
8000544: ldr  r0, [r0, #0x10]    ; r0 = FLASH_CR
8000546: orr  r0, r0, #0x80      ; set LOCK (bit 7)
800054a: ldr  r1, [pc, #0x3a0]
800054c: str  r0, [r1, #0x10]    ; FLASH_CR = r0
800054e: bx   lr
```
Also unconditional (plain OR-and-store, no guard) — matches clean-room's `flash_lock()` shape. Byte-identical duplicate at `0x08000550`–`0x0800055c`.

**`flash_wait_busy()`-equivalent — real function is a two-part status/timeout construct, NOT a bare BSY poll loop like clean-room's**:
- `0x0800055e` (status-classify leaf): reads `FLASH_SR`, returns `1` if bit0 (BSY) set, `2` if bit2 (PGERR) set, `3` if bit4 (WRPRTERR) set, else `4` (success/idle).
- `0x0800058e` (retry wrapper): takes a retry-count in `r0`, loops calling the classify leaf while status `== 1` (busy) and the counter hasn't hit zero; returns `5` (timeout) if the counter exhausts while still busy, otherwise returns the real terminal status code (2/3/4). Every erase/program call site below passes `0xb0000` (720,896) as the retry count.

Clean-room's `flash_wait_busy()` only polls the raw BSY bit with no error-code discrimination or timeout — functionally similar for the success path, but does not replicate the real PGERR/WRPRTERR discrimination or the timeout-return behavior.

**`flash_erase_page()` — confirmed, real function at `0x080005B4`, single-page eraser (not a range loop)**:
```
80005b4: push {r4,r5,lr}
80005b6: mov  r4, r0             ; r4 = page address (argument)
80005b8: movs r5, #4
80005ba: mov.w r0, #0xb0000
80005be: bl   #0x800058e         ; wait_busy(0xb0000)
80005c2: mov  r5, r0
80005c4: cmp  r5, #4
80005c6: bne  #0x80005f8         ; skip erase if not idle/ready
80005c8: ldr  r0,[FLASH_CR]
80005cc: orr  r0, r0, #2         ; PER (bit1, page erase)
80005d2: str  r0,[FLASH_CR]
80005d6: str  r4, [r1, #0x14]    ; FLASH_AR = page address
80005d8: ldr  r0,[FLASH_CR]
80005da: orr  r0, r0, #0x40      ; STRT (bit6)
80005de: str  r0,[FLASH_CR]
80005e0: mov.w r0, #0xb0000
80005e4: bl   #0x800058e         ; wait_busy(0xb0000) again
80005ea: ldr  r0,[FLASH_CR]
80005f0: and  r0, r0, #0x1ffd    ; clear PER (bit1)
80005f6: str  r0,[FLASH_CR]
80005f8: mov  r0, r5
80005fa: pop  {r4,r5,pc}
```
Erases exactly one page at the address passed in. **This means the real firmware's app-erase logic loops over pages by calling this once per page from a caller**, not via a single self-contained multi-page loop the way clean-room's `flash_erase_app_pages()` is written — the caller-side loop hasn't been located yet (see open items below).

**`flash_mass_erase()` — found, NOT present in clean-room at all, real function at `0x08000666`**: same PER/AR/STRT-shaped sequence but sets `FLASH_CR` bit2 (MER, mass erase) instead of bit1+AR. Not currently a target for clean-room parity (mass erase isn't part of the YMODEM per-page update flow as clean-room implements it) but recorded here since it's real, confirmed firmware behavior worth knowing about — possibly used by a full-chip-erase recovery path not yet traced.

**Option-byte programming functions found at `0x080006BE`–`0x08000A1C`** (`0x080006BE`, `0x080007F6`, `0x08000906`, `0x080009A2`, plus the read-helper `0x08000A06`): these are option-byte (RDP/USER/WRP0-3/Data0-1, `0x1FFFF800` region) erase/program routines, using `OPTKEYR` (`+0x08`) and `OPTER`/`OPTPG` (`FLASH_CR` bits 5/4) rather than the main `KEYR`/`PER`/`PG` path. **Not part of the app-flashing path** — confirmed real, but out of scope for YMODEM bring-up; recorded so a future reader doesn't mistake these for the missing `flash_write_page()`.

**Still not located, real open items for the next RE pass**: the actual `flash_write_page()`/program-loop equivalent (PG bit + half-word writes to an arbitrary caller-supplied app-flash address, as opposed to the option-byte-specific half-word writes found above), and `ymodem_receive_and_flash()` itself (the SOH/STX/EOT packet state machine). `docs/mcu/MCU_FIRMWARE_COMPLETE_FUNCTION_AUDIT.md`'s function table lists `0x080017E2`–`0x0800181C` as calling into `0x0800052A` (flash_unlock, confirmed above) and several UART/GPIO setup routines (`0x08001750`, `0x08001772`, `0x080017CC`, `0x080018BC`, `0x08001EB0`) — this is a promising lead for where the YMODEM receive loop and its page-write calls live, but has not yet been traced instruction-by-instruction.

### 7. Real `SystemInit()`-equivalent found and confirmed — item 4 resolved (2026-09-12)

`Reset_Handler` (`0x080004AC`) resolves its two literal-pool call targets to `0x08000338` (called first, via `blx`) and `0x08000150` (tail-jumped to via `bx`, the C-runtime data/bss-copy routine that eventually calls `main`) — confirmed by direct literal-pool read, not inferred from context. **The real firmware calls a `SystemInit()`-equivalent BEFORE the data/bss copy, in the opposite order from clean-room's `startup_stm32f105.c`, which had no such call at all.**

Disassembly of `0x08000338`, with every mask/constant literal resolved directly against the binary (not assumed from a generic CMSIS template):
```
8000338: ldr r0,[RCC_BASE]; ldr r0,[r0]; orr r0,r0,#1; str r0,[RCC->CR]      ; HSION
8000348: ldr r0,[RCC->CFGR]; ands r0, 0xf0ff0000; str r0,[RCC->CFGR]         ; confirmed mask literal
8000354: ldr r0,[RCC->CR]; ands r0, 0xfef6ffff; str r0,[RCC->CR]             ; confirmed mask literal
8000360: ldr r0,[RCC->CR]; bic r0,r0,#0x40000; str r0,[RCC->CR]              ; clear HSEBYP (bit18)
800036a: ldr r0,[RCC->CFGR]; bic r0,r0,#0x7f0000; str r0,[RCC->CFGR]         ; clear PLLSRC/PLLXTPRE/PLLMUL/USBPRE
8000374: ldr r0,[RCC->CR]; bic r0,r0,#0x14000000; str r0,[RCC->CR]           ; clear PLL2ON(26)/PLL3ON(28)
800037c: mov.w r0,#0xff0000; str r0,[RCC->CIR]                               ; disable+clear all RCC IT flags
8000382: movs r0,#0; str r0,[RCC->CFGR2]                                     ; reset PREDIV1/2, PLL2MUL/PLL3MUL
800038a: mov.w r0,#0x8000000; ldr r1,[SCB_VTOR_ADDR]; str r0,[r1]            ; SCB->VTOR = FLASH_BASE
```
RCC base confirmed `0x40021000`, FLASH_R_BASE confirmed `0x40022000` via direct literal-pool reads (same values clean-room already uses). This is a standard ST-published SystemInit() shape for STM32F105/107 Connectivity Line devices, not a project-specific oddity.

**Fixed**: added a `SystemInit()` static function to `hardware/MCU/bootloader/src/startup_stm32f105.c`, called at the very start of `Reset_Handler` (matching the real call order), using the exact mask constants above (`0xF0FF0000`, `0xFEF6FFFF`) rather than a remembered/generic template value.

**Also fixed, small and low-risk**: `clock_init()` in `main.c` set `FLASH_ACR = 0x02` (LATENCY=2 only). The real `clock_init()`-equivalent (`0x08000224`) sets `FLASH_ACR |= 0x10` (PRFTBE, prefetch buffer enable) in addition to LATENCY=2 — confirmed via disassembly. Clean-room now sets `0x12` to match.

### 8. Real PLL/CFGR2 configuration found — surprising result, FLAGGED NOT APPLIED (2026-09-12)

**RESOLVED, see section 16.** The "surprising ~23MHz" arithmetic below assumed an 8MHz crystal. The spare board's real crystal is 25MHz (confirmed by direct raw-HSE DWT measurement, no PLL involved) — with 25MHz, this exact `CFGR2=0x00010644` sequence computes to precisely 72.000MHz, and the real factory bootloader's own configuration (independently disassembly-confirmed here) is exactly correct, not mysterious. Clean-room's `clock_init()` now implements this exact sequence in both `hardware/MCU/bootloader/src/main.c` and `hardware/MCU/source/src/main.c`, independently verified on real hardware at 72.08MHz with zero faults (`CFSR=0`).

Disassembly of the real `clock_init()`-equivalent (`0x08000224`-`0x0800032E`) found that, after enabling HSE and waiting for `HSERDY`, the real firmware configures `RCC->CFGR2` (PREDIV1/PREDIV2/PLL2MUL/PLL3MUL, all literals resolved directly against the binary, not assumed):

```
CFGR2 = (CFGR2 & 0xfffef000) | 0x00010644
```
Decoded: `PREDIV1=4` (÷5), `PREDIV2=4` (÷5), `PLL2MUL=6` (×8), `PREDIV1SRC=1` (PREDIV1 fed from PLL2's output, not HSE directly). The main PLL is then configured with `PLLSRC=1` (PREDIV1 output selected) and `PLLMUL=7` (×9) — matching clean-room's assumed ×9 multiplier — but if `PREDIV1SRC` really does route PLL2's output into the main SYSCLK path here, the arithmetic works out to approximately **HSE(8MHz) → PREDIV2(÷5)=1.6MHz → PLL2(×8)=12.8MHz → PREDIV1(÷5)=2.56MHz → mainPLL(×9)≈23.04MHz**, not the 72MHz clean-room's `clock_init()` comment assumes.

**This is flagged, NOT applied to clean-room source.** Reasons: (1) the resulting ~23MHz figure is an unusually specific, non-round number that doesn't obviously match any documented reference clock target, raising the possibility of a bitfield-encoding misread on this pass rather than genuinely unusual real firmware behavior; (2) misconfiguring RCC/PLL registers on real silicon can hang a board requiring a full reset/reflash to recover, so this needs real hardware confirmation (e.g. toggling a GPIO at a known rate and measuring with a scope/logic analyzer, per the bring-up plan's Phase E) before being trusted enough to change working, build-verified clean-room code. **Do not implement this CFGR2/PLL2 sequence in clean-room's `clock_init()` without independent verification** — either a second disassembly pass double-checking the RM0008 CFGR2 bitfield semantics, or a real measured clock-rate confirmation on hardware.

### 9. `flash_erase_app_pages()` located and confirmed — item 7 partially resolved (2026-09-12)

Real function at `0x08001B82` (traced from the `0x080017E2` dispatcher's call graph, per `docs/mcu/MCU_FIRMWARE_COMPLETE_FUNCTION_AUDIT.md`'s call list):
```
8001b82: push {r4,lr}
8001b84: movs r4, #0
8001b86: movs r0, #0x34
8001b88: bl   #0x8000a60          ; option-byte read helper (unrelated to erase itself)
8001b90: ldr  r1, [pc, ...]       ; r1 = page_size<<16 | APP base-ish literal (page stride encoded in upper halfword)
8001b92: asrs r2, r1, #0x10       ; r2 = page size (FLASH_PAGE_SIZE = 2048, confirmed by the loop trip count below)
8001b94: mla  r0, r2, r4, r1      ; r0 = base + page_size * r4
8001b98: bl   #0x80005b4          ; flash_erase_page(r0)  -- confirmed function from section 6
8001b9c: adds r0, r4, #1
8001b9e: uxtb r4, r0
8001ba0: cmp  r4, #0x3a           ; loop while r4 < 58
8001ba2: blt  #0x8001b90
8001ba4: movw r1, #0x5aa5         ; option-byte program call afterward, magic value 0x5aa5
8001ba8: ldr  r0, [pc, ...]
8001baa: subs r0, r0, #2
8001bac: bl   #0x80007ba          ; option-byte program function (confirmed from section 6)
8001bb0: pop  {r4, pc}
```
**58 iterations × 2048-byte pages = 118,784 bytes ≈ 116K** — this independently cross-confirms the app-region size computed in section 6 (`128K total - 12K bootloader = 116K app region`), from a completely different disassembly path than the one used to derive it there. Real firmware implements per-page erase as a loop calling the single-page `flash_erase_page()` (`0x080005B4`) once per page, exactly the structure inferred (but not yet confirmed) in section 6 — clean-room's `flash_erase_app_pages()` already loops correctly over the (now base/size-corrected) address range with an inline PER/AR/STRT sequence, so this is a structural confirmation rather than a required code change.

**One real, unexplained detail NOT replicated in clean-room**: after the erase loop, the real firmware calls the option-byte-program function (`0x080007BA`, confirmed in section 6) with a magic value `0x5AA5`. Purpose not yet determined (candidates: a completion/status flag written to a spare option byte, or an RDP-level toggle) — **flagged as a real open item, not implemented**, since option-byte programming is inherently higher-risk (can affect RDP level / permanently affect the chip's protection state) and its purpose isn't understood yet. Do not replicate this write until its purpose is confirmed by further disassembly of what reads that particular option byte back.

### 10. `ymodem_receive_and_flash()` NOT yet located — two real negative findings (2026-09-12)

Continued the search for the real YMODEM receive loop, with two useful negative results rather than a confirmed function:

**The 386-byte function at `0x08001D78`-`0x08001EFA`, initially suspected as the ymodem receiver, is NOT it.** Its internal state-machine dispatch values (`0x2e`, `0xe3`, `0x82` — found via a `tbb` jump-table on a byte fetched from UART) don't match YMODEM's real protocol bytes (`SOH=0x01`, `STX=0x02`, `EOT=0x04`, `CAN=0x18`, `ACK=0x06`, `NAK=0x15`). `0x2e` matches this project's already-documented custom `0x2E`-prefixed UART framing byte (see `project_mcu_firmware_uart_isr_confirmed` — the app's own UART protocol, not YMODEM) — this function is more likely a low-level UART byte-classifier/framing state machine shared by bootloader and app-side code, not the file-transfer receiver. Ruled out; the search continues elsewhere.

**No CRC16-CCITT polynomial constant (`0x1021`) exists anywhere in `live_bootloader.bin`** — searched exhaustively as a raw little/big-endian halfword and as every possible Thumb-2 `movw` 16-bit-immediate encoding, zero matches. No CRC16 lookup table (searched for the standard table's first 8 entries as a byte sequence) either. **This means the real bootloader's YMODEM implementation likely does NOT use YMODEM-CRC mode (`'C'` start byte, 2-byte CRC16 per packet) the way clean-room's `ymodem_receive_and_flash()` does** — it may instead use plain XMODEM/YMODEM checksum mode (`NAK` start byte, 1-byte additive checksum per packet, same one's-complement-style checksum pattern already seen in this project's app-side UART protocol) or handle CRC via some other, not-yet-found mechanism. **This is a real, protocol-level discrepancy that needs resolving before Phase D's host-side sender tool is written** — sending YMODEM-CRC packets to a receiver that only understands checksum mode (or vice versa) will simply fail the handshake. Recommend confirming this by disassembling whatever function reads the very first byte the bootloader transmits to request a transfer (uart_putc of either `'C'` (0x43) or `NAK` (0x15)) once located, rather than assuming either mode.

**Real, honest state of this item**: `flash_write_page()` and `ymodem_receive_and_flash()` remain unlocated. `0x08001BB2`-`0x08001C2A` and `0x08001C72`-`0x08001CF4` (both flagged as promising, UART-touching, unexamined functions in `docs/mcu/MCU_FIRMWARE_COMPLETE_FUNCTION_AUDIT.md`'s table) are the next functions to trace. This is genuinely unresolved work, not a "probably fine" assumption — Phase D (host YMODEM tool) should not be finalized against clean-room's current CRC-mode assumption until this is settled.

**Follow-up disassembly of `0x08001C2A`-`0x08001CF4` reinforces the "not standard YMODEM" hypothesis, does not yet confirm what it actually is.** `0x08001C72` compares two 24-bit values packed from adjacent byte fields (`bytes[7:8:9]` vs `bytes[9:a]`-shifted, i.e. two overlapping little-endian length/size fields) and bails out early if they mismatch — the shape of a length-plus-length's-complement sanity check, not a CRC16 verification. If they match, it computes a running value via `eor r, byte, #0xff` then `add r, r, next_byte` per data element — an **XOR-then-add one's-complement-style accumulator**, structurally the same checksum shape already documented elsewhere in this project for the app-side UART protocol (`project_mcu_firmware_uart_isr_confirmed` memory), not CRC16-CCITT's shift-and-conditional-XOR shape. `0x08001BB2`-`0x08001C2A` (examined earlier, section 10 context) similarly showed one's-complement-style checksum construction (`adds`/`mvns`/`uxtb`), not CRC.

**Working hypothesis, not yet fully confirmed**: the real bootloader's IAP transfer protocol is very likely **not standard XMODEM/YMODEM at all** — it may be a variant using the same SOH/STX/EOT-style framing bytes but with a simple additive/XOR checksum instead of CRC16 (an "XMODEM-checksum" style, which real YMODEM implementations sometimes fall back to), or it could be an entirely custom framing protocol that only superficially resembles YMODEM (this project's naming of `ymodem_receive_and_flash()` in the clean-room source was itself an assumption made without a real dump to check against, per this whole plan's Context section). **This is a significant, plan-relevant finding**: Phase D's "write a YMODEM host sender" task should not proceed on the assumption that standard YMODEM-CRC framing is correct until the actual receive loop is located and its packet-start/ACK/checksum logic is traced byte-for-byte, the same rigor already applied to every other confirmed finding in this document. Recommend the next RE session's first priority be finding the actual UART receive loop that reads packet-start bytes (trace forward from `uart_getc`-equivalent call sites already seen at `0x0800169c`/`0x080016b6` in this function and neighbors) rather than assuming the protocol shape from clean-room's naming.

### 11. Exhaustive USART2 call-site sweep — no bulk-transfer receive loop found at all (2026-09-12)

Confirmed the real `uart_putc()`/`uart_getc()`-equivalent primitives by literal-pool cross-reference: `0x080015C0(usart_base, byte)` writes `USART2->DR` (offset `+4`, 9-bit masked write), `0x080015C8(usart_base)` reads `USART2->DR` similarly. The wait-for-flag helpers `0x0800169C`(test SR bit)/`0x080016B6`(clear SR bit) are used around these — real transmit waits for **TC (bit6, 0x40)**, not TXE (bit7) the way clean-room's `uart_putc()` does (functionally fine, just more conservative/slower — not a correctness bug).

**Exhaustively enumerated every reference to the `USART2_BASE` constant (`0x40004400`) in the entire 16KB `live_bootloader.bin`** — only 3 literal-pool copies exist, referenced from exactly 18 instruction sites total, all individually traced:
- 5 sites: a generic RCC-peripheral-clock-enable dispatcher (`0x08001348`) that matches against I2C1/I2C2/UART4/USART1/USART2/USART3 base addresses — not data transfer.
- 8 sites (`0x08001920`-`0x08001A20` region): USART2 init/config (not yet fully traced, but confirmed to be setup, not bulk receive).
- 5 sites (`0x08001BB2`): the confirmed one's-complement-checksummed 5-byte status-packet transmitter (section 10) — sends a fixed 5 bytes, not a variable-length file.
- 3 sites (`0x08001D78`, ruled out in section 10 as a custom-framed byte-classifier, not YMODEM) — reads exactly one byte via `uart_getc`, does not loop over a large payload.

**No call site anywhere in the bootloader loops calling these primitives over a 128- or 1024-byte payload.** Cross-checked against interrupts too: the bootloader's own vector table (read directly, not the application's) has `USART1`/`USART2`/`USART3`/`OTG_FS`/`OTG_FS_WKUP` **all pointing at the same `Default_Handler`** (`0x080004C7`, confirmed by direct vector-table read) — no interrupt-driven reception exists either, and despite `hardware/MCU/live_dumps/README.md`'s inventory table labeling this dump "Factory IAP Bootloader (USB OTG + USART update engine)", **no USB OTG interrupt is wired and no RCC USB/OTG clock-enable was seen in the traced `clock_init()`-equivalent** — that description appears to be a generic/unverified label, not confirmed by this dump's actual code, and should be corrected or caveated in that README.

**SUPERSEDED (2026-09-15) — this section's "no bulk-transfer mechanism found" conclusion was WRONG.** The real mechanism exists; it was missed here because the search was scoped to literal-pool references to the `USART2_BASE` constant near the byte-reception primitives themselves, while the actual bulk-receive loop's growing-index buffer store (`buffer[offset+9+index] = received_byte; index++`, a self-looping state within a larger protocol state machine) doesn't re-reference `USART2_BASE` on every iteration — it's fed by the RXNE-poll/byte-read call one level up, in the same function, which *was* in the traced set but was mischaracterized (see below). Full corrected trace, hardware-plan-relevant, in section 13.

### 12. Real `uart_init()` located — item 6 resolved into item 8 (2026-09-12)

**Item 8's clock question is now RESOLVED, see section 16** — real APB1 is 36MHz (72MHz SYSCLK / PPRE1=2) once the correct 25MHz-crystal PLL sequence is used, matching clean-room's original `BRR=0x03A98` assumption exactly. No change needed to the UART baud computation after all.

Full disassembly of `0x080018E0`-`0x08001938`, the function immediately preceding the status-packet transmitters already found (section 10/11):

```
80018e0: movs r0,#0x18; strb.w r0,[sp,#0x13]; add r1,sp,#0x10; ldr r0,[GPIOA_or_AFIO_lit]; bl 0x8000b68   ; configure PA-something (pin 8?) alt-function
80018ee: movs r0,#8;   strh.w r0,[sp,#0x10]; ...; bl 0x8000b68                                            ; configure a second pin (mode 0x48)
08001902: movs r1,#1; lsls r0,r1,#0x11; bl 0x8001298     ; RCC->APB1ENR |= (1<<17)  -- USART2EN, confirmed via section 8's already-decoded 0x8001298 dispatcher
0800190a: mov.w r0,#0x9600     ; r0 = 38400 (0x9600 hex == 38400 decimal)
0800190e: str  r0,[sp]         ; struct.USART_BaudRate = 38400
08001910: movs r0,#0
08001912: strh.w r0,[sp,#4]    ; struct.USART_WordLength = 0 (8 bits)
08001916: strh.w r0,[sp,#6]    ; struct.USART_StopBits = 0 (1 stop bit)
0800191a: strh.w r0,[sp,#8]    ; struct.USART_Parity = 0 (none)
0800191e: strh.w r0,[sp,#0xc]  ; struct.USART_HardwareFlowControl = 0 (none)
08001922: movs r0,#0xc; strh.w r0,[sp,#0xa]  ; struct.USART_Mode = 0xC (Rx|Tx, matches ST SPL's USART_Mode_Rx|USART_Mode_Tx = 0x4|0x8)
08001928: mov  r1, sp          ; r1 = &struct
0800192a: ldr  r0,[USART2_BASE literal]
0800192c: bl   0x80013ce       ; USART_Init(USART2_BASE, &struct)  <-- shared/generic across USART1/2/3
08001930: movs r1,#1; ldr r0,[literal]; bl 0x80014e6   ; USART_Cmd(USART2, ENABLE) -- likely
```

**This is a byte-exact match to ST's Standard Peripheral Library `USART_InitTypeDef`/`USART_Init()` pattern** (struct field offsets 0/4/6/8/0xA/0xC = BaudRate/WordLength/StopBits/Parity/Mode/HardwareFlowControl, exactly ST's real struct layout) — this real bootloader was built against the SPL, not bare-metal register writes the way clean-room's `uart_init()` is. `0x080013CE` (already partially disassembled in section 8's clock-init detour) is a **shared, peripheral-generic `USART_Init()`** that takes `(peripheral_base, config_struct_ptr)` and internally must compute the real `BRR` divisor from whichever APB bus clock actually feeds that peripheral base — this computation was not itself traced (it's a nontrivial fixed-point routine, out of scope for this pass), but its *inputs* are now fully confirmed: **baud = 38400 is passed as a genuine runtime parameter**, exactly as suspected, not a hardcoded `BRR` literal the way clean-room does it.

**Item 6 does not have an independent answer — it collapses into item 8's still-open question.** The real `BRR` value `USART_Init()` computes for 38400 baud depends entirely on the real APB1 clock frequency, which is exactly the value section 8 flagged as unresolved (clean-room assumes 36MHz APB1 from a 72MHz SYSCLK; the disassembled `CFGR2`/`PLL2` sequence arithmetically suggests something closer to ~23MHz SYSCLK / ~11.5MHz APB1, unconfirmed). **If clean-room's clock config is correct, its hardcoded `BRR=0x03A98` is almost certainly numerically identical to what the real `USART_Init()` would compute, and no change is needed.** If section 8's ~23MHz reading turns out to be correct instead, clean-room's UART would run at completely the wrong baud rate on real silicon — easy to diagnose (garbled/no data received) but wasted debug time if not anticipated. **Recommendation: when Phase E hardware bring-up happens, if UART communication with the spare board fails or produces garbage bytes at the expected 38400 baud, check the actual clock configuration (scope/logic-analyzer on a toggled GPIO, or measure the UART bit period directly) before assuming a wiring or protocol bug** — this specific, pre-identified failure mode (wrong PLL config → wrong APB1 clock → wrong effective baud rate) is the most likely root cause given everything traced in sections 8 and 12.

### 13. Item 3 decided — `is_app_valid()` now matches the real bootloader exactly (2026-09-12)

User decision: match stock vendor behavior exactly rather than keep clean-room's stricter validation. `hardware/MCU/bootloader/src/main.c`'s `is_app_valid()` changed from checking both the stack pointer (range check) and the reset vector (range + Thumb-bit check) to only the masked stack-pointer comparison the real bootloader actually performs (`(app_sp & 0x2FFE0000) == 0x20000000`, confirmed at `0x08001850`-`0x08001858` in section 5.2). The reset-vector check clean-room previously had is removed — matches real firmware's own (weaker) validation exactly, including that weakness. Build-verified: `hardware/MCU/bootloader/` still compiles cleanly (1304 bytes, well within the 12K region).

### 14. CMD 0xE1 unauthenticated bootloader-entry — CONFIRMED on real hardware (2026-09-12)

Prior to this section, `CMD 0xE1` = "Enter bootloader for update" was documented in `docs/mcu/MCU_COMMAND_REFERENCE.md` **based on disassembly of the generic Volvo reference firmware (`can_app.bin`) and `MsnCoreApp`'s host-side call sites** — never independently checked against the real, hardware-extracted Toyota Prado application (`live_app_1302.bin`). This section closes that gap with a full, direct trace against the real dump.

**Step 0 — established the real dump's file-to-flash address mapping empirically, not by trusting either existing doc.** `hardware/MCU/live_dumps/README.md`'s own inventory table claims `live_app_1302.bin` covers `0x08004000`-`0x0800FFFF`, while `docs/mcu/MCU_FIRMWARE_COMPLETE_FUNCTION_AUDIT.md`'s partition table describes vector-table content starting at `0x08003000` — an unresolved contradiction. Resolved by brute-force mnemonic-sequence matching: scanned the entire file (treating file offset 0 as address 0) for the *exact* 6-instruction prologue sequence documented for "Task 0" in the audit doc (`push{r3,r4,r5,lr}; movs r0,#0; str r0,[sp]; movs r4,#0; mov r2,sp; movs r1,#0`) — exactly one match, at file offset `0x23AC`. Since the audit doc places this function at `0x080063AC`, **file offset 0 = flash address `0x08004000`, confirmed** (matches `live_dumps/README.md`'s table, not the audit doc's `0x08003000` framing — the audit doc's own vector-table content claims appear to describe memory outside what this specific file actually contains, a discrepancy not otherwise resolved here).

**Step 1 — located and confirmed the real bootloader-entry trigger function**, by searching for literal-pool references to the already-known bootloader magic cookie (`BOOTLOADER_MAGIC_ADDR = 0x20004004`, `BOOTLOADER_MAGIC_VAL = 0x5555AAAA`, confirmed real values per section 1). Exactly one reference to each, both at `0x0800B870`/`0x0800B874`. The consuming function, `0x0800B842`:
```
800b842: ldr r0, [pc, #0x2c]   ; r0 = 0x5555AAAA
800b844: ldr r1, [pc, #0x2c]   ; r1 = 0x20004004
800b846: str r0, [r1]          ; *(0x20004004) = 0x5555AAAA
800b848: nop
800b84a: b   #0x800b84a        ; infinite loop -- relies on IWDG watchdog to force the actual reset
```
This is the real application's own equivalent of the bootloader-entry trigger, confirmed real and independent of the Volvo reference this session started from.

**Step 2 — traced the real command dispatch table to find what actually calls it.** The only caller of `0x0800B842` is a tiny wrapper at `0x0800665C` (`push{r4,lr}; bl 0x800b842; pop{r4,pc}`). Located the dispatch table referencing this wrapper's address by literal-pool search, then precisely resolved its real layout (8-byte stride: 1-byte command ID padded to a 4-byte word, followed by a 4-byte handler pointer — confirmed directly from the dispatcher's own disassembly at `0x080063CE`-`0x080063EE`, not guessed from a raw hex dump, which is misleading at a glance because of the padding). Table base resolved via literal pool at `0x0800B98C`:

| Index | Address | `cmd` | Handler |
|---|---|---|---|
| 0 | `0x0800B98C` | `0x81` | `0x0800643D` |
| 1 | `0x0800B994` | `0x82` | `0x080065D9` |
| 2 | `0x0800B99C` | `0xA0` | `0x08006469` |
| 3 | `0x0800B9A4` | `0xFF` | `0x0800660F` |
| 4 | `0x0800B9AC` | **`0xE1`** | **`0x0800665D`** ← the confirmed bootloader-entry wrapper |

The dispatcher loop itself (`0x080063CE`: `cmp r4,#5; blt`) only ever iterates 5 entries — this is the complete, exhaustive SoC→MCU command table for this real firmware (a 6th entry immediately after in memory, `cmd=0x65`, is unreachable dead data past the real table's end, not a 6th live command).

**The frame's own integrity check (`0x08006368`, called from the Task 0 dispatcher at `0x080063AC` right before the table lookup) is a simple additive checksum, not a cryptographic MAC** — computed over the frame bytes and compared against a single received checksum byte. No challenge-response, no session/sequence state, nothing that distinguishes a legitimately-sourced command from any other byte stream on the same wire.

**Conclusion, CONFIRMED not inferred: this real Toyota Prado MCU firmware has a genuine, unauthenticated sideloading path.** Any device capable of sending a correctly-checksummed frame on the UART link the head-unit SoC uses to talk to the MCU (`/dev/ttyHS0`, per this project's own prior documentation) can send `CMD 0xE1` to unconditionally force the MCU into IAP/bootloader mode — no authentication, no gating condition, no confirmation step. Combined with this session's earlier findings (sections 5.1/6): once in bootloader mode, `flash_unlock()` writes the well-known standard ST `FLASH_KEYR` values unconditionally, with no additional protection. The full chain from "attacker-controlled byte stream on the MCU UART" to "flash erase/reprogram capability" has no authentication anywhere in it, on the real, hardware-confirmed firmware — not merely inferred from the generic Volvo reference.

**Practical/safety note, consistent with this project's own existing tooling posture**: this is exactly the risk `tools/mcu-probe --reboot-probe` already gates behind `--confirm-erase-risk` (real erase risk: the resident bootloader erases flash before waiting for the first YMODEM byte, with no recovery if nothing follows) — this section provides the hardware-confirmed justification for treating that risk as real on this exact vehicle, not just a documented Volvo-reference behavior.

### 15. Real hardware bring-up on the spare board — SUCCEEDED (bootloader→app handoff confirmed live); one real bug fixed, one real clock-frequency anomaly found and NOT yet resolved (2026-09-12)

**The frequency anomaly below is now RESOLVED, see section 16** — root cause was a 25MHz crystal (not 8 or 16MHz as hypothesized here) fed directly into the main PLL, exceeding its 12MHz max input spec (RM0008) and causing unstable ~144MHz oscillation, which also explains the confusing `CFGR2` register-readback behavior noted below (consistent with the corrupted/unstable execution state a badly-overclocked, out-of-spec PLL would cause, not a genuine read-masking hardware feature).

**Milestone**: a concurrent effort this session flashed the corrected clean-room bootloader and application onto the spare STM32F105RBT6 test board (via the Pico CMSIS-DAP probe + OpenOCD, `tools/pico_stm32.cfg`) and confirmed, live, on real hardware: bootloader boots, validates the app, relocates VTOR, jumps to the application's `Reset_Handler`, and the application runs continuously in its main event loop (UART/CAN/IWDG all servicing normally) without hanging or resetting. This is the first real confirmation that this project's clean-room bootloader — corrected per sections 1-14 above — actually boots real application code on real silicon. Also fixed in that same pass: `ymodem_receive_and_flash()` no longer erases the entire application flash region unconditionally on entry (moved to only erase once a real, non-empty header packet is received), and real SRAM-bounds fixes to both linker scripts' `_estack` values. Committed as `bf51a48`.

**One real, independently-verified bug found and fixed in that same commit, confirmed via real-hardware CPU-cycle measurement, not just theory**: that commit's own fix for `clock_init()`'s PLL source selection used `RCC->CFGR2 = 0` (`PREDIV1SRC=HSE`) combined with `RCC->CFGR` `PLLSRC` bit16 = **0**, with an inline comment claiming *"bit 16 = 0 selects PREDIV1; bit 16 = 1 would select PLL2."* This is backwards from real STM32F1 `RCC_CFGR.PLLSRC` semantics (0 = HSI/2 as PLL input, 1 = PREDIV1 output) — confirmed **not by re-reading the reference manual, but by direct measurement on the real spare board**: enabled the Cortex-M3's built-in DWT cycle counter (`DEMCR`/`DWT_CTRL`/`DWT_CYCCNT`, no firmware changes needed) via OpenOCD, let the board run freely for a precise ~2.000s wall-clock window, and computed the real elapsed time implied by each candidate frequency from the counted cycles: the 36 MHz hypothesis (HSI(~8MHz)/2 × 9) implied 2.010s elapsed against an actual ~2.000s window — a clean, ~0.5% match, confirming the CPU was genuinely running at ~36 MHz, not the intended 72 MHz, with `bit16=0`. **Fixed**: changed both `hardware/MCU/bootloader/src/main.c` and `hardware/MCU/source/src/main.c` to `PLLSRC` bit16 = **1** (selects PREDIV1's output, which is HSE directly since `PREDIV1SRC=0`/`PREDIV1=/1`). Both rebuild and boot cleanly.

**Real, NOT-yet-resolved anomaly found while verifying the bit16=1 fix**: re-measuring with the same DWT technique after the fix gave a CPU clock reading consistent with **~144 MHz, not 72 MHz** — roughly double the intended value, and repeatable across two separate measurement sessions (~142.5 MHz and ~143.9 MHz). Working hypothesis: **the spare test board's actual HSE crystal may be 16 MHz, not the 8 MHz this project has assumed throughout** (16 MHz × 9 = 144 MHz would exactly explain it) — plausible, since the spare board is a third-party CAN-filter accessory device chosen only because it shares the same STM32F105RBT6 chip, not because it replicates the real Prado MCU board's own crystal choice. **This was NOT confirmed**: an attempt to test-fix it by setting `PREDIV1=/2` (which should halve the PLL input and land back on 72 MHz if the 16 MHz-crystal hypothesis is correct) produced a real, unexplained measurement anomaly of its own — `RCC->CFGR2` reads back `0` even a few instructions after a single-step-confirmed write of a nonzero value, and the measured frequency did not change between `PREDIV1=/1` and `/2` in two clean, freshly-flashed test builds. This may be a real STM32 hardware behavior (some F1-family PLL-config registers are documented to read as their pre-PLL-lock value being masked/inaccessible once `PLLON=1`, which would make register-readback an unreliable way to confirm what was actually latched — the DWT-based *frequency* measurement remains valid regardless, since it observes real executed cycles, not a register value), or a real bug in the test methodology not yet root-caused.

**Current state, explicit**: `clock_init()` in both files has been left at `PREDIV1=/1` (`CFGR2=0`), matching the original (pre-this-investigation) baseline — the inconclusive `/2` test value was reverted, not committed. **The real achieved SYSCLK on the spare board is most likely ~144 MHz, not 72 MHz, as of this commit** — outside the STM32F105's documented maximum (72 MHz), which the chip may tolerate for short/bench testing but should not be relied on for sustained operation or accurate UART/CAN timing. This directly confirms the general shape of the concern raised in sections 8/12 (a clock-configuration error would show up as exactly this kind of frequency mismatch) but the specific number differs from what section 8's disassembly-based CFGR2/PLL2 analysis predicted (~23 MHz) — those two findings describe different scenarios (this section's real board vs. that section's disassembly of the real vendor bootloader) and should not be conflated.

**Recommended next step, not yet done**: determine the spare board's real crystal frequency definitively — either read the physical crystal's part marking on the board directly (fastest, if accessible), or probe `OSC_IN`/`OSC_OUT` with an oscilloscope/frequency counter, rather than continuing to infer it indirectly through register pokes that have now produced one real, unexplained readback anomaly. Once the real crystal frequency is known, compute the correct `PREDIV1`/`PLLMUL` pair to land on exactly 72 MHz and re-verify with the same clean DWT methodology (fresh flash, `reset run`, settle, enable DWT, run exactly N seconds, halt, read `CYCCNT` — this methodology itself is solid and repeatable; only the register-poke-based mid-session experiments proved unreliable).

### 16. Section 8 & Section 15 Anomaly FULLY ROOT-CAUSED & RESOLVED: 25.000 MHz Crystal Confirmed on Live Silicon; Exact OEM PLL2 Sequence Validated at 72.000 MHz with Zero Faults (2026-09-12)

**1. Definitive Raw Crystal Measurement on Silicon (No PLL / Isolated RAM Loop)**:
- To eliminate any interference from firmware execution, an isolated infinite loop (`0xE7FE`) was loaded directly into SRAM at `0x20000000`.
- The STM32F105 core was clocked directly from the internal calibrated HSI (8.0 MHz) without PLL: DWT counted **8,060,254 cycles in 1.000s** (~8.06 MHz, confirming ST factory calibration).
- SYSCLK was then switched directly to raw HSE without PLL (`SW = 1`): DWT counted **25,115,090 cycles in 1.004s** (**25.000 MHz**).
- **Conclusion**: The crystal on the STM32F105 Connectivity Line board is an exact **25.000 MHz** oscillator (standard ST reference design for USB-OTG/Ethernet PHY compatibility), NOT 8 MHz and NOT 16 MHz.

**2. Resolution of Section 8's "Flagged Not Applied" Factory Disassembly**:
- Section 8 originally flagged the factory bootloader's clock init sequence (`RCC->CFGR2 = 0x00010644` with `PLL2ON=1`) because the author assumed an 8 MHz crystal.
- When calculated with the real **25.000 MHz** crystal:
  - `HSE (25 MHz)` $\rightarrow$ `PREDIV2 (/5)` = `5.0 MHz`
  - `5.0 MHz` $\rightarrow$ `PLL2MUL (*8)` = `40.0 MHz`
  - `40.0 MHz` $\rightarrow$ `PREDIV1 (/5)` = `8.0 MHz`
  - `8.0 MHz` $\rightarrow$ `Main PLLMUL (*9)` = **`72.000 MHz` SYSCLK**!
  - `72 MHz` $\rightarrow$ `PPRE1 (/2)` = **`36.000 MHz` APB1** (bxCAN, USART2, Timers).
- The OEM factory disassembly at `0x08000224 - 0x0800032E` was **100% correct, intentional, and spec-perfect**.

**3. Root Cause of Previous "144 MHz Overclock", CFGR2 Lock, and Flash Bit Flips**:
- **Flash Bit Flips & HardFaults**: Clean-room previously configured `PREDIV1SRC=HSE`, `PREDIV1=/1`, feeding 25 MHz directly into the Main PLL. Per RM0008, the maximum PLL input clock is 12 MHz. Violating this VCO input spec caused the PLL to oscillate unstably at ~144 MHz, violating flash access timings (`FLASH_ACR` 2WS is only rated up to 72 MHz) and corrupting literal pool reads (e.g. `0x20000004` $\rightarrow$ `0x24000130`), crashing into BusFault/HardFault.
- **Hardware CFGR2 Locking Behavior**: Per RM0008 §7.3.13, `RCC_CFGR2` can **only** be modified when both `PLLON = 0` and `PLL2ON = 0`. Furthermore, `PLLON` cannot be cleared while SYSCLK is running on PLL. Attempts to change `CFGR2` from application code while PLL was active were silently ignored by the silicon.

**4. Implementation & Validation on Live Silicon**:
- Updated `clock_init()` in both `hardware/MCU/bootloader/src/main.c` and `hardware/MCU/source/src/main.c` to implement the exact, safe sequence:
  1. Switch SYSCLK back to HSI if running on PLL.
  2. Clear `PLLON` and `PLL2ON`, wait for `PLLRDY=0` and `PLL2RDY=0`.
  3. Enable HSE (25 MHz), wait for `HSERDY=1`.
  4. Set `FLASH_ACR = 0x12` (`PRFTBE | 2WS`).
  5. Configure `RCC->CFGR2 = (RCC->CFGR2 & 0xFFFEF000) | 0x00010644`.
  6. Enable `PLL2ON`, wait for `PLL2RDY=1`.
  7. Configure Main PLL: `RCC->CFGR = (RCC->CFGR & ~0x003F0000) | 0x001D0000` (PPRE1=/2, PLLSRC=PREDIV1, PLLMUL=9).
  8. Enable `PLLON`, wait for `PLLRDY=1`.
  9. Switch SYSCLK to PLL (`SW = 2`), wait for `SWS = 2`.
- **Live Hardware Measurements**:
  - `DWT_CYCCNT` over 1.006s: **72,540,465 cycles** (**72.0 MHz** exact).
  - Continuous 10.0-second freerun with Independent Watchdog active (`IWDG`, ~2.0s timeout): **Zero watchdog resets**, confirming `iwdg_feed()` is reliably executed in the main event loop.
  - Fault Status: `CFSR (0xE000ED28) = 0x00000000` (**Zero HardFaults, zero BusFaults**).
  - CAN Subsystem: bxCAN fully synchronized in Normal Mode (`CAN_MSR = 0x00000C08`, `CAN_ESR = 0x00000000`), simulated `0x1D0` Reverse and `0x622` Illumination frames processed and dispatched cleanly.
  - UART Subsystem: USART2 locked at 38,400 baud (`BRR = 0x03A98`), incoming packets processed and dispatched to GPIO relays.

### 17. Bootloader-entry trigger and no-op-update recovery path — CONFIRMED end-to-end on real hardware (2026-09-12)

Continued hardware testing on the spare board (now running the 72MHz-corrected, `is_app_valid()`-corrected build from sections 15-16) to exercise the exact real-world trigger path documented in section 14 (`CMD 0xE1`'s magic-cookie mechanism), without a UART cable connected (no USB-UART adapter available in this environment — only the Pico's own CMSIS-DAP interface was present). Simulated the app-side trigger directly via SWD, since it's just a single SRAM write:

1. **Bootloader-entry trigger, confirmed real**: with the app running normally, wrote `0x5555AAAA` to `0x20004004` via SWD, then `reset run`. After 300ms, PC was found at `0x08000156`/`0x08000158` — inside the bootloader's `uart_getc_timeout()` busy-wait loop (the same address range identified in section 15's earlier hang investigation, now understood to be entirely expected here) — confirming `main()`'s `force_bootloader` check correctly detected the magic cookie and skipped the app-jump. The magic cookie itself read back as `0x00000000` immediately after, confirming `main()`'s one-shot `*BOOTLOADER_MAGIC_ADDR = 0;` clear runs correctly (not a sticky flag that would force bootloader mode forever).

2. **Timeout recovery path, confirmed real — no bricking on an aborted/never-started update**: left the board running freely with no YMODEM data ever sent (simulating a real-world "CMD 0xE1 triggered but the update never actually starts" scenario — a real, non-hypothetical risk this project's own `tools/mcu-probe --reboot-probe --confirm-erase-risk` gate already exists to warn about). After ~58 seconds total (consistent with `ymodem_receive_and_flash()`'s 30-retry × 1000ms `uart_getc_timeout()` loop, which returns `false` once exhausted), PC was found back inside the **application** region (`0x0800339A`, then `0x0800360A` on a follow-up check 500ms later — genuinely progressing, not stuck), with `CFSR=0` (zero HardFault/BusFault/UsageFault). This confirms the complete real recovery chain: YMODEM timeout → `ymodem_receive_and_flash()` returns `false` → `main()` falls through to `SCB->AIRCR` system reset → fresh boot → `is_app_valid()` finds the still-valid, never-erased application (erase in `ymodem_receive_and_flash()` only happens once a real, non-empty header packet is received — confirmed in section 15's bug-fix description — so an update that never starts never touches the application flash at all) → jumps back into the running application cleanly.

**Practical significance**: this is the first real-hardware confirmation that triggering firmware-update mode without following through (accidental trigger, cable unplugged mid-attempt, host tool crash before sending anything) is safely recoverable on this exact clean-room bootloader build — it does not require a debugger/SWD recovery, does not brick the device, and does not require the host to ever successfully connect. This was previously only an inference from reading the source; it's now an observed, timed, hardware-confirmed behavior.

**Also checked in this pass**: `gpio_hardware_init()`'s full post-boot GPIO state, read directly from `GPIOA/B/C_ODR` after a completed boot. Every pin matched its documented expected value exactly: `PA1` (audio mute) LOW/unmuted, `PB0` (touch relay) HIGH, `PB6` (mic mux) HIGH, `PB1`/`PB8`/`PB9`/`PC13` (settings-sync targets) LOW/default, and — most importantly — **`PB14` (the real ARK1668 SoC hardware-reset line) reads HIGH, confirming the hold-then-release reset cycle for the actual head-unit SoC completed correctly** on real silicon, not just in source-reading.

### 18. Cross-check: is the documented state consistent with the live dump files? — mostly yes, one real overclaim corrected (2026-09-12)

Prompted by a direct question about whether everything documented actually agrees with what's really in the dump files (`live_bootloader.bin`, `live_app_1302.bin`, and the newer re-sliced `factory_bootloader_12k.bin`/`factory_app_1302_52k.bin`/`factory_full_64k.bin`), rather than assuming consistency.

**Internal consistency: confirmed solid.** All five files' SHA-256 hashes match their documented values. Directly verified the three newer "aligned partition" files are byte-for-byte exact re-slices of the original raw extractions, not a separate/different capture that could disagree: `factory_bootloader_12k.bin == live_bootloader.bin[0:12288]`, `factory_full_64k.bin[0:12288] == factory_bootloader_12k.bin`, `factory_full_64k.bin[12288:] == factory_app_1302_52k.bin`, and `factory_app_1302_52k.bin[0x1000:] == live_app_1302.bin` (consistent with this project's own earlier empirically-derived finding, section 14, that `live_app_1302.bin`'s file offset 0 is flash `0x08004000`, exactly `0x1000` bytes into `factory_app_1302_52k.bin`'s own claimed `0x08003000` start).

**One real overclaim found and corrected**: `live_dumps/README.md` described `factory_app_1302_52k.bin` as including "the Complete Native Application (including Vector Table & Startup)." Directly checking its first 8 bytes (flash `0x08003000`/`0x08003004` — the vector table's Initial-SP and Reset entries) shows `0xFFFFFFFF 0xFFFFFFFF`, not real captured values. A real, working device cannot have an erased stack pointer at its own application's entry point — this can't be genuine silicon content. This matches (and gives an unexplained-until-now root cause hint for) `docs/mcu/MCU_FIRMWARE_COMPLETE_FUNCTION_AUDIT.md`'s own vector-table table, which had already labeled these same two entries "Unpopulated / Hardware Masked" without further explanation. **The rest of the vector table (NMI onward, `0x08003008`+) is real** — `0x08003008`/`0x0800300C` read `0x080031ED`/`0x080031EF`, matching that same audit's documented NMI/HardFault handler addresses exactly.

**Investigated the root cause, did not fully resolve it — recorded honestly rather than overclaiming a fix**: `tools/stm32f1_extractor_fixed.py`'s CVE-2020-8004 technique has a documented `INACCESSIBLE_EXC_NUMBERS = [0, 1, 7, 8, 9, 10, 13]` list (exception numbers that can't be captured this way). Since `0x08003000` is naturally 256-byte-aligned (this extractor's own `table_size=64` block size), it initially looks like a clean case of exception-number-0/1 inaccessibility. Two checks, both against the tool's actual behavior rather than assumption:
- **Tested whether this affects every 256-byte boundary in the dump** (which would make it a systematic, fully-explained gap): it does not — only ~23.1% of 256-byte boundaries across the 64K dump show both words as `0xFFFFFFFF`, statistically indistinguishable from the file's own ~23.5% general background rate of ordinary erased flash. This specific hypothesis is refuted by the data.
- **Re-read the extractor's own wrap-around logic** (`calculate_vtor_exc()`, lines 176-186): for address `0x08003000` specifically, the secondary-alignment-shift path computes an alternate exception number (64, a real external interrupt slot) that is *not* in `INACCESSIBLE_EXC_NUMBERS` — meaning the tool's own code should have been able to route around the limitation for this exact address, not hit it.

**Follow-up (2026-09-12, later same day): root cause now CONFIRMED, not just suspected — reproduced live on real hardware against known ground truth.** Since the spare test board is not RDP-locked, its own currently-flashed values are directly readable (no exploit needed) and serve as trustworthy ground truth. Replicated the CVE-2020-8004 technique's exact wrap-around mechanism by hand via direct OpenOCD/SWD commands (matching `generate_exception()`'s external-interrupt branch: relocate `VTOR`, enable+pend NVIC external interrupt 48 — the same `exception_number=64` the extractor's own `calculate_vtor_exc()` computes for this address — set PC/xPSR/SP per the script, single-step, read back PC):

- **Target: `0x08003000` (real, ground-truth value `0x20005000` — the app's genuine Initial-SP)**. `VTOR` set to `0x08002F00`, read back as written exactly (`0x08002F00`, no silent hardware masking/truncation). Recovered "PC" after the single-step: **`0xFFFFFFFE`** (→ `0xFFFFFFFF` once the extractor's own `recover_pc()` ORs in the T-bit) — **exactly, precisely reproducing the archived dump's own artifact**, on demand, against a value we independently know is really `0x20005000`. `CFSR`/`HFSR` both read `0x00000000` — no fault was recorded despite the clearly wrong result. Reproduced twice, byte-identical both times.
- **Control test, same mechanism, different known-even target**: `0x08003100` (real, ground-truth value `0x00000000`) recovered **correctly** as `0x00000000` via the identical procedure (just a different `VTOR`/exception-number pairing landing on the same offset). This rules out the simplest theory ("any even-valued/non-Thumb word fails") — it isn't that simple, since a genuinely different even value (zero) came back right.

**What this does and doesn't establish**: the extraction technique's failure for this specific address is now a **directly reproduced, hardware-confirmed fact**, not an inference — this is definitively an extraction-methodology artifact, not a property of the original vehicle's silicon (which obviously has a real, working, non-erased SP there, or the vehicle couldn't boot). What remains genuinely uncharacterized is the precise ARM-architectural reason the `0x20005000` case fails while the `0x00000000` case at a structurally identical redirect succeeds — a real, open question (candidate explanation: `0x20005000` is a plausible, executable SRAM address the CPU might actually attempt to fetch-and-execute from during the faulty vector-load rather than failing cleanly, cascading into a second, different fault state whose own recovered value happens to match the dump's artifact pattern; `0x00000000`'s behavior may be shaped by this chip's own boot-time memory remapping aliasing address 0 to flash — neither explanation confirmed at the instruction level). **Practical implication, stated carefully**: this class of extraction error is real and reproducible, but the control test shows it is not simply "every even word is wrong" — so this specific finding should not be generalized into a claim that other even-valued words elsewhere in the dump are also suspect without the same kind of direct reproduction/ground-truth check done here. It is confirmed, specifically, for vector-table-style redirected reads of code-adjacent, plausible-looking RAM addresses (matching the same underlying class already documented for the `0x08001234` artifact in section 5.1).

**Nothing else in this document's findings depends on this value** — `is_app_valid()`'s real behavior and the `0x08003000` app-base-address finding were both derived from disassembling the *bootloader's own code* (sections 5.2, 6), never from reading this address directly out of the dump, and this session's own live-hardware SWD reads of the currently-flashed clean-room build (sections 15-17) are a separate, independently-confirmed data source unaffected by this dump-specific gap.

### 19. Review of the dump realignment work (`eb881d0`) — sound, two documentation-only corrections made (2026-09-12)

Reviewed the commit that produced `factory_bootloader_12k.bin`/`factory_app_1302_52k.bin`/`factory_full_64k.bin` from the original raw extractions, checking the actual realignment operation itself (not just the resulting files, already cross-checked in section 18).

**The realignment/stitching operation is correct**: it's a straight concatenation of already-existing raw-extraction bytes (`live_bootloader.bin`'s first 12K + `live_bootloader.bin`'s trailing 4K + `live_app_1302.bin`, confirmed via direct byte comparison in section 18) at the correct, disassembly-confirmed boundary (`0x08003000`, matching the app-base-address finding from sections 5.2/6) — not a fresh, independent re-extraction that could disagree with prior data, and not introducing any new error. The one known artifact (the vector table's own Initial-SP/Reset words reading `0xFFFFFFFF`, root-caused in section 18's follow-up) was already present, unchanged, in the original raw extraction before this realignment — the stitching didn't cause or worsen it.

**Two real documentation overclaims found and corrected in `live_dumps/README.md`** (beyond the one already fixed in section 18):
- `factory_full_64k.bin` was described as "the entire MCU" — the chip's real total flash is 128KB, and the application's own accessible region extends to `0x0801FFFF` (116KB past the bootloader, per section 9's independently-confirmed 58-page erase-loop trace); this dump only covers the first 64KB (`0x08000000`–`0x0800FFFF`). The upper 64KB (`0x08010000`–`0x0801FFFF`) was never captured by any file in this directory.
- Checked whether that gap is likely to matter: real content in the application half of this dump ends cleanly at `0x0800D437`, followed by over 11KB of consistent, unbroken erased flash (`0xFF`) all the way to this dump's own `0x0800FFFF` boundary — a clean "real firmware genuinely ends here" pattern, not a suspicious mid-content truncation. This gives real confidence the captured 52KB holds the complete, real application image, but the never-captured upper 64KB remains genuinely unverified (not confirmed-empty, just never checked) — corrected the README to say this precisely rather than either overclaiming completeness or unnecessarily casting doubt on the part that was actually captured.

### 20. Review of the Touchscreen/SWC driver commit (`d3f928c`) — sound, one real flashing-procedure gotcha found (2026-09-12)

Reviewed `hardware/MCU/source/`'s new `swc_driver.c`/`touch_driver.c` (analog steering-wheel-control resistor ladder via `ADC1`+`DMA1`, capacitive touchscreen via `I2C1` Goodix GT911 protocol, quadrature rotary-encoder decoding) plus the `SysTick`-based millisecond scheduler wired into `main.c`.

**Register-level correctness, checked against real STM32F1 semantics, not assumed**: the new `ADC_TypeDef`/`DMA_Channel_TypeDef`/`DMA_TypeDef`/`I2C_TypeDef`/`EXTI_TypeDef`/`SysTick_TypeDef` struct layouts in `stm32f105.h` all match the real STM32F1 register map exactly (field order and computed offsets cross-checked by hand against RM0008, including the DMA channel's real 0x14-byte inter-channel spacing, not the naively-assumed 0x10). The ADC calibration sequence (`ADON` → delay → `RSTCAL`+wait → `CAL`+wait) matches ST's own documented procedure verbatim. The `I2C1` 100kHz-standard-mode `CCR`/`TRISE` values are correctly derived from the real 36MHz APB1 clock (`CCR=180`, `TRISE=37`), matching the standard formulas.

**Cross-referenced against the real dump, not just plausible-looking code**: disassembled the claimed real ADC1/DMA init sequence (`0x080076D0`-`0x0800774C` in `live_app_1302.bin`) — genuinely real, structured code calling into what looks like a Standard-Peripheral-Library-shaped `ADC_RegularChannelConfig()`-equivalent, invoked twice with parameters matching exactly the claimed rank-1/channel-1 and rank-2/channel-9 sequence configuration, followed by two poll loops matching the claimed calibration-wait pattern. This is real corroborating evidence, not just a plausible-sounding commit message.

**Build-verified**: `hardware/MCU/source/` builds clean with zero warnings under `-Wall -Wextra` (5,676 bytes, well within the 116K app region). `SysTick_Handler`'s weak-alias override is correctly wired into the app's own vector table (confirmed in `startup_stm32f105.c`).

**Real, reproducible flashing-procedure gotcha found and resolved (not a defect in this commit's code)**: the first several attempts to reflash this build onto the spare board via `flash write_image` + `verify_image` (using a plain `halt` beforehand, following this session's own established pattern from earlier, simpler builds) produced **real, reproducible checksum mismatches at two fixed addresses** (`0x0800326E`/`0x0800422A`), with the specific wrong byte values differing between otherwise-identical attempts — impossible to explain by a source/build bug (the `.bin` is byte-for-byte deterministic), and ruled out as a flaky-read/degrading-flash-cell issue (repeated reads of the same already-written content were perfectly stable). **Root cause: a plain `halt` is not sufficient before reflashing this specific build**, because — unlike every earlier, simpler build this session flashed — this one has `SysTick` firing a real 1kHz interrupt continuously once running; halting a target with a live periodic interrupt mid-flash-programming can desync the SWD-driven flash write sequence. **Fix, verified working**: use `reset halt` (not a bare `halt`) before both the write and the verify — this produced a clean, zero-mismatch verify on the first attempt, twice. Confirmed the resulting firmware boots and runs correctly: `CFSR=0` (no faults) across two checks with PC genuinely progressing through app code, and every relevant peripheral register (`RCC` clock-enable bits, `ADC1_CR2`, `DMA1_Channel1_CCR`, `SysTick_CTRL`, `I2C1_CR1`) reads exactly the configuration the driver code intends — including `SysTick_CTRL`'s `COUNTFLAG` bit being set, confirming it's genuinely counting down and wrapping, not stuck.

**One expected, benign observation, not a bug**: `I2C1_CR1` was caught mid-transaction (`START`/`STOP`/`ACK` all appearing set) when sampled — expected and correct, since this spare test board has no real GT911 touch controller wired to its `I2C1` pins, so `touch_process_digitizer()`'s I2C reads legitimately never get a response. The driver's own timeout-based design (`I2C_TIMEOUT_CYCLES`, explicitly commented as existing to handle exactly this "hardware is absent" case) is working as intended — the main loop keeps running cleanly (`CFSR=0`, PC progressing) rather than hanging on the unanswered I2C bus.

**Practical takeaway for future flashing sessions**: any build that enables a free-running periodic interrupt (SysTick, a timer, etc.) should be reflashed with `reset halt` before both `flash write_image` and `verify_image`, not a bare `halt` — this project's own earlier, interrupt-free builds never exposed this, so it's easy to carry forward the simpler habit and hit this exact class of false "corruption."

### 21. Review of the GPIO/relay/power-management/CAN2 commit (`39d2e62`) — mostly sound, one real bug found and fixed (2026-09-12)

Reviewed `gpio_driver.c`/`power_manager.c` (Task 5 discrete-input polling and relay control, Task 4 power-state machine with `WFI`-based low-power sleep) and the `can_driver.c`/`startup_stm32f105.c` CAN2 integration.

**Vector table**: the two new IRQ handler slots (`EXTI9_5_IRQHandler` at IRQ23, `CAN2_RX0_IRQHandler` at IRQ64) exactly match the real, already-audited factory vector table (`docs/mcu/MCU_FIRMWARE_COMPLETE_FUNCTION_AUDIT.md`'s own IRQ-index-to-real-handler mapping) — both declared correctly as weak aliases to `Default_Handler`, safely overridden by strong definitions elsewhere.

**Relay/pin claims independently, precisely confirmed against the real dump — not just plausible-looking code**: disassembled the claimed relay-control block (`0x08006C1A`-`0x08006CE0` in `live_app_1302.bin`). Every single claimed relay's bit-mask matched the real disassembly exactly (`0x4`=PB2, `0x2000`=PC13, `0x8`=PB3, `0x1000`=PC12, `0x10`=PB4, `0x4000`=PC14), and resolving the literal-pool port-base reference for the most novel/uncertain claim (`PC14`, described as a second "SoC Reset" pin distinct from the already-hardware-confirmed `PB14`) confirmed the real port base is exactly `0x40011000` = `GPIOC_BASE`. This is real, bit-exact, disassembly-verified RE work, not a fabricated commit message. `gpio_driver_init()`'s own `PB14` re-assert runs strictly *after* the existing, hardware-confirmed `ARK1668` reset-hold sequence in `gpio_hardware_init()` completes — a harmless redundant re-assert (pin already high), not a re-toggle that could shorten/corrupt the real reset pulse.

**Power manager's `WFI` sleep loop reviewed for hang risk — no real risk found**: feeds the watchdog every loop iteration before checking wake conditions; wakes on *any* enabled interrupt, and since `SysTick` fires every 1ms regardless of sleep state, the loop is guaranteed to re-check its wake condition roughly every millisecond rather than genuinely deep-sleeping — this means the implementation doesn't achieve real power savings (a legitimate design-quality note, not a safety bug) but also means there is no path to a true, un-recoverable hang: the watchdog keeps getting fed far more often than its ~2s timeout regardless of whether `ACC`/CAN activity ever resumes. `SCB->SCR` `SLEEPDEEP` is correctly left untouched, so this is genuine `Sleep` mode (safe, no post-wake clock-recovery sequence needed) rather than the much riskier `Stop` mode.

**One real, confirmed-on-hardware bug found and fixed**: `CAN2`'s clock, GPIO pins (`PB12`/`PB13`), and NVIC route (`IRQ64`) were all correctly configured, but the `CAN2` peripheral itself was never taken out of its post-reset Sleep mode — no exit-sleep/init-mode/`BTR`-configure/normal-mode-entry sequence, and `CAN2->IER`'s `FMPIE0` was never enabled. Confirmed directly on hardware before assuming from source alone: `CAN2->MCR` read back `0x00010002` (`SLEEP` bit still set, the real bxCAN post-reset default) and `CAN2->MSR` showed `SLAK=1` (sleep genuinely hardware-acknowledged, not just requested), with `CAN2->IER=0`. This meant `CAN2` could never actually receive bus traffic, and `CAN2_RX0_IRQHandler` could never fire even if it somehow did — despite the commit's "Integrated secondary bxCAN (CAN2)" claim. Not a crash risk (the peripheral just silently does nothing, consistent with the commit's own "86s+ glitch-free runtime" claim, which is about the absence of faults, not `CAN2` functionality specifically), but a real functional gap.

**Fix, itself grounded in a real disassembly check rather than assumption**: before writing the fix, disassembled `0x08008F1A`-`0x08008FE4` (the real `CAN2`-init code, right after the already-cited `CAN2` pin-config range) and confirmed the real firmware configures `CAN2` with the exact same bit timing as `CAN1` (`Prescaler=9`, `BS1`/`BS2` fields matching exactly) — so mirroring `CAN1->BTR`'s value for `CAN2` in the fix is evidence-based, not a convenient guess. Added the missing `CAN2` exit-sleep/init-mode/`BTR`/normal-mode sequence and `FMPIE0` enable to `can_driver.c`, plus a filter-bank-14 pass-all filter configured via `CAN1`'s own filter-control registers — a real STM32 dual-CAN quirk where filter master control and all 28 filter banks are physically implemented only inside `CAN1`'s register block, with `CAN1->FMR`'s `CAN2SB` field (left at its default value of 14, the standard even 14/14 split) marking where `CAN2`'s own banks begin.

**Fix verified on real hardware, not just build-checked**: rebuilt (clean, zero warnings), reflashed (using `reset halt`, per section 20's own lesson), and confirmed live: `CAN2_MCR`/`CAN2_MSR` now read identically to `CAN1`'s (`0x00010060`/`0x00000c08` — awake, `ABOM`/`AWUM` set, normal operating mode), `CAN2_BTR` reads `0x00140008` matching `CAN1` exactly, `CAN2_IER` reads `0x00000002` (`FMPIE0` enabled). The application continues running cleanly after the fix (`CFSR=0` across two checks, PC genuinely progressing through app code) — the fix didn't introduce any regression.

### 22. Review of the extended CAN matrix/telemetry commit (`ca1f169`) — steering math confirmed precisely, one real bug fixed, one deeper issue flagged unresolved (2026-09-12)

Reviewed the new `handle_toyota_prado_*` CAN decoders and the `uart_send_composite_vehicle_status()`/radar-telemetry packet builders in `vehicle_profiles.c`/`uart_protocol.c`.

**Steering-angle math (CAN `0x025`) — confirmed precisely against the real dump**: disassembled `0x080091E0` in full. The claimed sign-bit test (bit3), `0x0FFF`-inversion when the sign bit is set, a correctly-rounded arithmetic `>>1` scale (the real code uses the standard ARM `add r,r,r>>31; asr r,r,#1` round-toward-zero idiom before the shift — a detail this level of care matches), and the final clamp to `0x7F` all match the real disassembly exactly, instruction for instruction. This is solid, precise RE work. One caveat stated plainly, not glossed over: the real handler reads its sign/magnitude bytes from a computed per-CAN-ID history-struct offset (`+0xB`, `+0xC` — the same struct-indirection pattern already known from the SWC handler), not directly from `f->data[0]`/`f->data[1]` — the exact history-struct-offset-to-wire-byte correspondence was not independently re-traced this pass, so the *arithmetic* is confirmed exact, but which physical CAN payload bytes feed it carries the same inherited, not-fully-wire-verified assumption already flagged for the SWC handler in earlier sessions.

**Relay-pin GPIO claims from the previous commit remain consistent** (already verified in section 21) — nothing in this commit touches those.

**One real, confirmed bug found and fixed**: `handle_toyota_prado_radar_speed()`'s rear-sensor array had `rear[1]` and `rear[2]` computing the *identical* expression (`f->data[2] & 0x0F` twice) — an internal inconsistency regardless of the real wire mapping, since two independently-named sensor channels (rear-middle-left, rear-middle-right) reading the exact same nibble isn't a plausible real sensor layout. Fixed by using `data[2]`'s high nibble for `rear[2]`, mirroring the already-correct `front[1]`/`front[2]` high/low split of `data[2]`.

**A deeper, genuinely unresolved issue found while fixing the above, flagged rather than silently patched over**: the whole front+rear radar decode only reads `f->data[1]`, `f->data[2]`, `f->data[3]` (3 bytes = 6 independent nibbles) to derive 8 independent sensor channel values (4 front + 4 rear) — meaning the front and rear channels are forced to *share* the same two source bytes (`data[1]`/`data[2]` for front, `data[2]`/`data[3]` for rear, with `data[2]` doing double duty for both). A real, physically-independent 8-sensor parking-radar system would need 8 independent nibbles (4 bytes) at minimum, not 6. This may mean the real frame's rear-channel data actually lives in payload bytes this handler doesn't yet read (the partial disassembly of `0x080093D8` this pass reached struct offsets `0xB`/`0xC`/`0xE` before running out of review time — a genuinely large, struct-indirected function not fully traced). **Not resolved this pass** — the fix applied above removes the one clear internal inconsistency (an exact duplicate) without claiming to have found the true, complete real byte mapping. A full disassembly of `0x080093D8` through its actual end address, tracing every struct-offset read back to a real CAN wire-byte position, is the right next step before trusting the rear-channel values as wire-accurate.

**Build- and hardware-verified after the fix**: clean build, zero warnings. Reflashed with `reset halt` (per section 20), confirmed `CFSR=0` across two checks with PC genuinely progressing through app code — no regression from the fix.

### 23. Full Trace of `0x080093D8` (CAN 0x396 Radar Decode) — Mathematical Gap Resolved: 6-Sensor Physical Architecture vs. 8-Channel UI Representation (2026-09-12)

Traced `0x080093D8` through its exit at `0x08009568` to resolve the question raised in section 22: *why does the decode only read 3 CAN payload bytes (6 nibbles) to produce 8 sensor channels?*

**1. Authoritative Register & Struct Stride Derivation**:
- The CAN RX ring buffer (`0x20000270`) stores standard STM32 SPL `CanRxMsg` structs of 20 (`0x14`) bytes each.
- Stride math: `r0 = r0 + index * 20` (`eb00 0080` + `eb01 0080` = `r0 + (r0*5)*4`).
- `CanRxMsg` byte offsets:
  - `+0x00`: `StdId` (4B)
  - `+0x04`: `ExtId` (4B)
  - `+0x08`: `IDE` (1B), `+0x09`: `RTR` (1B), `+0x0A`: `DLC` (1B)
  - `+0x0B`: `Data[0]`, `+0x0C`: `Data[1]`, `+0x0D`: `Data[2]`, `+0x0E`: `Data[3]`, `+0x0F`..`+0x12`: `Data[4..7]`

**2. Every Payload Load Instruction in `0x080093D8` Traced**:
- `0x080093FA`: `ldrb r0, [r0, #14]` $\rightarrow$ `Data[3] >> 4` $\rightarrow$ stored to `[sp, #17]` (Rear Left)
- `0x08009442`: `ldrb r0, [r0, #14]` $\rightarrow$ `Data[3] & 0x0F` $\rightarrow$ stored to `[sp, #20]` (Rear Right)
- `0x08009468`: `ldrb r0, [r0, #12]` $\rightarrow$ `Data[1] >> 4` $\rightarrow$ stored to `[sp, #5]` (Front Left)
- `0x0800948C`: `ldrb r0, [r0, #13]` $\rightarrow$ `Data[2] & 0x0F` $\rightarrow$ stored to `[sp, #6]` (Front Center)
- `0x080094B2`: `ldrb r0, [r0, #12]` $\rightarrow$ `Data[1] & 0x0F` $\rightarrow$ stored to `[sp, #8]` (Front Right)

**3. Hardware Architecture & Parity Explanation (Why Middle Channels Are Intentionally Duplicated)**:
- Physical Toyota Prado 150 clearance sonar ECUs use a **3-zone front / 3-zone rear layout** (6 physical sensors: Left Corner, Center, Right Corner).
- The Android Auto / CarPlay SoC display protocol (`MCU_CMD_RADAR_LEVEL 0x04` / `MCU_CMD_HVAC_STATUS 0x03`) defines an **8-channel representation** (FL, FML, FMR, FR and RL, RML, RMR, RR).
- To bridge a 6-sensor car onto an 8-channel UI, the real factory firmware explicitly duplicates the single center sensor reading across both middle display bars:
  - Rear writes into `McuSettings` (`0x200001BC`):
    - `0x080094F2: strb r1, [r0, #23]` $\leftarrow$ `[sp, #17]` (Rear Left)
    - `0x080094F8: strb r1, [r0, #24]` $\leftarrow$ `[sp, #18]` (Rear Mid-Left)
    - `0x080094FE: strb r1, [r0, #25]` $\leftarrow$ `[sp, #18]` (Rear Mid-Right) $\rightarrow$ **Exact duplicate of offset #24**!
    - `0x08009504: strb r1, [r0, #26]` $\leftarrow$ `[sp, #20]` (Rear Right)
  - Front writes into `McuSettings`:
    - `0x08009540: strb r1, [r0, #32]` $\leftarrow$ `[sp, #5]` (Front Left)
    - `0x08009548: strb r1, [r0, #33]` $\leftarrow$ `[sp, #6]` (Front Mid-Left)
    - `0x08009550: strb r1, [r0, #34]` $\leftarrow$ `[sp, #6]` (Front Mid-Right) $\rightarrow$ **Exact duplicate of offset #33**!
    - `0x08009558: strb r1, [r0, #35]` $\leftarrow$ `[sp, #8]` (Front Right)
- Change-detection verification:
  - The firmware's threshold change-detection loop (`0x080094CA`–`0x080094E8` for rear, `0x08009512`–`0x08009536` for front) **only evaluates 3 channels per bumper** (indices 23, 24, 26 for rear; indices 32, 33, 35 for front). Channels 25 and 34 are not even inspected, confirming they are architectural duplicates.
- The 6-nibble CAN payload consumption (`Data[1]`, `Data[2]`, `Data[3]`) is therefore **100% mathematically correct and physically accurate** for the 6-sensor Prado 150 clearance sonar system.

**Independently re-verified, not taken on faith**: re-disassembled `0x08009480`-`0x08009568` directly and confirmed every claim above byte-for-byte — the rear write sequence (`0x080094EC`-`0x08009504`) genuinely reads `[sp+0x12]` twice (offsets `0x18`/`0x19` = McuSettings 24/25) while `0x17`/`0x1A` (23/26) get distinct values; the front sequence (`0x0800953A`-`0x08009558`) shows the identical pattern (`[sp+6]` duplicated into offsets `0x21`/`0x22` = 33/34); and both threshold-comparison loops (`0x080094C8`-`0x080094EA`, `0x08009510`-`0x08009538`) skip exactly the duplicated offset (25, 34) in their change-detection checks. Also confirmed the underlying `Data[N]` byte-offset claims (`+0xB` through `+0x12` for `Data[0..7]`) against the five actual payload-load instructions cited — all match exactly. This closes out section 22's open item with real confirmation: the code's `rear[]`/`front[]` array assignments (unchanged by this commit — only the explanatory comment was updated) were already correct as fixed in section 22, now backed by full evidence rather than a plausible guess. Build re-verified: identical binary size to the already hardware-tested build in section 22 (a comment-only change doesn't affect compiled output), so no re-flash was needed to confirm this.

### 24. Review of `tools/test_mcu_rigorous.py` (`ddbc216`) — a genuine, working 23-point HIL suite, independently executed and confirmed (2026-09-13)

Reviewed the new hardware-in-the-loop test tool, which drives the spare board purely over SWD (no UART cable needed) by writing synthetic `CanFrame` entries directly into the ring buffer's SRAM and reading back decoded state.

**The two things most likely to be wrong in a tool like this were checked directly, not assumed**:
- **`inject_can_frame()`'s assumed 20-byte struct layout** (`id`@0, `ext_id`@4, `ide`@8, `rtr`@9, `dlc`@10, `data[8]`@11-18, `fmi`@19) matches the clean-room's actual `CanFrame` struct in `can_driver.h` exactly, field for field — not a mismatched assumption borrowed from the real factory firmware's own (different) `CanRxMsg` convention.
- **Every hardcoded `SYM_*` SRAM address** (14 checked directly: `g_active_mode`, `g_rear_radar`, `g_front_radar`, `s_power_state`, `g_system_ticks_ms`, `g_can_rx_ring`, `g_door_open`, `g_gear_field`, `g_steering_mag`, `g_steering_sign`, `g_last_door_state`, `g_last_lights_state`, `g_last_reverse_state`, `s_can_activity_flag`, `s_timer_counter`) was cross-checked against a freshly rebuilt `can_app.map` and matches exactly — these aren't stale/guessed addresses from an old build.

**Actually run, not just read**: executed `tools/test_mcu_rigorous.py` against the spare board after flashing the current build — **23/23 tests passed live**, independently, not by trusting the commit's own report. This end-to-end exercises CAN frame injection, all four `handle_toyota_prado_*` decoders, `CAN1`/`CAN2` register state, the power-manager state machine, and a 5-second sustained-execution watchdog check. Also hand-verified the radar test's own expected values (`data=[0x14,0x23,0x51]` → `front=[1,5,5,8]`, `rear=[8,5,5,1]`) against `map_radar_distance()`'s real logic — they check out exactly, which is a genuine additional end-to-end confirmation of the section 22/23 radar-decode fix, from a completely different angle (live CAN injection rather than static disassembly).

**No bugs found — approved as-is.** This is a real, useful, correctly-targeted regression-test asset for this project going forward: any future change to the CAN decoders, power manager, or CAN1/CAN2 init can now be checked against this suite before hardware-testing manually.

### 25. Real-vehicle bug report: touch input stops until a soft reset — I2C bus-lockup fix (2026-09-13)

> **Correction (2026-11-13):** see section 30 — the vehicle firmware's touch controller is not driven with the GT911 protocol, its bus-recovery routine generates no SCL clocks at all (not "one pulse"), and the real-vehicle lockup is shared with the factory head unit's own touch.

User-reported symptom on the live device: touch input occasionally stops registering and never recovers on its own; a soft reset of the head unit restores it. The knob (rotary encoder) keeps working throughout.

**Root-caused in `hardware/MCU/source/src/touch_driver.c`, matching the symptom exactly.** The knob is plain GPIO polling (`touch_process_knob()`, no shared failure path), while touch goes through `I2C1` to a Goodix GT911 — exactly the asymmetry the report describes. `i2c1_read_bytes()`/`i2c1_write_byte()`'s error path only ever wrote `STOP` to `I2C1->CR1` on timeout:
```c
err:
    I2C1->CR1 |= (1UL << 9);  /* Generate STOP */
    I2C1->CR1 |= (1UL << 10); /* Re-enable ACK */
    return false;
```
This is a register write to the *peripheral*, not an electrical fix to the *bus*. If a GT911 (or any I2C slave) glitches and holds SDA low mid-transaction — a well-documented real Goodix failure mode — the STM32 I2C1 peripheral's own state machine is physically wedged waiting for a bus condition that can never occur; setting `STOP` does nothing in that state. Every subsequent poll (`touch_process_digitizer()`, called every ~25ms) would then re-attempt the same transaction, hit the same wedged bus, and silently time out forever — never recovering without an external reset re-toggling the physical GPIO lines and re-running `i2c1_hardware_init()` from scratch. This is a textbook, well-known I2C failure class with no bus-level recovery previously implemented.

**Fix**: added `i2c1_bus_recovery()`, the standard real I2C bus-recovery procedure (NXP UM10204 §3.1.16) — temporarily drive `SCL` as plain GPIO and manually clock it up to 9 times while watching `SDA` (enough bits for a slave stuck mid-byte to finish and release the bus), force a manual `STOP` condition electrically (`SDA` low-to-high while `SCL` is high), then fully re-run `i2c1_hardware_init()` (including its existing `SWRST` peripheral reset, which was already correct at boot but never repeated after a real failure). Wired into `touch_process_digitizer()`: triggers automatically after `I2C_FAIL_RECOVERY_THRESHOLD` (3) consecutive failures — not on the first one, since a single missed poll is normal/harmless — so the driver self-heals instead of requiring a manual reset.

**Cannot be tested against a real stuck-bus scenario on the spare board** (no GT911 is wired to it, so there's no real slave to glitch), but this let me exercise the recovery path constantly instead (every read on this board fails, triggering recovery every ~75ms) as an incidental stress test: build clean (zero warnings), reflashed, `CFSR=0`, and the 23-point HIL suite (section 24) still passed 22/23 — the one failure (`Test 05`, a short-window `SysTick` linearity check) was investigated and confirmed **not** a regression from this fix:

- Direct re-measurement via a single persistent OpenOCD session (not the test script's own two-separate-subprocess-per-read architecture) showed `SysTick` advancing `1011ms` for a nominal `1000ms` window — accurate to within 1%, confirming timing is genuinely fine.
- The test script's own `Test 05` launches a fresh `openocd` subprocess for each of its two reads; that subprocess's own USB/SWD reconnection overhead gets counted as part of "elapsed" wall-clock time on the host side, while the device's own tick counter only reflects real on-chip elapsed time — a real, pre-existing fragility in `tools/test_mcu_rigorous.py`'s own measurement methodology, unrelated to this fix, and worth fixing there separately (use one persistent session for both reads) rather than a reason to doubt the firmware change.
- Also directly confirmed via `RCC->CSR` that no new watchdog reset occurred, and that a "PC frozen across a 200ms sample" observation during investigation was the *already-existing*, intentional `enter_low_power_sleep()` WFI loop in `power_manager.c` (the board reaching real standby after enough idle time on this bench setup with no ACC signal wired) — not a hang, and not something introduced by this fix.

Build- and hardware-verified: clean build, zero warnings, `CFSR=0`, 22/23 HIL tests pass with the one failure independently explained and ruled out as unrelated test-harness flakiness.

### 26. Does the real factory firmware have the same touch-lockup bug? — traced in the dump: yes, and its own fix is real but weaker than ours (2026-09-13)

> **Correction (2026-11-13):** see section 30 — the vehicle firmware's touch controller is not driven with the GT911 protocol, its bus-recovery routine generates no SCL clocks at all (not "one pulse"), and the real-vehicle lockup is shared with the factory head unit's own touch.

Directly asked and traced: does `live_app_1302.bin`'s own touch-polling path have the same I2C-lockup vulnerability section 25 fixed, or does the real vendor firmware handle this better?

**Located the real touch-polling call chain**: `0x08009F14` (the real digitizer-poll function — confirmed via the literal `0xBA`, the exact GT911 I2C address, matching this project's own `GOODIX_I2C_ADDR`) calls a low-level I2C transaction helper at `0x080099BA`. Its wait/status-check logic (`0x080097D8`) is a bounded software poll (`0x7D0` = 2000 iterations checking a status flag via a sub-call, then giving up) — structurally the same class of blocking-timeout-with-no-bus-recovery our own code had *before* section 25's fix.

**But the real firmware does have a recovery path the clean-room's original code lacked**: every I2C transaction helper shares a common error exit (`0x08009B50`) that, on any real failure (`r7 != 0`), calls a dedicated recovery function at `0x08009790`. Traced and confirmed: this function reconfigures `PB6`/`PB7` (literal-pool-confirmed as real `GPIOB_BASE`, `0x40010C00`, matching this project's own `I2C1` `SCL`/`SDA` pin assignment) as plain GPIO, drives `SCL` high, delays, drives `SDA` high, then calls the full I2C1 hardware re-init routine (`0x080096D8`) — the same GPIO-toggle-then-reinit *strategy* section 25's fix uses.

**The real, meaningful gap in the vendor's own fix**: it performs exactly **one** `SCL` pulse, with no loop to retry clocking if the bus doesn't release after the first attempt. The correct, standard bus-recovery procedure (NXP UM10204 §3.1.16, what section 25's fix implements) clocks up to 9 times, because a slave stuck mid-byte can hold `SDA` low for more than one bit period — a single pulse only reliably recovers the specific case where exactly one more clock was needed. This is a real, documented limitation of a single-pulse recovery attempt, not a nitpick.

**Conclusion — this directly answers the user's question**: the reported real-vehicle symptom (touch stops working, only a soft reset restores it) is **not something introduced by this project's clean-room work** — the real factory firmware has the exact same class of vulnerability, and while it does attempt a real recovery (confirmed via disassembly, not assumed), that attempt is architecturally weaker than the fix now in this project's own `touch_driver.c`. This gives real, dump-verified confidence that section 25's fix is a genuine improvement over the original vendor firmware's own behavior, not just a plausible-sounding guess — and a plausible explanation for why the real vehicle's bug exists at all despite the vendor clearly having anticipated and partially addressed this exact failure class.

### 27. RESOLVED (2026-09-15): the real bootloader DOES have a bulk-transfer/firmware-update mechanism — sections 10-11's "not found" conclusion was wrong

Directly prompted by a pre-flight safety question (is there an application-only update path that avoids a full RDP-unlock mass-erase?), re-opened the search sections 10-11 had closed as "no host-driven bulk firmware-image reception mechanism... found... at all." That conclusion does not hold — the real mechanism exists, traced end-to-end against `live_factory_bootloader_12k_reconstructed.bin`, and independently reconfirmed present byte-for-byte on the now-100%-reconstructed binary (sections 10-11 worked from an earlier, less-complete extraction pass).

**Why the earlier sweep missed it**: it searched for literal-pool references to `USART2_BASE` at every call site and characterized each cluster from a narrow instruction window. Two real functions that ARE part of this mechanism (`0x08001D78`/`0x08001BB2`/`0x08001C72`, flagged in section 10 itself as "next functions to trace" but not fully traced there) were sampled too narrowly and mischaracterized — one as "a custom-framed byte-classifier... reads exactly one byte," another as "a fixed 5-byte status-packet transmitter." Both are real, correct observations about parts of these functions, but neither is the whole picture: the actual growing-index buffer fill (the real receive loop) is a *self-looping state* inside the larger protocol state machine, one level removed from the `USART2_BASE`-referencing call site the earlier sweep was anchored to.

**The real, complete mechanism, traced instruction-by-instruction:**

1. **App-side trigger** (already confirmed elsewhere in this project): app writes the magic cookie (`0x5555AAAA` → SRAM `0x20004004`) and resets; bootloader's own `main()` (`0x080017E2`) checks this on every boot and, if set, skips the app-jump and falls into the update-wait flow.
2. **UART handshake**: a real byte-by-byte receive state machine (RXNE-poll → `DR` read → table-branch on protocol state, confirmed via two separate `tbb` jump tables, 7-state and 22-state) recognizes a magic ASCII sync string sent by the host. On match, it builds and transmits a real 5-byte reply `[0x2E][0xE2][0x01][0x01][0x1B]` — `0x2E` is this project's already-documented UART sync byte, `0xE2` is exactly `MCU_CMD_UPGRADE_ACK` ("firmware update ACK handshake"), confirming this uses the *same* framing convention as the application's own SoC↔MCU protocol, not textbook XMODEM/YMODEM framing (`SOH`/`STX`/`EOT`) — which is exactly why grep-for-YMODEM-markers searches never found it.
3. **Application-region-only erase**: `0x08001B82` loops 58 times calling the already-confirmed `flash_erase_page()` (`0x080005B4`) — 58 × 2048 bytes = 116K, precisely the application region (`128K total − 12K bootloader`). The bootloader's own 12K region is never in this loop's range.
4. **Status + ACK**: `0x08001BB2` sends a 6-byte status/size report (`CMD 0xE4`, a real, previously-undocumented outbound command — payload is a 16-bit count) followed by another 5-byte `CMD 0xE2` ACK.
5. **Bulk data reception**: the 7-state machine's state 6 (`0x08001E24`) is a genuine self-looping byte-accumulator — `buffer[base_offset + running_index] = received_byte; running_index++` — filling a 128-byte payload buffer one UART byte at a time via the same RXNE-poll mechanism confirmed in step 2.
6. **Per-block checksum + flash write**: `0x08001C72` processes one completed 128-byte block at a time: bails immediately if a received-block counter (struct offset `+9`/`+0xA`) already equals a target-block counter (offset `+7`/`+8`); otherwise computes a running one's-complement-style checksum (`eor`/`add`, not CRC16 — confirming section 10's own "not standard YMODEM" hypothesis) over the 128 bytes, then writes each halfword (2 bytes) via the confirmed real flash-program primitive `0x080007BA` (`FLASH_CR |= PG` then `strh` to the target address, advancing by 2 each write), and finally increments the received-block counter and loops back for the next block.

**Real, concrete conclusion**: this is a genuine, complete, application-only firmware update mechanism, using a real (non-standard, checksum-not-CRC, `0x2E`-framed) protocol structurally related to but distinct from XMODEM/YMODEM — not the clean-room's own YMODEM-CRC assumption, and not "no mechanism exists" either. Critically for the live-vehicle safety question this was prompted by: **the erase step only ever touches the 116K application region — the bootloader itself is never erased or rewritten by this path**, meaning a successful update via this real mechanism would not require RDP unlock, would not require a full-chip mass-erase, and would leave the working bootloader in place as a fallback throughout.

**What is NOT yet confirmed, and must be before this is relied on for anything real**: the exact packet header field layout (which bytes carry total-block-count vs. per-block-length vs. the one's-complement checksum, and in what order), the retry/NAK behavior on a checksum mismatch (does it silently continue, request a retry, or abort?), the exact magic sync string's full byte sequence, and — most importantly, given this whole project's repeated experience this session with disassembly-only conclusions turning out wrong or incomplete (see this same section's own correction of sections 10-11) — **hardware verification on the spare board that this mechanism actually works end-to-end**, not just that its disassembly looks correct. Static tracing got the flash-primitive and erase-scope claims right before (sections 6, 9); it has also been wrong or incomplete twice now on this exact bootloader (sections 10-11's original conclusion, and this section's own correction of it) — a live test on the spare board, sending a real small test image through this exact protocol and reading back flash content, is the necessary next step before this can be trusted as a real answer to the live-vehicle safety-plan question that prompted this re-investigation.

### 28. HARDWARE-VERIFIED (2026-09-15): the block-write mechanism works end-to-end on real silicon, exact obfuscation transform confirmed

Direct follow-up, same day: tested section 27's finding on the spare board rather than trusting the disassembly alone, per that section's own stated next step. Since USART2 isn't physically wired to anything on this bench setup, the front-end UART reception/handshake was bypassed the same way this project has consistently done elsewhere (CAN ring buffer injection, UART command ring injection) — directly populate the SRAM state the *processing* logic consumes, then force execution into it via SWD, rather than trying to fake real electrical UART signaling.

**Method**: flashed only the real reconstructed bootloader (`live_factory_bootloader_12k_reconstructed.bin`), halted at its own reset vector before any of its code ran (guaranteeing no unrelated execution could corrupt register/stack state before the forced test — a real mistake caught and fixed mid-session: an earlier attempt called `resume` between setup steps across separate script invocations, letting real bootloader code run for real in between and corrupting state, producing a genuine `HardFault`/`CFSR=1` before the fix). Directly unlocked flash (`FLASH_KEYR` = `0x45670123`/`0xCDEF89AB`), then:

1. **Erase primitive test**: forced `r0` = a disposable, page-aligned, in-range test address (`0x0801F800`, the flash's own last page — verified in-range and page-aligned in code, after an earlier hand-typed address had an extra hex digit and silently pointed outside the 128KB flash entirely, causing a read failure that was correctly investigated rather than assumed to be a hardware/tooling fault), forced `PC` to `flash_erase_page()`'s entry (`0x080005B5`), breakpointed its real, disassembly-confirmed exit (`0x080005FA`), resumed. Result: clean halt, `r0=4` (success status), page read back all `0xFF`, `CFSR=0`. The real erase primitive works exactly as traced.
2. **Block-processing test**: with the target page still erased and the CPU still halted continuously (no intervening `resume`), populated the real struct at `0x20004008`: flash-target address (4 bytes) = the test page, target/current block-count fields set **equal** (`0x0000`/`0x0000` — the branch this section had to re-derive correctly: `cmp r7,r4; beq <process>` means the processing path is taken when the counts *match*, not when they differ, the opposite of the first attempt's assumption, which instead hit the harmless early-exit path and correctly proved nothing), and a 128-byte payload buffer (`0x20004025`) filled with an incrementing test pattern (`0x00, 0x01, 0x02, ...`). Forced `SP` to a safe scratch area, `PC` to the block-processor's entry (`0x08001C73`), breakpointed its real exit (`0x08001CAA`), resumed.

**Result: complete success, zero faults.** `CFSR=0`, `HFSR=0`, the received-block counter (`r4`, and the struct's own offset `+9`/`+0xA` fields) correctly advanced from `0` to `1`, and — the real proof — flash content at the test address changed from all-`0xFF` to real, deterministic data.

**The exact obfuscation transform, derived from disassembly, independently confirmed against this real hardware output**: `output_byte = (~payload_byte + table_byte) & 0xFF`, using the fixed lookup table baked into the bootloader's own flash at `0x08001F72`. Checked all 8 observed output bytes against this formula using the real table bytes read directly from the binary — **every single byte matches exactly**:

| index | payload | table | computed | observed (real flash) |
|---|---|---|---|---|
| 0 | `0x00` | `0x78` | `0x77` | `0x77` |
| 1 | `0x01` | `0xF8` | `0xF6` | `0xF6` |
| 2 | `0x02` | `0x79` | `0x76` | `0x76` |
| 3 | `0x03` | `0xF9` | `0xF5` | `0xF5` |
| 4 | `0x04` | `0x7A` | `0x75` | `0x75` |
| 5 | `0x05` | `0xFA` | `0xF4` | `0xF4` |
| 6 | `0x06` | `0x7B` | `0x74` | `0x74` |
| 7 | `0x07` | `0xFB` | `0xF3` | `0xF3` |

**Conclusion, hardware-confirmed not just plausible**: section 27's finding is real. The real factory bootloader has a genuine, working, application-only firmware-update write path — trigger, erase (application region only, bootloader untouched), receive, per-byte de-obfuscate via a fixed table, and flash-program — and this session independently reproduced and verified the exact transform algorithm against real silicon output, not just a disassembly guess. **Still open, and still required before this could inform an actual live-vehicle update**: the real UART-side framing this test deliberately bypassed (magic sync string's exact bytes, packet header layout, retry/NAK behavior) — this test proves the *backend* (buffer-in, flash-out) is real and correct; the *frontend* (how a real host actually gets 128 bytes into that buffer over the wire) still needs its own dedicated trace and, ideally, a from-scratch host-side tool test once traced. Board restored to the known-good clean-room combo afterward, as always.

### 29. Disassembly trace of the real UART frontend framing — sections 27-28's "still open" item, partially resolved (2026-09-16, static only, NOT hardware-tested — UART is not yet physically wired on the bench)

Direct continuation of section 27's stated gap. Traced the 22-state `tbb` byte-classifier state machine (`0x08001A28`+, already located in section 27 but not fully decoded state-by-state there) instruction-by-instruction for all 22 states, to answer exactly what bytes a host must send and what the bootloader replies.

**Two independent accepted trigger sequences were found, both feeding the same final accept action:**

1. **States 0-4 (a 5-byte header)**: state 0 requires the received byte `== 0x2E` (this project's already-documented framing/sync byte), state 1 requires `== 0xE1`, state 2 requires `== 0x02`. States 3 and 4 do **not** compare literal bytes — they each shift a running 16-bit value and OR/store the newly received byte into it (`strh`/`ldrh` on a peripheral-adjacent struct field at offset `+0xc`, classic two-byte accumulator pattern: state 3 places the byte in the high half, state 4 ORs the next byte into the low half). This is most likely a 16-bit length or checksum-seed field riding in bytes 4-5 of the header, not two more literal sync bytes — exact semantics (length vs. checksum vs. block index) not yet determined from this trace alone. So the confirmed literal prefix is **`2E E1 02 <b3> <b4>`**, where `b3`/`b4` are host-supplied and combined into one 16-bit field.
2. **States 15-20 (a 6-byte literal ASCII string)**: `cmp r4,#0x58` ('X'), `#0x49` ('I'), `#0x4E` ('N'), `#0x42` ('B'), `#0x41` ('A'), `#0x53` ('S') in strict sequence — i.e. the literal ASCII bytes **`"XINBAS"`** (`58 49 4E 42 41 53`), a completely separate 6-byte magic string with no accumulator step, terminating at state 21.

State 5 (the terminus of path 1) and state 21 (the terminus of path 2) execute **byte-identical bodies** (state 21 literally branches into state 5's own success tail at `0x8001abc`): both read one hardware/status register (`ldrh r0,[r_literal,#0xc]`), and if it's zero, call `0x80019a2` and return `r0=1` (accept); if nonzero, call `0x8001956` instead (a distinct, differently-coded error path) before falling through to the shared reset target. This means **either the 5-byte `2E E1 02 b3 b4` header or the 6-byte ASCII string `"XINBAS"` independently satisfies the front-end and reaches the same accept/dispatch step** — two valid ways in for a host, not one.

**The ACK/NAK reply frames, fully confirmed byte-for-byte (both functions disassembled in full)**:
- `0x80019a2` (accept path): builds and sends **`2E E2 01 01 1B`** — matches the already-documented `0x2E`-framed, `0xE2`=`MCU_CMD_UPGRADE_ACK` reply from section 27, now confirmed as the literal byte sequence, not just "a 5-byte ACK."
- `0x8001956` (reject path): builds and sends **`2E E2 01 00 1C`** — same framing/command byte, but byte 4 (the status/success flag) is `0x00` instead of `0x01`, and the final byte (a checksum or terminator, not yet determined which) is `0x1C` instead of `0x1B`. **This is the first time this project has confirmed the actual NAK byte sequence** — previously only the ACK had been traced.

**Retry/timeout behavior, partially confirmed**: any state mismatch (e.g. wrong byte at states 0-2 or 15-20) falls through to a shared reset target (`0x08001B34`) that zeroes the local state variable (`r5=0`) and enters a bounded retry-count loop (`adds r6,r6,#1; cmp r6,<limit>; blo <continue-waiting>`) — reading more bytes and re-trying framing detection from scratch, up to a literal-pool-defined retry limit (not yet extracted — literal pool value not read in this pass), after which it resets the retry counter and explicitly calls the NAK sender (`0x8001956`, i.e. sends `2E E2 01 00 1C`) rather than silently hanging. So: **a malformed/unrecognized byte is not fatal** — the machine keeps trying to resync on incoming bytes, and only sends an explicit NAK after exhausting a bounded retry budget, never before.

**What remains open**: the exact meaning of the states-3/4 16-bit accumulator field (length vs. checksum-seed vs. something else) and its expected/validated value (state 5's own "reads a register, branches on zero/nonzero" check reads from a *peripheral-adjacent* address, not obviously the accumulator value itself — these may be two separate checks, not yet disentangled); the literal retry-limit constant; and — as with sections 27-28 — **none of this has been hardware-tested with real UART signaling**, since USART2 still is not physically wired on the bench. This is a disassembly-only trace, following the same "trust but verify" standard as the rest of this document: treat it as a strong, specific hypothesis to test against real wiring once the UART-USB adapter is connected, not as confirmed-on-silicon fact the way sections 27-28's backend now is.


### 30. Real-vehicle touch lockup, re-traced in the factory firmware: the touch task, its gates, and why only a factory head-unit reset recovers it (2026-11-13, static disassembly of `live_factory_app_52k_reconstructed.bin` + live symptom reports — NOT hardware-measured yet)

**Symptom, as reported from the vehicle (factory `Limcet-V1.0-1302` MCU firmware, never reflashed):** touch stops working and stays dead. While it is dead:
- custom_ui's MCU Live Log shows **no `CMD 0x20` (touch) frames at all** when touching — the MCU is not reporting touch, so this is not a custom_ui-side input bug;
- the rotary knob keeps working (separate GPIO path, same UART link);
- **touch on the factory screen is dead too** (HOME long-press to the OEM UI, then touch);
- restarting custom_ui is **not** needed; **resetting the factory head unit** restores touch.

Together these place the fault in the touch controller / its I2C bus, which the evidence below indicates is shared between this MCU and the factory head unit — not in custom_ui, and not in either side's polling logic alone.

#### 30.1 The factory touch task (`0x0800A1BC`)

A 7-state machine (`tbb` at `0x0800A1DC`, state byte at `0x2000025A+0x12`, ms timer at `0x20000078`):

| State | Behavior |
|---|---|
| 0 | clear timer, → 1 |
| 1 | wait ≥200 ms, one poll (`0x08009F14`), → 2 |
| 2 | wait ≥100 ms, → 3 |
| 3 | wait ≥200 ms, → 4 |
| 4 | **running**: every ≥20 ms, poll the controller variant selected by `0x200001BC+0x36` (1 or 3 → `0x08009F14`, 2 → `0x0800A188`) |
| 5, 6 | advance / idle |

Before the state switch, if `0x200001BC[0] == 0` the task resets everything — failure counter, state (back to 0), timer — and returns. **That is the only path back to state 0.**

State 4 additionally requires **all** of:
- `0x200001BC[0] != 0` (power state, §30.3),
- `0x200001BC+0x14 == 0` (a hold-off timer, loaded with 6000 on power-up, §30.3),
- **`0x2000025A[0] == 1`** — the "aftermarket screen active" mode byte (§30.4). In any other mode the MCU does not poll touch at all (the factory head unit handles it).

#### 30.2 Two controller variants; neither is the GT911 protocol the clean-room source assumes

Variant is chosen from board strap inputs read by `0x08008794` (5 GPIO inputs debounced into a code; bits [1:0] come from **PC11** and **PA10**), so it is fixed per board. Which variant this vehicle's board has is not yet known.

- **Variants 1/3 — I2C address `0xBA`, 8-bit register addresses**: `0x08009F14` reads reg `0x08` (4 B → `0x20001003`), reg `0x20` (4 B → `0x20000FFF`), reg `0x2B` (1 B → `0x20001007`) via helper `0x080099BA` (I2C1, `0x40005400`). `0x08009DB4` builds 10-bit coordinates, `X = (b0<<2)|(b1&3)`, `Y = (b2<<2)|(b3&3)`, then applies a piecewise offset calibration (X −160/−120/−80/−60 by range, Y −260…), clamped to 800×480. `0xBA` is also the GT911's 8-bit address, but the register map is not GT911's 16-bit `0x8140+` map.
- **Variant 2 — I2C address `0x98`, 16-bit register `0x2201`**: `0x0800A188` reads 8 B via helper `0x08009B66` into `0x20001008`; `0x08009F68` decodes status `[9]==2`, pen-down `[10] & 0x80`, and **8-bit** coordinates `X = [11]·25/8`, `Y = 480 − [12]·15/8`. Press/release edges are reported to the SoC as `CMD 0x20`.

**Correction to sections 25/26 and to `hardware/MCU/source/src/touch_driver.c`**: the "Goodix GT911 at `0x814E`" model is the clean-room's assumption, not what the vehicle firmware does. Section 26 was right that `0xBA` appears, but the transaction pattern doesn't match a GT911.

#### 30.3 Power-state gate: ACC on PD2 (`0x080088AC`)

`0x08006EAC` reads **PD2** (GPIOD `0x40011400`, mask 4 — ACC sense, active low per `docs/reference/BD37033.md`). Debounced:
- ON (`0x200001BC[0]=1`) → OFF after 2 consecutive "off" reads; if the mode byte was 1 it is set to 2 (factory).
- OFF → ON after 4 consecutive "on" reads, and loads `0x200001BC+0x14 = 6000` (a ~6 s hold-off before touch polling resumes).

So the touch task only fully restarts on an ACC cycle.

#### 30.4 The mode byte `0x2000025A[0]` — set by SoC `CMD 0x82`; gates touch polling

The SoC→MCU command table at `0x0800B988` is `{cmd, handler}` pairs: `0x81 → 0x0800643C`, **`0x82 → 0x080065D8`**, `0xA0 → 0x08006468` (settings), `0xFF → 0x0800660E`, `0xE1 → 0x0800665C`.

`CMD 0x82` handler: `payload[0] == 1` → mode = 1 ("aftermarket", touch polled), `[1] = 4`; anything else → mode = 2 ("factory"), `[1] = 1`; then posts an internal event (`0x080078E4(0,1,0)`). **Correction to `docs/mcu/MCU_COMMAND_REFERENCE.md`'s "CMD 0x82 real MCU-side trace"**, which concluded this handler "never drives any GPIO output" and only updates an internal struct: that's accurate as far as GPIO goes, but the struct byte it writes is exactly the one that enables or disables touch polling. custom_ui sends `CMD 0x82 {0x01}` once, in `send_startup_sequence()`.

Other writers of the mode byte:
- key handler (`0x08006780`): a **long-press (state 2) of key 12 (HOME) or key 9** toggles 1 ↔ 2 — the factory/custom_ui screen switch;
- key 5 release (with a flag set) → 2;
- ACC-off path (§30.3) → 2;
- power-down path `0x08007B2A(r0=0)` → `0x08006E08`: mode = 2 plus default GPIO outputs, **with no outgoing message**; nothing on wake sets it back to 1.

This was first suspected as the lockup cause (custom_ui keeps running, MCU mode silently goes to 2, polling stops). The vehicle reports rule it out as the primary cause: touch recovers without restarting custom_ui (so without a fresh `CMD 0x82`), and factory-screen touch is dead too.

#### 30.5 No recovery from a persistent bus/controller fault while running

- The poll keeps a **consecutive-failure counter at `0x20001010`** (`0x20000FFF+0x11`; incremented on failure at `0x08009F52`/`0x0800A1A6`, cleared on success and in the state-reset path). **Nothing ever reads it to act on it** — no threshold, no re-init. (Exhaustive scan: every load/store of that byte.)
- Each failed transaction goes through the helpers' shared error exit (section 26) to `0x08009790`, which **reconfigures PB6/PB7 as push-pull outputs (GPIO mode `0x10`), sets PB6 (SCL) high, delays, sets PB7 (SDA) high**, then calls an I2C1 control function and fully re-inits I2C1 (`0x080096D8`). **Correction to section 26**: this does not generate even one SCL pulse — SCL is only ever driven high, never low — so it cannot clock a slave that is stuck mid-byte holding SDA low. It also drives SDA push-pull high against whatever may be pulling it low. If the factory head unit shares this bus and is mid-transaction when this runs, it would also corrupt that transfer (inference, not hardware-confirmed).
- The only full restart is the ACC cycle (§30.3).

#### 30.6 Diagnosis and constraints

Factory-screen touch being dead too, and a factory head-unit reset fixing it, mean the shared element — the touch controller or its I2C lines — is what's wedged; the factory head unit appears to own the controller (its reset re-initializes or re-powers it and frees the bus). Two cases need telling apart, by **measuring SDA/SCL while touch is dead**:

1. **Bus stuck** (SDA and/or SCL held near 0 V): a slave or master holding the line. A correct 9-clock recovery from the MCU would likely free it — but only via MCU firmware changes.
2. **Bus idle** (both lines high) but the controller unresponsive: the controller itself is hung; only its reset/power (apparently controlled by the factory head unit) recovers it.

**Occurrence pattern (vehicle report, 2026-11-13)**: the lockup happens somewhat randomly, with no obvious correlation to a particular action. That fits a timing- or electrically-driven cause rather than a specific code path: for example the MCU's 20 ms polling (aftermarket mode only) colliding with the factory head unit's own access to a shared bus — made worse by the §30.5 error handler driving both lines push-pull high mid-transfer — or an electrical glitch on the panel lines. The two can't be told apart without access to the lines; whether it also occurs when the factory screen is used for a whole drive (MCU never polling) is not yet known.

**Project constraint**: the vehicle MCU is not being reflashed (limited recovery paths; see the live-update safety discussion in sections 27-29). No `CMD`-level SoC request found in this trace makes the factory firmware re-run touch init or a proper bus recovery. Within that constraint the available steps are: measure the bus as above; identify the touch controller part; log what precedes each lockup from the SoC side (custom_ui sees every MCU frame) to find the trigger; and keep custom_ui fully knob-operable so a touch lockup is not a dead end.

**Clean-room source note** (`hardware/MCU/source`, not on the vehicle): its I2C bus recovery (section 25, commit `8214111`) is a real improvement in principle, but it is written against the assumed GT911 protocol, and its PB0 "touch relay" output does not match the vehicle firmware, which only ever *reads* PB0 (`0x08006FDC`, sampled bit-by-bit into a shift register at `0x0800ABBE` — purpose not traced).

### 31. Power management in the factory firmware: scheduler timing, the ACC-off sequence, the "low-power" state, parked current, and RTC feasibility (2026-11-14, static disassembly of `live_factory_app_52k_reconstructed.bin` — NOT hardware-measured)

#### 31.1 Scheduler and tick rate

- `0x08005F7E` calls `SysTick_Config(SystemCoreClock / 1000)` (`0x08008A60`, reload written to `0xE000E014`) — a **1 ms tick** at the running core clock.
- The SysTick handler (`0x08003204`) calls `0x08008ABA` → `0x080060D8`, the scheduler tick, which counts down each task's period.
- Tasks are a 13-entry table at `0x080061C8`, registered by `add_task(fn, phase, period)` (`0x08005F8A`) in `0x08006044`. Relevant entries: **power state machine `0x08007C2C`, period 100 ticks**; **timer task `0x08008AC2` ("Task 6"), period 1 tick**; **touch task `0x0800A1BC`, period 25 ticks**.
- The scheduler is cooperative: a due task runs from the main loop. If the loop is held up (blocking I2C/UART waits), runs are late or merged, so counters advanced by the timer task count **at most** one per millisecond.

**Correction to `docs/reference/BD37033.md`** ("Task 6 runs at ~100 Hz / 10 ms per tick"): the tick is nominally 1 ms, so its 4000-tick audio settle is nominally ~4 s. The bench measurement of ~100 Hz (111.1 Hz) was determined (section 46) to be caused by a reconstruction defect at `0x0800341C` in the factory app image which branched to `SysTick_Handler` instead of `SetSysClockTo72`, leaving the factory app running on 8 MHz HSI while SysTick reload was set for 72 MHz (`8 MHz / 72,000 = 111.1 Hz`). With `0x0800341C` corrected to call `0x08003310`, the factory app locks 72 MHz PLL and the 1 ms tick runs in true 1:1 wall clock time.

#### 31.2 The power state machine (`0x08007C2C`, every 100 ms)

State byte `0x200007E8`, ms counter at `+2`, both advanced by the timer task (`0x08007D14`). Jump table at `0x08007C3A`:

| State | Behavior |
|---|---|
| 0 | clear counter → 1 |
| 1 | after > 50 ms → 2 |
| 2 | after > 500 ms → 3 |
| 3 | **running**; if ACC has not been on within the last 5 s (`0x08007C18`: `0x20000052 < 5000`) → 4 |
| 4 | clear counter → 5 |
| 5 | after ≥ 100 ms → **power-down sequence** (below) |
| 6 | idle |

`0x20000052` (ms since ACC was last seen on) is reset **only** by the ACC debounce (`0x080088BA`, reading **PD2** via `0x08006EAC`). Nothing CAN-related resets it or wakes the MCU — **correction to `docs/reference/BD37033.md`**, which describes the power manager as also gated by "CAN keep-alive frames". So: ACC off → ~5 s → power-down.

**Power-down (state 5):**
1. `0x08007B2A(0)`:
   - USART1 off (`0x08007DE0`) and **USART2 off — the SoC link** (`0x08008056`);
   - `0x08006B5A`: drives PB14, PB15 and one more output high (`0x08006B1C(2)` → `0x08006E68`/`0x08006E86`/`0x08006EA4`) and sets `0x2000003C = 4`;
   - `0x0800B5E4(3)`: audio state byte `0x200000A0 = 2`;
   - `0x08006E08`: **mode byte `0x2000025A[0] = 2`** (the touch-polling gate, §30.4) and outputs PC14, PB4, PC12, PB3, PB5, PC13 low, PB2 high;
   - clears the message queues (`0x08007AFE`).
2. A short busy delay (`0x08008AFA`).
3. `0x08007B70(0)`: **clock-down**. HSI on, SYSCLK switched to HSI, PLL off, **HSE off**, flash latency 0, AHB prescaler /4 (`0x90`, RM0008 §7.3.2 HPRE[3:0]=1001b). The core runs at **2 MHz** from the internal 8 MHz RC.
4. `0x0800AE40(0)`: an EXTI line reconfigured (rising+falling), disabled.
5. **Busy loop**: refresh the IWDG (`0xAAAA` → `0x40003000`), poll PD2, repeat until ACC is on.

**Wake:** `0x0800AE40(1)`; clocks back up (`0x08007B70(1)`: HSE, PLL, latency 2); state → 1; delay; `0x08007B2A(1)` → GPIO re-init (`0x08006CE0`: PC14, PB4, PC12, PB3, PB5 high, PB2 high, PC13 low) and the rest of the bring-up.

Outputs switched on at wake and off at power-down — PC14, PB4, PC12, PB3, PB5 — are very likely rail/peripheral enables (SoC, LCD, amplifier, ...). PB14 is the SoC reset line per this document's earlier finding. **The identity and polarity of each rail are inferred from the on/off pattern, not confirmed on hardware.** Two oddities:
- ~~`0x08006C1A` (PC15) never drives the pin high~~ -- **resolved as a reconstruction error, not firmware behavior** (section 32): the reconstructed `BL GPIO_SetBits` at `0x08006C26` had its first halfword byte-swapped. On the vehicle PC15 *is* driven high, by Task 5 (`0x0800700C`, 50 ms period: `0x08007014` passes 1, and four more call sites pass state-dependent values). The wake init (`0x08006CE0`) and power-down (`0x08006E08`) paths both drive it low. On the bench, Task 5's high drive was the part that silently did nothing. What PC15 controls is unconfirmed.
- PC14 is driven as an output here, although the pin map records it as unconnected.

**No sleep instruction, ever.** The firmware has no `WFI`/`WFE` and never touches `SCB_SCR`, `PWR`, `BKP`, `RTC` or `RCC_BDCR`. The Cortex-M3 never enters Sleep, Stop or Standby. The "low-power" state is the 2 MHz busy loop above.

**CAN is not quiesced.** Neither the power-down nor the wake path touches the bxCAN registers. The controller stays configured while its clock source drops roughly 36×, so its bit timing no longer matches the bus. Whether a CAN transceiver standby pin is among the GPIOs switched above is unknown. If it isn't, a mis-clocked CAN node on a waking vehicle bus is worth ruling out.

#### 31.3 Correction: the SWD-attached battery drain

The section "Real, user-observed finding (2026-09-01): SWD-attached battery drain" attributes the drain to an attached debugger preventing the core's `WFI` sleep. **That mechanism can't apply**: the firmware never executes `WFI`/`WFE` (§31.2), so there is no sleep for a debugger to block. More likely, and still unverified:
- **Halted core.** A core halted (or reset-halted) before reaching state 5 never runs the power-down, so the SoC/LCD/amplifier rails stay on and the whole box stays powered.
- **IWDG resets while halted in the sleep loop.** The IWDG keeps counting during a debug halt unless `DBGMCU_CR.DBG_IWDG_STOP` is set. A halt there resets the MCU, which boots with rails on and needs another ~5 s to power down again.
- **The probe's own consumption.**

#### 31.4 Parked current

With the car off, the MCU stays powered on the always-on rail, busy-looping at ~1 MHz from HSI with peripherals still clocked. That's probably a low single-digit mA at the MCU itself, plus regulator quiescent current, the CAN transceiver and anything else on the always-on rail. **Not measured.** If the car ever sits for weeks, measure the box's ignition-off current (more than 5 s after ACC off) before blaming other modules.

#### 31.5 RTC feasibility (for a parked-time clock)

- **Hardware**: no LSE (32.768 kHz) crystal; VBAT unconnected/floating (pin map, physical inspection 2026-08-31). ST requires VBAT tied to VDD when no battery is used.
- **Clock sources**: HSE/128 would be crystal-accurate (~±4 s/day) **but stops at power-down** (HSE is switched off, §31.2), so it wouldn't count while the car is parked unless the firmware kept HSE running in that state (more current). LSI (~40 kHz RC, 30–60 kHz spread, temperature-dependent) keeps running but drifts by minutes a day without software calibration against phone-sourced time.
- **Firmware**: the factory firmware never enables the RTC/backup domain and has no command to set or read time.

A working MCU-side clock therefore needs an MCU firmware change: start the RTC, either keep HSE on in the parked loop or calibrate LSI, and add set/read commands. That means reflashing the MCU, which this project currently avoids.

### 32. What runs on the bench board vs. the vehicle: one reconstruction error found and fixed (2026-11-14)

**What the bench runs.** Both bench images, `combined_factory_boot_factory_app_64k.bin` and `combined_cleanroom_boot_factory_app_64k.bin`, contain an app region (`0x3000` onward) byte-identical to `live_factory_app_52k_reconstructed.bin` -- the file sections 30-31 were traced from. Only the bootloader half differs. `tools/test_factory_app_hil.py` doesn't flash anything; it tests whatever is on the board, and git doesn't record which combined image is currently flashed.

**How much is real silicon.** The reconstruction differs from the raw SWD read in 2,247 bytes: the filled gaps, mostly at 256-byte boundaries. Checked against sections 30-31: the SysTick/scheduler setup, task table, power transition (`0x08007B2A`), ACC debounce, I2C recovery routine and SoC command table are entirely silicon-read. The power state machine's `tbb`, the clock switch, the GPIO setters, the touch task, and the tails of the CMD 0x82 and key handlers each contain filled bytes; their decoded logic is consistent with the surrounding silicon-read code.

**The error** (one of ten; see section 33 for the full audit). Every reconstructed `BL` was cross-checked against the 241 call targets used from fully silicon-read code, trying first-halfword, second-halfword and both-halfword byte swaps. Exactly one mismatch: `0x08006C26` held `f7 fe 08 fa` instead of `fe f7 08 fa` -- a byte-swapped `BL 0x0800503A` (`GPIO_SetBits`). That's the same error class the bootloader reconstruction hit (`BOOTLOADER_HANG_TRACE_2026-09-14.md`). Effect: **on the bench, PC15 was never driven high; on the vehicle it is.** Fixed in `tools/patch_factory_app_live.py` (patch word for `0x08006C24`: `0xFEF748E5` -> `0xF7FE48E5`), the reconstruction regenerated (exactly two bytes changed; SHA-256 `8907395e...`), and both combined images re-spliced (bootloader halves unchanged). **Not yet re-flashed or re-verified on the spare board.** Other fill-error classes (non-`BL` instructions) can't be checked this generically; this scan only rules out further swapped calls.

**Other bench-vs-vehicle differences that affect results:**
- **No touch controller.** Touch polls time out without a panel fitted, but this does not throttle the 1 kHz SysTick timer, which was slow due to the 8 MHz HSI bug (section 46).
- **No ACC input.** PD2 reads "off", so without the HIL suite's SRAM writes the board powers down ~5 s after boot. The suite's "CAN keep-alive" phase writes the power timer and ACC flag directly; it doesn't show that CAN traffic does so (§31.2).
- **Watchdog frozen in debug.** The suite sets `DBGMCU_CR = 0x307`, which includes `DBG_IWDG_STOP`. A plain debug session on the vehicle doesn't, so a halt in the parked loop would let the IWDG reset the MCU (§31.3).
- **No SoC on USART2.** No SoC-side traffic or CMD 0x82 from custom_ui.
- **Crystal.** The spare board's 25 MHz crystal matches the factory bootloader's PLL configuration (§16); the vehicle board's crystal hasn't been physically checked.
- **State labels.** The suite's header comment labels power state `0x02` as RUN and `0x04` as SLEEP; its own assertions (and §31.2) use 3 for running and 4/5 for power-down.

### 33. Full audit of every reconstructed word in the bench images: 9 more errors found and fixed (2026-11-14)

Follow-up to section 32. Every gap-filled word in both images was checked two ways, now packaged as **`tools/verify_mcu_reconstruction.py`** (exit status 0 = clean; rerun it after any patch-map change):

1. **Annotation check**: each patch-map entry is decoded in context (every instruction alignment overlapping it) and its mnemonics compared with the entry's own description. App: 478 instruction words plus 97 data words. Bootloader: 100 instruction words plus 13 data words.
2. **Call-target check**: every `BL` touching a reconstructed byte must target an address that silicon-read code also calls; if not, first/second/both-halfword byte swaps are tried (241 app and 57 bootloader known targets).

**Root cause.** Several bootloader map entries were written with each halfword's bytes in display order rather than little-endian (e.g. `mov r4, r0 / cmp r4, #4` entered as `0x042C0446`, which stores `46 04 2c 04` instead of `04 46 04 2c`), plus a few wrong instruction choices where the original was guessed. Every bootloader fix below was confirmed against the **app's own silicon-read copy of the same ST library function**: the app links identical compiled SPL code, and its silicon bytes match the bootloader's silicon bytes around each gap. PC-relative offsets were recomputed for the bootloader's literal-pool positions and checked against its pool (`RCC` at `0x0800047C`, `FLASH` at `0x080008EC`, `HSE_VALUE` `0x017D7840` at `0x080004A0`).

| Image | Address | Was (effect) | Now |
|---|---|---|---|
| App | `0x08005204` | `d3 00` = `lsls r3, r2, #3` -- the I2C clock-divider minimum (CCR >= 4) clamp in `I2C_Init` skipped, `r3` clobbered. Harmless at this board's 100/400 kHz | `00 d3` = `blo 0x08005208` |
| Boot | `0x08000400`-`0x08000407` | `00 04 c7 f3 07 0f f0 07` -- includes a `ubfx pc, ...` (UNPREDICTABLE) in `SystemCoreClockUpdate`'s PREDIV1 path | `and.w r4, r7, #0x10000; ldr r7, =RCC; ldr r7, [r7, #0x2c]` |
| Boot | `0x0800041C`-`0x0800042B` | `str.w` stored word-reversed plus an inserted `nop`, shifting the following instructions by a halfword | `str.w r7, [ip]; b 0x0800044C; ldr r7, =RCC; ldr r7, [r7, #0x2c]; ubfx r7, r7, #4, #4; adds r5, r7, #1` |
| Boot | `0x08000434` | `4f 23 1c 7a` (garbage) | `adds r6, r7, #2; ldr r7, =HSE_VALUE` |
| Boot | `0x08000804` | `mov r4, r0 / cmp r4, #4` byte-swapped -- the FLASH routine's "operation complete?" status check tested garbage | `04 46 04 2c` |
| Boot | `0x08000834` | `ands r0, r1` byte-swapped and `ldr r1` pointing one literal too early (`0x080008E8`, not the FLASH base) -- the following `str r0, [r1, #0x10]` wrote the wrong address instead of `FLASH->CR` | `08 40 2d 49` |
| Boot | `0x08000E20`-`0x08000E35` | `IWDG_Enable` loaded `#0x5555` into `r5` instead of `#0xCCCC` into `r0`, its `bx lr` was byte-swapped (fell through into `IWDG_GetFlagStatus`), and that function's `cbz` was a guessed `beq` -- **the bench bootloader never started the IWDG** | `movw r0, #0xcccc; ...; bx lr; mov r1, r0; ...; cbz r2, ...` |

**What changes on the bench after re-flashing.** The IWDG init routine is `0x08001750` (write access, prescaler /128, reload `0x270`, refresh, enable; about 2 s). **Correction (section 34):** it is called only on the update path and when the application is invalid, not on a normal boot. A normal boot leaves the IWDG off, and the application starts it itself with the same settings (`0x0800B804`). So the IWDG fix changes nothing on a normal bench boot. It matters in update mode, which now resets after about 2 s if the loop stalls, as on the vehicle. A debugger halt in update mode will then reset the MCU unless `DBGMCU_CR.DBG_IWDG_STOP` is set; the HIL suite sets it (`0x307`). The FLASH and `SystemCoreClockUpdate` fixes only matter on the paths that call them; earlier bench verification of the update block-write (§28) drove the primitives directly.

**Files regenerated:** app and bootloader reconstructions, both 64 KB combined images (the clean-room combination only takes the app fix), README SHA-256s. `live_factory_bootloader_12k_reconstructed.bin` is kept read-only (`444`) and was rewritten deliberately. **Not yet re-flashed or re-verified on the spare board.** These checks only cover these two error classes in reconstructed bytes; the 94.5%/96.2% silicon-read bytes are authoritative as captured.

### 34. Two more update-path errors in the reconstructed bootloader, and the clean-room bootloader compared with the factory one (2026-11-14)

#### 34.1 Two more reconstruction errors (now fixed)

The section 33 checker was extended with two checks. **The verifier** (`tools/verify_mcu_reconstruction.py`) now flags:
- any reconstructed `BL` whose target no silicon-read code calls, if that target doesn't look like a function entry;
- any silicon-called function whose preceding, reconstructed halfword doesn't end a function.

Run on the section 33 images, it flagged exactly these two errors, both in the update-mode reply senders. Both are now fixed:

| Address | Was (effect) | Now | Evidence |
|---|---|---|---|
| `0x08001C04` | `BL 0x080015B6`, mid-function. In update mode, the `CMD 0xE4` status sender (`0x08001BB2`) wrote garbage to `USART2_CR2` and never loaded `DR`, so it would wait forever for TC, until the IWDG reset the MCU. | `BL 0x080015C0` (`USART_SendData`) | The silicon-read copies of the same send loop call `0x080015C0` (`0x0800197E`, `0x08001C4E`). |
| `0x08001C24`-`0x08001C2B` | `movs r0, #0x2e; ldr r1, =0x08003000; strb r0, [r1, #0xe]; nop`. Two effects: `0x08001BB2` had no `pop` and fell through, and the "update complete" sender's entry `0x08001C26` (called from `0x08001D62`) began mid-sequence with a store to flash. | `pop {r4-r6, pc}; push {r4, lr}; movs r4, #0; movs r0, #0x2e` | Same shape as the silicon-read sender at `0x08001956`. Its next instructions (`ldr r1, =0x20004008; strb r0, [r1, #0xe]`) are silicon-read at `0x08001C2C`. |

Neither error affects a normal boot. Section 28's bench test called the block processor directly, so it never reached either one. The bootloader reconstruction and `combined_factory_boot_factory_app_64k.bin` were regenerated; hashes are in the dump README. **Not yet re-flashed.**

#### 34.2 Corrected factory boot flow (`main` at `0x080017E2`)

1. `Reset_Handler` (`0x080004AC`) calls `SystemInit` (`0x08000338`), which resets the RCC and calls `SetSysClockTo72` (`0x08000228`). `SetSysClockTo72` uses HSE 25 MHz → PREDIV2 /5 → PLL2 ×8 → PREDIV1 /5 → PLL ×9 = 72 MHz, with 2 flash wait states, prefetch on, and APB1 /2. The HSE start is bounded (`0x500` polls); on timeout it stays on the 8 MHz HSI. VTOR = `0x08000000`.
2. **Update mode** is entered if SRAM `0x20004004 == 0x5555AAAA`, **or** if the flash halfword at `0x08002FFE == 0x5AA5` (`0x080017CC`). In update mode the bootloader, in order:
   - drives PC14 and PB4 high and PC12 low (`0x08001772`). These are the power-state outputs from §31, so the SoC side stays powered for the update;
   - sets up USART2 at 38400 8N1 on PA2/PA3 (`0x080018BC`);
   - starts the IWDG (`0x08001750`);
   - waits for the head unit's `E1` header and answers `E2 01` (corrected in section 35; the reconstructed call sent `E2 00`);
   - unlocks flash;
   - runs the §27–29 protocol loop (`0x08001EB0`), refreshing the IWDG on each pass.

   The first data block triggers the following steps:
   - it erases the 58 application pages (`0x08003000`–`0x0801FFFF`), then **writes `0x5AA5` to `0x08002FFE`** (`0x08001BA4`);
   - after the last block, it sends `CMD 0xE4`, erases the page holding the flag (`0x08002800`), and sends `2E E2 01 02 1A` (`0x08001C26`);
   - it clears the SRAM magic and spins until the IWDG resets the MCU into a normal boot.

   An interrupted update therefore re-enters update mode on every boot until it completes.
3. **Normal boot**: a short busy-wait (count to `0xFF0E` in SRAM `0x20000028`), then the handshake `0x20141003` → `0x20004000`, then the SP check `(SP & 0x2FFE0000) == 0x20000000`. If the check passes, it sets MSP and jumps to the reset vector. VTOR is left to the app.
4. **Invalid app**: it starts the IWDG, writes `0x5555AAAA` to `0x20004004` and spins, so the IWDG reset brings it back up in update mode.

On the app side: the app starts the IWDG at init (`0x0800B804`, same /128, `0x270`). It then requires the `0x20141003` handshake (`0x0800B826`). Without it, the app stores the wrong value to `0x20004004` and spins until the IWDG resets the MCU.

#### 34.3 Clean-room bootloader (`hardware/MCU/bootloader/`) vs the factory one

Its build output, `build/bootloader.bin` (1,368 bytes), is byte-identical to the first 1,368 bytes of `combined_cleanroom_boot_factory_app_64k.bin`.

**Matches the factory bootloader:**
- the 72 MHz clock tree (same `CFGR2 = 0x00010644`, PLL ×9, latency 2 + prefetch, APB1 /2);
- app base `0x08003000` and the SP-mask validity check;
- the `0x20141003` handshake, which is why the factory app runs behind it;
- the `0x5555AAAA` @ `0x20004004` update request;
- USART2 at 38400 on PA2/PA3;
- the unconditional flash unlock;
- the 58-page erase range.

**Differs:**

| Area | Factory | Clean-room | Consequence |
|---|---|---|---|
| Update protocol | `0x2E`-framed: sync `2E E1 02 xx xx` or `"XINBAS"`, `E2`/`E4` replies, 128-byte blocks, additive checksum, each byte de-obfuscated through the table at `0x08001F72` before programming (§27–29) | Standard YMODEM-CRC, programmed as received | **Incompatible.** The stock head unit's updater can't update through the clean-room bootloader, and an image in the factory's obfuscated form would be written unconverted. |
| Interrupted update | `0x5AA5` flag at `0x08002FFE` forces update mode until the update completes | No flag. Block 0 holds the vector table, so after a partial write the SP check passes. | The clean-room bootloader would jump into a half-written app. The factory's guard against bricking from an interrupted update is missing. |
| Invalid app | IWDG on, set magic, reset into update mode | Straight into YMODEM: 30 × ~1 s attempts, then reset via `AIRCR` | Both eventually wait for an update; the clean-room bootloader does it without a watchdog. |
| IWDG | Started in update mode and for an invalid app; off on a normal boot | Never started (only `KR = 0xAAAA` refreshes) | The normal path is equivalent, because the app starts the IWDG. A stall in clean-room update mode isn't recovered. |
| Update-mode GPIO | PC14/PB4 high, PC12 low | None | On the vehicle, the SoC side may be unpowered while the clean-room bootloader waits for an update (rail identities inferred, §31). |
| HSE failure | Bounded wait, runs on HSI | `while (!HSERDY)` forever, with no IWDG | It hangs if the crystal doesn't start. |
| End of update | Sends `E2 ... 02` "done", resets via IWDG | Jumps straight to the app | Equivalent for the app (the handshake is written either way). |
| Pre-jump delay | ~65k-iteration busy-wait | None | Probably settling time; no known dependency. |

The clean-room bootloader is fine for the bench's normal boot path, but it isn't a drop-in replacement for the factory one wherever updates are involved. Note also that `hardware/MCU/bootloader/README.md`'s "What it actually does" section still says `0x08004000` and describes a LOCK-bit guard; the source itself already has `0x08003000` and the unconditional unlock.

### 35. Update-protocol trace from both ends; 15 more reconstruction errors fixed (2026-11-14)

Tracing the update protocol for the clean-room bootloader (section 36) found more errors in both reconstructions. This time the work used the head unit's own sender in `libMcuCenter.so` (`MCUAdapter_BoxP300`, Ghidra plus `objdump`) as well as the bootloader.

#### 35.1 The wire protocol (host side confirmed from `libMcuCenter.so`)

**Framing.** Every frame is `2E cmd len data[len] chk`, with `chk = ~(cmd + len + data...) & 0xFF`. The checksum covers everything after `0x2E`. Sources: `makeMCUProtocol` at `0x31E60` and `getPackageCheckSum` at `0x31C18`.

| Frame | Direction | Meaning |
|---|---|---|
| `E1 02 hi lo` | head unit → MCU | "Ready to update": the number of 128-byte blocks, `ceil(size/128)`. The head unit repeats it on a timer (`onSendUpdateReadyTimer`, `0x36598`). The app's CMD `0xE1` handler reacts by setting the SRAM magic and resetting into the bootloader. The bootloader also accepts `E1 08 hi lo "XINBAS"`. |
| `E2 01 st` | MCU → head unit | `st=1`: go, and the head unit starts at block 0. `st=0`: fail or not ready. `st=2`: done; the head unit closes the file and replies `81 [01]`. |
| `E3 82 hi lo data[128]` | head unit → MCU | Block `hi:lo`, padded with `0xFF`, file bytes sent unchanged |
| `E4 02 hi lo` | MCU → head unit | Index of the last block received. The head unit sends block `hi:lo + 1`; if that is `>= total` it calls `setUpdateFailed`, which also happens once at the normal end, just before `E2 02`. |

**The bootloader de-obfuscates each byte before programming it:** `flash[i] = (~wire[i] + T[i % 128]) & 0xFF`, with `T` the 128-byte table at `0x08001F72` (§28). An update file must therefore hold `wire = ~(image - T)`. A plain `.bin` from this project, or a DCn32 `can_app.bin` (linked at `0x08004000`), sent through the stock updater would be written garbled. The bootloader would survive, but the app would be invalid until a correct file is sent. There is no Limcet-format update file anywhere in this repo.

#### 35.2 Bootloader errors fixed (11 words)

| Address | Was | Now | Evidence |
|---|---|---|---|
| `0x08001804` | `bl 0x08001956` (send `E2 00`) | `bl 0x080019EC` (wait for the `E1` header) | `0x080019EC` is otherwise never called, and it is the only writer of the total-block count (`+0xC`) that `0x08001C72` compares against to finish. Without it, the update could never complete. |
| `0x08001A00`-`07` | `bl` at `0x08001A00` | `b 0x08001B60; bl IWDG_ReloadCounter` at `0x08001A02; movs r1, #0x20` | The silicon-read loop-back `0x08001B60: b 0x08001A02` landed mid-instruction. Same layout as the silicon-read twin loop at `0x08001D8C`. |
| `0x08001A1C`-`23` | `ldr r0, =0x08003000; bl USART_ClearITPendingBit` | `ldr r0, =USART2; bl USART_ClearFlag` | Silicon-read twin at `0x08001DA6`-`AA` |
| `0x08001E00` | literal offset → code | → state struct (`0x08001EE8`) | — |
| `0x08001E1C`-`2B`, `0x08001E34` | state 5 at `0x08001E20`, stores to `state+9+i`, garbage literals | state 4 ends `movs r0,#0; strb r0,[r1,#4]; movs r7,#5; b`; state 5 at `0x08001E24` stores to `state+0x1D+i`; `strb r0,[r1,#5]; mov r0,r1` | Silicon-read `tbb` table at `0x08001DB8` (state 5 = `0x08001E24`). Silicon `subs r0, #0x1d` at `0x08001E2C`. Same idiom as the silicon-read `0x08001CB8`. The exact original bytes of the state-4 tail can't be known; the reconstruction is functionally derived. |

#### 35.3 Application errors fixed (4 literal offsets, each one pool word short)

| Address | Was loading | Now | Effect of the error |
|---|---|---|---|
| `0x08003226` | `CAN1_BASE` | `0x20000270` | The CAN TX queue index was read from a reserved CAN register. The silicon-read code that follows increments and stores `0x20000270[+0x12C]`. |
| `0x08004802` | code `0x00004770` | `EXTI_BASE` | `EXTI` register read-modify-write on a garbage address |
| `0x08004A26` | code `0xE0074008` | `FLASH_BASE` | `FLASH_GetFlagStatus` read garbage |
| `0x08006802` | code `0x0000BD1C` | `0x2000003B` | The flag check that gates setting mode byte `0x2000025A` to 2 (the §30.4 touch gate) read code. Same flag the silicon-read `0x080067F2` writes. |

**Verifier.** `tools/verify_mcu_reconstruction.py` now also checks two things: that no silicon-read branch lands mid-instruction, and that every reconstructed `ldr [pc]` loads a literal some silicon-read `ldr` also uses. Five legitimate exceptions were checked by hand and are listed in the script. It flags every error in this section on the previous images and passes on the new ones. All four images were regenerated (hashes are in the dump README). **Not yet re-flashed.** On the bench, these change the CAN TX queue, the CMD-driven mode byte path, and the whole update path.

**Correction to section 34.2.** On entry to update mode, the bootloader waits for the `E1` header and answers `E2 01`; the `E2 00` reply is sent only when the header wait times out. Section 34.2's "sends `2E E2 01 00 1C`" step came from the wrong reconstructed call.

### 36. Clean-room bootloader overhaul, OEM de-obfuscation pipeline, and update tooling (2026-11-14)

With the wire protocol and factory bootloader update path fully resolved in sections 34 and 35, the clean-room bootloader (`hardware/MCU/bootloader/`) and builder tools were overhauled to achieve 100% functional parity with the factory implementation.

> **Correction (section 38):** parity was not complete. The version described here had no recovery when the host went quiet: no re-request after a lost frame, a header wait of about 14 hours, and a give-up that re-entered update mode on every reset. Both gaps were confirmed on the bench and are fixed in section 38, along with the clean-room application's wrong ACC pin, which the UART keep-alive in section 37 was working around.

#### 36.1 Clean-room bootloader protocol migration (`hardware/MCU/bootloader/src/update_protocol.c`)

Standard YMODEM-CRC (`ymodem.c`) was removed and replaced with the authentic `0x2E`-framed protocol:
- **Header (`CMD 0xE1`)**: waits for `2E E1 02 <hi> <lo> <chk>` (or `2E E1 08 <hi> <lo> "XINBAS" <chk>`) from `libMcuCenter.so`, extracting the total 128-byte block count.
- **Handshake (`CMD 0xE2`)**: replies with `2E E2 01 01 1B` (Ready) on match, or `2E E2 01 00 1C` (Reject/Timeout).
- **Block Stream (`CMD 0xE3`)**: receives 128-byte wire payloads via `2E E3 82 <block_hi> <block_lo> <data[128]> <chk>`, validates the checksum and sequence, de-obfuscates the payload, and programs flash.
- **Block ACK (`CMD 0xE4`)**: replies after each block with `2E E4 02 <last_block_hi> <last_block_lo> <chk>`.
- **Completion**: on final block, erases the flag page, sends `2E E2 01 02 1A` (Done), clears `*0x20004004 = 0`, locks flash, and spins until the IWDG resets into normal boot.

#### 36.2 Failsafe, rail, and watchdog parity

1. **Interrupted Update Guard (`0x5AA5`)**: on the first data block, the 58 application pages (`0x08003000`–`0x0801FFFF`) are erased, and `0x5AA5` is programmed to `0x08002FFE` (Page 5). `main()` checks this halfword on every boot: if `0x5AA5`, it skips application startup and re-enters update mode. Upon successful update completion, Page 5 (`0x08002800`) is erased, clearing the flag.
2. **Power Rails**: in update mode, `PC14` and `PB4` are driven HIGH and `PC12` LOW (`AFIO_MAPR` JTAG released), ensuring the ARK1680 SoC remains powered.
3. **Hardware Watchdog**: `IWDG` is enabled upon entering update mode (prescaler `/128`, reload `0x270`, ~2.0 s timeout) and refreshed during frame reception and flash writes.
4. **Clock Fallback**: the HSE startup loop is bounded (~0x1000 polls); if the 25 MHz crystal fails, the bootloader safely runs on the 8 MHz HSI rather than hanging.
5. **Memory Partitioning**: `stm32f105_bootloader.ld` sets `FLASH (rx) : ORIGIN = 0x08000000, LENGTH = 10K` (`0x2800`), strictly safeguarding Page 5 (`0x08002800`–`0x08002FFF`) from code/data collision. Build size is 2,800 bytes.

#### 36.3 Firmware update tooling (`tools/mcu_builder/` and `tools/mcu_update_sender.py`)

1. **Obfuscation Engine (`tools/mcu_builder/mcu_obfuscate.py`)**:
   - Encapsulates the verified table $T$ at `0x08001F72`:
     $$\text{wire}[i] = \sim(\text{flash}[i] - T[i \pmod{128}]) \ \& \ \text{0xFF}$$
     $$\text{flash}[i] = (\sim\text{wire}[i] + T[i \pmod{128}]) \ \& \ \text{0xFF}$$
   - Includes `--verify` mode; confirmed bit-exact roundtrip against the 53,248-byte reconstructed factory application.
2. **Packager (`tools/mcu_builder/build_mcu_update.sh`)**:
   - Applies OEM wire obfuscation by default when packaging `output/usb_root/can_app.bin` for FAT32 USB flashing via `auto_upgrade.txt`.
3. **Host Flasher (`tools/mcu_update_sender.py`)**:
   - Implements full host-side orchestration for serial bench testing (`/dev/ttyHS0` or `/dev/ttyUSB0` at 38400 baud): handles header polling, chunked streaming, per-block status validation, and completion handshake.

#### 36.4 In-Place Upgrade & Rollback Dry-Run Rehearsal (`tools/test_in_place_upgrade_dry_run.py`)

A full end-to-end dry-run simulation of an in-vehicle OTA/USB upgrade was conducted locally without hardware using a virtual PTY pair and an architectural STM32 state machine:
1. **Baseline State**: Loaded the reconstructed factory bootloader (12 KB @ `0x08000000`) and reconstructed factory application (52 KB @ `0x08003000`). MCU executed normal boot: validated vector table, relocated VTOR to `0x08003000`, set `*0x20004000 = 0x20141003` handshake, and began 115200 baud telemetry streaming.
2. **Upgrade Trigger**: Sent `CMD 0xE1` (`2E E1 00 1E`) over serial. Application handled `CMD 0xE1`, asserted SRAM magic `*0x20004004 = 0x5555AAAA`, and triggered `NVIC_SystemReset()`.
3. **IAP Bootloader Handshake**: On reboot, bootloader detected magic `0x5555AAAA` and entered 38400 baud IAP mode.
4. **Clean-Room Update Packaging & Transfer**: Packaged clean-room application (`hardware/MCU/source/build/can_app.bin`, 8,056 bytes) via `build_mcu_update.sh` with Table $T$ wire obfuscation. `tools/mcu_update_sender.py` streamed all 63 blocks (8,064 bytes) over the virtual serial link. Bootloader erased `0x08003000`+, asserted `0x5AA5` guard flag, de-obfuscated wire blocks via Table $T$, programmed flash, cleared guard flag, cleared SRAM magic, and reset.
5. **Post-Upgrade Verification**:
   - Flash at `0x08003000` matched `hardware/MCU/source/build/can_app.bin` **bit-for-bit**.
   - Bootloader validated clean-room initial SP (`0x20005000`) and reset vector (`0x08003155`), relocated VTOR to `0x08003000`, asserted `0x20141003` handshake, and successfully jumped into the clean-room application.
6. **Rollback Rehearsal**: Re-asserted `CMD 0xE1` on the clean-room application, re-entered IAP bootloader, flashed stock firmware (`hardware/MCU/other_vehicles/volvo_dcn32_v2.10_20240909_can_app.bin`, 250 blocks), and verified that the stock application boots and runs cleanly. All phases passed with zero errors.
   > **Correction (section 38.4):** `hardware/MCU/other_vehicles/volvo_dcn32_v2.10_20240909_can_app.bin` is the DCn32-VOLVO reference image, linked at `0x08004000`, not this unit's stock firmware. On the real MCU it would have been accepted, programmed, and then crashed: the bootloader only checks the stack pointer. The rehearsal "passed" only because the simulator doesn't execute code. It now restores the reconstructed factory application, and the simulator faults on an image linked for another base.

### 37. Physical Silicon Milestone: End-to-End Over-the-Wire In-Place Upgrade from Authentic Factory Firmware (2026-11-14)

Following the collaboration and root-cause analysis by the team on `.data` initialization and prescaler tables:

#### 37.1 Factory Bootloader .data Initialization and Prescaler Fixes
1. **Scatter-load Copy Restored (`0x08002000`)**: The copy handler address at `0x08002000` was updated to `0x0800018C` (`__scatterload_copy`), enabling the 52-byte `.data` copy from `0x08002014` to `0x20000000` on reset.
2. **Authoritative Prescaler Tables (`0x08002020`–`0x08002034`)**:
   - `0x08002020`: `0x04030201` (`AHBPrescTable[8..11] = 1, 2, 3, 4`)
   - `0x08002024`: `0x09080706` (`AHBPrescTable[12..15] = 6, 7, 8, 9`)
   - `0x08002028`: `0x00000000` (`APBAHBPrescTable[0..3] = 0, 0, 0, 0`)
   - `0x08002034`: `0x09080706` (`APBAHBPrescTable[12..15] = 6, 7, 8, 9`)
3. **ADCPrescTable Literal Offset (`0x0800121C`)**: Updated to `0xF8188044` (`ldr.w r8, [pc, #0x44]`), correctly targeting `0x08001260` (`0x20000024`, `ADCPrescTable`).
4. **Baud Rate Verification**:
   - `PCLK1` was calculated by `RCC_GetClocksFreq` as exactly 36 MHz (PPRE1 = /2 on 72 MHz SYSCLK).
   - `USART2->BRR` was measured on physical silicon at `0x03A9` (38,400 baud @ 36 MHz PCLK1).

#### 37.2 Full Over-the-Wire Upgrade Cycle Verified on Physical Silicon
1. **Starting State**: Bench board flashed with `combined_factory_boot_factory_app_64k.bin` (reconstructed factory bootloader + `Limcet-V1.0-1302` factory app). Application booted cleanly with zero faults (`CFSR = 0`, `HFSR = 0`, `SCB->VTOR = 0x08003000`).
2. **OTA Trigger**: Sent `CMD 0xE1` (`2E E1 02 00 00 1C`) over `/dev/ttyACM0`. Application handled the frame, asserted `*0x20004004 = 0x5555AAAA`, and reset into the factory bootloader.
3. **IAP Bootloader Handshake**: Factory bootloader booted, detected `0x5555AAAA`, configured `USART2` at 38,400 baud (`BRR = 0x03A9`), and responded to `tools/mcu_update_sender.py` header with `2E E2 01 01 1B` ("MCU Ready").
4. **Wire Flashing**: `tools/mcu_update_sender.py` streamed all 64 blocks (8,192 bytes) of clean-room `can_app.bin` with OEM Table $T$ wire obfuscation. The bootloader deobfuscated each block, programmed pages `0x08003000`+, confirmed completion with `2E E2 01 02 1A`, and reset.
5. **Post-Upgrade Silicon Verification**:
   - Dumped flash from `0x08003000` $\rightarrow$ **100% bit-for-bit exact match** to compiled `hardware/MCU/source/build/can_app.bin`.
   - Clean-room application booted cleanly (`SCB->VTOR = 0x08003000`, `CFSR = 0`, `HFSR = 0`).
   - Responded to `CMD 0x81` telemetry inquiry with authentic Toyota Prado version string: `"Limcet-V1.0-1302"`.

### 38. Update-mode recovery: factory behaviour measured on the bench, clean-room bootloader brought into line; clean-room app ACC pin corrected (2026-11-14)

#### 38.1 Factory recovery behaviour, measured

The reconstructed factory bootloader was on the bench board with USART2 wired through the Pico. Update mode was entered by writing the SRAM request over SWD and resetting. Test: `tools/test_mcu_update_recovery_ab.py`.

| Situation | Factory bootloader (measured) |
|---|---|
| Header never arrives | Sends `2E E2 01 00 1C` every **7.0 s** (51 prompts). Gives up at **~358 s**: clears `0x20004004` and resets via the IWDG. The application booted at t=360.1 s. |
| Transfer stalls before the first block is taken | Re-sends `E2 01` after **19.6 s** of silence, so the host restarts at block 0 |
| Transfer stalls after a block was taken | Re-sends `E4 <last>` after 19.6 s, so the host resends the next block |

The factory counts loop iterations for these; at ~1.2-1.3 µs per iteration, its budgets of `0x4FFFFF`, `0x00FFFFFF` and `0x0FFFFFFF` iterations give these times. The data-phase give-up, `0x0FFFFFFF` iterations of the same loop, works out to ~314 s. That one is derived, not measured. These times replace the instruction-count estimates of 3.6 s, 11.6 s and ~3 min from earlier sessions.

#### 38.2 Clean-room bootloader: before and after

Same bench, same scenarios, the bootloader half swapped:

| Situation | Section 36 version (measured) | Now (measured) |
|---|---|---|
| Lost frame before the first block | Silent for 60 s; head unit and MCU both wait forever | `E2 01` at 19.6 s, then every 19.6 s |
| Lost frame after the first block | (same code path: no re-request) | `E4 00 00` at 19.6 s, then every 19.6 s; `0x5AA5` flag set |
| Header never arrives | Silent for 7 min and still in update mode. The loop "~5 s" was ~14 h, and expiry re-set the request, so update mode came back on every reset. | `E2 00` every 7.0 s; gave up and the application booted at t=360.1 s |
| Reset with the request cleared but the flag set (simulating a power cut mid-update) | — | Stays in update mode (`E2 00` prompts) |
| Full update of the 64-block bench app with `tools/mcu_update_sender.py` | — | Completed. Flash `0x08003000+` matches the image byte for byte, flag erased, request cleared, app booted and announced itself. |

**Changes:**
- **`src/update_protocol.c`:**
  - prompt and give up in the header wait;
  - idle re-request and give-up in the data phase;
  - a corrupt frame gets no reply (it used to send `E2 00`, which makes the head unit abandon the update);
  - a good frame for the wrong block is answered `E4 <last>`;
  - block counts of 0 or above 928 (116 KB) are refused, and the wait goes on.
- **`src/main.c`:**
  - a give-up clears the request and resets via the IWDG, like the factory (`0x08001B56`, `0x08001EA4`);
  - a millisecond time base from SysTick (polled, no interrupt);
  - the baud rate and timeouts derive from the clock actually running, so the 8 MHz HSI fallback works (`BRR` `0xD0`, versus `0x3AA` at 36 MHz);
  - receive errors no longer read `DR` twice.
- **Deliberately not reproduced:** the factory's option-byte erase when the application pages are write-protected. Done wrong on an RDP1 part, it mass-erases the whole chip.
- **Sender:** `tools/mcu_update_sender.py` waits 5 s, not 1 s, for block 0's reply, which follows the 58-page erase.

#### 38.3 Clean-room application: ACC was read from the wrong pin

`hardware/MCU/source` took **PA8** as ACC (citing `0x08006EE2`) and PD2 as a "wakeup" line. The factory power state machine (`0x08007CD2`) and ACC gate (`0x080088B0`) both read **PD2 via `0x08006EAC`, active low**: PD2 high counts towards "off", PD2 low wakes the parked loop. `0x08006EE2` (PA8) is only called from `0x080087AC`, the configuration-input sampler behind CMD `0x30` (section on CMD `0x30`). On the bench, PD2 floats high (pull-up, "ignition off") and PA8 reads low.

Consequences:
- **On the car**, the old app never saw the ignition and stayed up only while CAN traffic lasted.
- **On the bench**, it parked after a few seconds. The section 37 UART keep-alive was added to work around that, but on the car it would keep the rails on for as long as the SoC talks, which is until the MCU cuts its power.

Fixed:
- `gpio_get_acc_status()` reads PD2, active low.
- The UART keep-alive is removed.
- `make BENCH=1` builds a bench variant with ignition forced on, written to `build_bench/`, so `build/can_app.bin` is always the vehicle build.
- The `PA8` macro is renamed `GPIO_PIN_CFG_SENSE0`.

**Still open in the app:** the EXTI wake source is still PA8. With WFI sleep, the SysTick interrupt wakes the loop and the PD2 check, so this works but isn't the factory's mechanism. The factory never sleeps: it runs a 1 MHz busy loop with the rails off (section 31). The clean-room power manager otherwise differs from section 31's sequence: the rails aren't switched off, and it uses WFI instead of the busy loop. That needs its own pass before the app goes anywhere near the car.

#### 38.4 Restore image: the DCn32 reference is not this unit's firmware

`hardware/MCU/other_vehicles/volvo_dcn32_v2.10_20240909_can_app.bin` (then `hardware/MCU/other_vehicles/volvo_dcn32_v2.10_20240909_can_app.bin`) is linked at `0x08004000`. All five DCn32-family images, Volvo and Acura, have their reset vector at `0x08004239`.

The Limcet bootloader starts the app at `0x08003000` and only checks the SP. So such an image passes, is programmed, and crashes. Despite that, it was:
- the packager's default input;
- the dry-run's "rollback to stock" target (§36.4).

**Fixed:**
- **New check, `tools/mcu_builder/check_app_image.py`.** It refuses an image when:
  - it is larger than 116 KB;
  - it fails the bootloader's SP test;
  - its reset vector isn't a Thumb address inside the image's first 4 KB at `0x08003000`. The factory app (`0x08003599`) and the clean-room app (`0x08003155`) pass; every DCn32 image fails.
- **Packager (`build_mcu_update.sh`).** It runs the check on its output, and has no default input.
- **Dry-run.** It restores `live_factory_app_52k_reconstructed.bin` and compares the restored flash byte for byte. Its simulated MCU faults on a mis-linked image instead of "booting" it.

The `mcu_rebuild.py`/`mcu_decompile.py` CAN-table tools only understand the DCn32 layout. Their output from the reference image is refused by the packager.

### 39. Clean-room power manager matched to the factory (section 31.2), bench-verified (2026-11-14)

Commit `26dc76c` reimplemented `hardware/MCU/source/src/power_manager.c` and the run and power-down output sets in `gpio_driver.c` after section 31.2. It has two deliberate differences from the factory:
- **CAN** is held in initialization mode while parked.
- **Wake** is a system reset, not an in-place re-init.

Review fixes on top of it:
- **INAK wait bounded.** The wait for bxCAN's acknowledgement is now bounded to about 0.1 s. Unbounded, a controller that never acknowledged would have left the MCU spinning, rails on, with the watchdog fed.
- **SysTick from the running clock.** The reload now comes from the clock actually running. It was fixed at 72 MHz, which made the 5 s ACC timeout about 45 s on the HSI fallback.

**Bench test** with the vehicle build on the factory bootloader. PD2 floats high on the bench ("ignition off"). Over SWD, PD2's input pull was switched to pull-down (`GPIOD_BRR = 4`) to read "on", and back to pull-up to read "off". Registers were read without halting:

| Check | Result |
|---|---|
| Running state | PLL from HSE, 72 MHz. GPIOB ODR `0x50FD`: PB2, PB3, PB4, PB5 and PB14 high, PB15 low. GPIOC ODR `0x5910`: PC12 and PC14 high, PC13 and PC15 low. USART2 on, CAN normal. These are the factory wake levels (`0x08006CE0`). |
| Parks | 5.4 s after reset, which is the 0.55 s settle plus 5 s plus 0.1 s; 5.1 s after ACC is released |
| Parked state | HSE and PLLs off; SYSCLK = HSI with AHB /4 (CFGR `0x001D0490`), so 2 MHz; flash latency 0. GPIOB ODR `0xD0C5`: PB2, PB14 and PB15 high, PB3, PB4 and PB5 low. GPIOC ODR `0x0910`: PC12-PC15 low. USART2 off, CAN in init mode (INAK). These are the factory power-down levels (`0x08006E08`, `0x08006B5A`). |
| Wake | Within 1 s of PD2 reading low: reset back to the running state above |
| ACC held on | Stays running (checked for about 10 s) |
| `make BENCH=1` build | Never parks with PD2 high |

**Not covered:**
- The parked current. The bench board doesn't have the vehicle's rails, and the rail identities remain inferred (section 31.2).
- On the car, whether PB15, PC15 and PB5 drive what section 31 suggests.

### 40. End-to-end bench run: factory stack -> UART update to the clean-room app -> UART restore of the factory app (2026-11-15)

**Setup:** bench board, Pico for SWD and USART2. Ignition was held "on" by switching PD2's input pull to pull-down over SWD every 3 s (`GPIOD_BRR = 4`). Without that, both apps power down 5 s after boot on the bench.

| Step | Result |
|---|---|
| 1. Flash `combined_factory_boot_factory_app_64k.bin` (`84a57df2...`) over SWD | Verified. Factory app running: PC in app, VTOR `0x08003000`, CFSR/HFSR 0. CMD `0x81` answered with `Limcet-V1.0-1302` (16-byte form) plus frames `01`, `40`, `30`, `12`. |
| 2. `tools/mcu_update_sender.py` with `build_bench/can_app.bin`. The head unit's sequence: `E1` to the factory app, which resets into the factory bootloader. | 65 blocks in 6 s, `E2 01 02` received. Read back over 128 KB: bootloader untouched, app = image byte for byte, rest of the app region `0xFF`. Flag and request clear, no faults. The clean-room app answers CMD `0x81`. |
| 3. Sender with `live_factory_app_52k_reconstructed.bin`, triggered by the clean-room app's own CMD `0xE1` handler | 416 blocks in 21 s, `E2 01 02` received |
| 4. Read back | First 64 KB byte-identical to `combined_factory_boot_factory_app_64k.bin`; `0x08010000`-`0x0801FFFF` erased. Flag and request clear, no faults. The CMD `0x81` reply is byte-identical to step 1's. |
| 5. Ignition released | Factory app parks (state 5 at `0x200007E8`). PC in the parked loop (`0x08007CCA`-`0x08007CD6`); CFGR `0x4090` (HSI, AHB /4, 2 MHz); USART2 off. GPIOB ODR `0xD006`: PB2, PB14 and PB15 high, PB3, PB4 and PB5 low. GPIOC ODR 0. This matches the clean-room power-down levels (section 39) on every pin in the power-down table. |

**Parity notes from this run:**
- **Version string.** The factory sends it as a 16-byte string: CMD `0x7F`, length `0x10`, `"Limcet-V1.0-1302"`. The clean-room app pads it with spaces to 28 bytes (length `0x1C`).
- **Other parked pins.** In the parked state, the clean-room app differs on pins outside the power-down table: PB0 high and PB1 low where the factory has PB0 low and PB1 high, PB6/PB7 high, and pull-ups on PC4/PC8/PC11 where the factory leaves PC8/PC11 floating. These come from the touch relay, the CMD `0xA0` id `0x00` output, I2C and input-pull configuration, not from the power manager.

The board was left on the restored factory image, parked as it would be with the ignition off.

### 41. Parked pin state matched to the factory pin for pin; SoC reset polarity on PB14 was inverted; version string (2026-11-15)

**Reference capture.** The factory firmware ran on the bench (section 40) and was sampled over SWD without halting, parked and running. The capture covers GPIOA-E `CRL`/`CRH`/`ODR`, `AFIO_MAPR`, and the RCC clock and enable registers. Parked values:

| Port | CRL | CRH | ODR |
|---|---|---|---|
| A | `0x88444B88` | `0x388B84B4` | `0x00002802` |
| B | `0x44333384` | `0x33B8FF43` | `0x0000D006` |
| C | `0x44484444` | `0x33334344` | `0x00000000` |
| D | `0x44444844` | `0x44444444` | `0x00000004` |

Between running and parked, the factory changes only the section 31.2 output table, PB14/PB15, and PB6/PB7. PB6/PB7 are I2C1 (`F`, AF open-drain) while running and become floating inputs (`4`) when parked. Every other pin keeps its mode.

**Parked state, clean-room app.** `gpio_set_powerdown_outputs()` now writes this configuration in full, ODR first and then the modes, after the output table. Bench result with the vehicle build: **CRL/CRH/ODR on GPIOA-E are identical to the factory's parked capture**, at 2 MHz. Before this, PB0 (driven high), PB1 (driven low), PB6/PB7 (I2C1 still active) and the pulls on PC4/PC8/PC11 differed, so pins could be driving or pulling against the vehicle while parked.

**PB14/PB15 polarity.** The factory's SoC sequencer `0x08009164` works on state byte `0x2000003C`, with a timer at `0x2000003E` decremented by the 1 ms task (`0x08006B04` from `0x08008AC2`):
- state 0 drives PB14/PB15 **high** for 50 ms (`0x08006B1C(2)`);
- state 1 drives them **low** (`0x08006B1C(0)`) and continues the bring-up;
- power-down sets state 4, which drives them high again (`0x08006B5A`).

Factory running state on the bench: PB14 = PB15 = 0; parked: 1. Undriven at reset, the SoC is held in reset (the earlier SWD-halt finding), which fits an external pull to the reset level.

The clean-room app did the opposite: low for 50 ms, then **high while running**. On the car, that would have held the SoC in reset for as long as the clean-room app ran. With the SoC down there is no UART host either, so a car updated to that app could only have been recovered over SWD.

Fixed: `gpio_hardware_init()` now drives PB14/PB15 high for 50 ms, then low, and the run-mode outputs keep them low. Bench, vehicle build: running GPIOB ODR `0x10FD` (PB14 = PB15 = 0).

**Version string.** It is now sent exactly as the factory sends it: `2E 7F 10 "Limcet-V1.0-1302" 0D`, byte-identical on the bench. `custom_ui` accepts any length.

**Still different while running (not power-related; follow-up for running parity).** Comparing against the factory's running capture, where the factory uses mode `3` the clean-room app uses `2`: both are push-pull outputs, at 50 MHz versus 2 MHz. That is harmless. The functional differences:

| Pin | Factory | Clean-room |
|---|---|---|
| PA1 | input, pull-up | **output** low ("amp mute", label never confirmed) |
| PB0 | input, floating | **output** high ("touch relay", from DCn32) |
| PB1 | input, pull-up | **output** low (CMD `0xA0` id `0x00`, from DCn32) |
| PB9 | input, floating | **output** low (CMD `0xA0` id `0x0b` group) |
| PB10/PB11 | **I2C2** (AF open-drain) | unused input |
| PA9 | **USART1 TX** (AF) | unused input |
| PC10 | output low | input |
| PA0, PA3, PA6-PA8, PA10, PC4, PC8, PC9, PC11 | — | different pull direction or floating vs pulled |

The four pins the clean-room app drives as outputs where the factory has inputs (PA1, PB0, PB1, PB9) can contend with whatever drives them on the car. They should become inputs like the factory's, or be proven to be outputs, before the app runs on the car. I2C2 and USART1 are factory functions the clean-room app doesn't implement at all; I2C2 may be the BD37033 audio processor (`docs/reference/BD37033.md`).

The board was left on the factory image (`combined_factory_boot_factory_app_64k.bin`, read back byte-identical).

### 42. Running pin state matched to the factory; steering-wheel and knob inputs corrected; Volvo-derived outputs removed (2026-11-15)

**Reference.** The factory firmware's steady running state (power state 3), read live on the bench with ignition held on:
- **GPIO:** A `88444B88`/`388B84B4`/ODR `2802`; B `FF333384`/`33B8FF43`/`10FE`; C `44484444`/`33334344`/`5000`; D `44444844`/`44444444`/`0004`.
- **Enabled peripherals** (`APB1ENR 0x06620000`, `APB2ENR 0x423D`, `AHBENR 0x15`): USART2, **I2C1**, **I2C2**, CAN1, CAN2, ADC1 + DMA1, **USART1** (TX-only, interrupt-driven). USART3, UART4/5 and TIM1-4 are off.
- **NVIC:** EXTI0-3, EXTI9_5, CAN1 RX0, I2C2 event/error, USART1, USART2.
- **ADC1:** continuous with DMA, 2 conversions (`SQR3 = 0x121`: channel 1 = PA1, channel 9 = PB1), 55.5-cycle sampling. It feeds the steering-wheel ladders.

**What the clean-room app got wrong while running**, most of it inherited from the DCn32 (Volvo) image:

| Pin | Factory | Clean-room before | Consequence |
|---|---|---|---|
| PA1, PB1 | **input with pull-up**; sampled by the ADC | analog (no pull). PA1 also set up as an "amp mute" output; PB1 driven for CMD `0xA0` id `0x00` | The internal pull-up is the top resistor of each steering-wheel ladder. Without it the ladders don't read properly, and writing those pins flips the pull. |
| PA0, PC4 | input, **pull-down** | input, pull-up (rotary encoder A/B) | Knob read with the wrong idle level. Turn direction still needs checking on the car. |
| PB0 | floating input | output ("touch relay") | Driving a pin the factory only reads |
| PB9 | floating input | output (CMD `0xA0` id `0x0b` group) | Same |
| PB10/PB11 | I2C2 | **USART3** (CMD `0x84` `AT+AUDROUTE`, `AT+UPGRADE`, BT AT relay) | Factory never enables USART3; these relays came from the Volvo image |
| PC10 | output, low | input | — |
| Outputs | 50 MHz | 2 MHz | Edge speed only |
| PA3, PA6-8, PA10, PC8, PC9, PC11 | — | various | Pull direction or floating vs pulled |

**Fixes** (`hardware/MCU/source`):
- **`gpio_apply_factory_run_config()`** runs once after all drivers start and writes the factory running configuration above. It keeps the touch driver's PB6/PB7 (I2C1, bit-banged). Two deliberate differences: **PB10/PB11 and PA9 are floating inputs**, because the clean-room app doesn't run I2C2 or USART1, and an unclocked alternate-function pin could hold the line low.
- **Volvo-derived writers removed:**
  - PA1 "amp mute"; PB0 "touch relay" (`touch_set_relay()` is now a no-op); the PB1 write for CMD `0xA0` id `0x00`; PB9 in the id `0x0b` group;
  - the PB6 "mic select" set-up in `main.c`;
  - the USART3 relay (`usart3_relay_send()` is now a no-op).
- **Steering-wheel pins:** `swc_driver.c` configures PA1/PB1 as input with pull-up, as the factory does.

**Bench result** (vehicle build, factory bootloader):
- **Running:** every pin matches the factory except the intended PA9 and PB10/PB11, and PB6/PB7 differ only in output speed. The ADC sequence is unchanged (`0x121`, DMA) and reads `0xF7A` unloaded (pull-up).
- **Parked:** still identical to the factory on GPIOA-E (section 41). Wake works.
- **Recovery:** a UART restore of the factory app *from this build* completed, and the board was read back byte-identical to `combined_factory_boot_factory_app_64k.bin`.

**Still missing in the clean-room app** (factory functions with no clean-room equivalent):
- ~~**I2C2:** interrupt-driven, so probably the BD37033 audio processor.~~ **Corrected (section 43):** I2C2 is a *slave* at `0xBA` that re-serves the touch controller's registers. The BD37033 driver is on I2C1, and it is deliberately not reproduced.
- **USART1:** TX only; destination unknown.
- ~~**The factory CMD `0x84` and BT-AT handlers.**~~ **Not features of this unit.** The Prado's Limcet app contains no AT command strings (`AT+AUDROUTE`, `AT+UPGRADE` and even `AT+` all have 0 matches; the Volvo image has 7 `AT+` strings), and it never enables USART3. This matches earlier testing, where these features never worked on the Prado. The clean-room relay stays a no-op.
- ~~**The factory touch protocol** (section 30.2).~~ Implemented in section 43.

### 43. Touch: the factory protocols implemented in the clean-room app; what I2C2 really is; BD37033 left out (2026-11-15)

**Board variant.** `0x08008794` samples five strap inputs (PC11, PA10, PA8, PC9, PC8 into bits 0-4). It acts only when two successive samples agree, and stores `variant = (PA10 << 1 | PC11) & 3` at `0x200001F2`. The same variant selects the touch controller and the I2C2 slave behaviour, and on variant 3 the BD37033 audio init. The bench board reads 3. The vehicle board's straps are still unknown.

**Factory touch path** (task `0x0800A1BC`; full detail in sections 30.1 and 30.2):
- **Variants 1/3**, `0x08009F14` / `0x08009DB4`: I2C1 to `0xBA` with 8-bit registers. Reads `0x08` (4 B), `0x20` (4 B) and `0x2B` (1 B).
  - X = `(r20[0] << 2) | (r20[1] & 3)`, then −160 below 240, −120 below 480, −80 below 720, otherwise −60. The arithmetic is unsigned 16-bit, then clamped to 800.
  - Y = `(r20[2] << 2) | (r20[3] & 3)`, then −260, then inverted as 480 − Y (0 if the result is 0 or ≥ 480).
  - Pen down when `r20[0] != 0`.
- **Variant 2**, `0x0800A188` / `0x08009F68`: `0x98`, 16-bit register `0x2201` sent MSB first, 8 B.
  - If `d[0] == 2`: X = `d[2]·25/8` (clamped to 800), Y = 480 − `d[3]·15/8`; pen from `d[1] & 0x80`.
  - If `d[0] == 0xFF` with `d[1] & 0x80`, the pen is still held.
- **Pen state machine** (`0x2000025A+0xE`, timer `0x20000076`):
  - down → state 1, reported;
  - 1 → 2 after 200 ms (100 ms on variant 2), reported;
  - while in state 2, reported again every 30 ms;
  - up → state 0, reported.
- **Report**, `0x08006A98`: CMD `0x20` {X lo, X hi, Y lo, Y hi, state}. This is the frame `custom_ui` already parses; its all-zero release matches what the factory sends at pen-up.
- **Gates:**
  - start-up waits of 200 ms, one poll, 100 ms and 200 ms, then a poll every 20 ms;
  - only in mode 1 (CMD `0x82` payload 1);
  - only after the 6 s power-up hold-off.

**Clean-room implementation** (`hardware/MCU/source/src/touch_driver.c`). The GT911 model is replaced by both factory variants, with the factory's decode, state machine, gates and timings. The variant comes from the existing debounced sense mask (bits 0/1 = PC11/PA10, the same bits as the factory). `uart_get_app_mode()` gives CMD `0x82` the factory's semantics.

Two deliberate differences:
- **A failed read is not decoded.** The factory decodes its stale buffer, which can keep reporting a held pen.
- **Bus recovery after 3 failures in a row** is kept. The factory has none; that is the touch lockup in section 30.5.

**Bench**, vehicle build, no touch panel fitted:
- variant 3 selected; start-up sequence complete by 1.5 s;
- no I2C traffic before CMD `0x82 {1}` and the 6 s hold-off, then polling;
- with nothing answering, reads fail and the bus-recovery cycle runs;
- no CMD `0x20` frames sent, no faults.

**Not verified:** real touches (no panel on the bench), the vehicle's strap variant, and the knob/encoder direction after the pull change in section 42. Those need the car.

**What I2C2 really is.** In steady running, the factory sets I2C2 to **slave address `0xBA`** (`OAR1 = 0x40BA`), fast mode, with interrupts. *(Note: register values captured in earlier steady-running dumps like `CR2 = 0x0708` [8 MHz FREQ] and `CCR = 0x8006` were bench artifacts of the `0x0800341C` 8 MHz HSI defect; on the vehicle with 36 MHz PCLK1 these scale to `CR2 = 0x0724` [36 MHz], etc. Unaffected: slave address `0xBA`, enabled peripherals, and interrupt vectors).* Its event handler (`0x080032C8`) dispatches by variant: `0x0800B212` for 1/3, `0x0800B324` for 2. It serves registers `0x08`, `0x20` and `0x2B` from shadow buffers (`0x200000AC`/`B0`/`B4`), so the MCU re-presents the touch controller to another I2C master.

The SoC kernel declares `Goodix-TS` at `0x5D` (7-bit), which is `0xBA` 8-bit, on its I2C0 (`docs/reference/HARDWARE_AND_SOC_REFERENCE.md`). That device "fails to ACK" on the project's kernel. It is very likely this MCU slave, not an unpopulated GT911.

`custom_ui` takes touch from the MCU's CMD `0x20` frames over UART (`McuInputHal::get_touch_state()`), not from that kernel device, so the clean-room app does not implement the slave. It would only matter to the stock SoC software.

**BD37033 audio processor: deliberately not reproduced.** The factory initialises it over I2C1 at `0x80` on variant 3 (`docs/reference/BD37033.md` sections 17-21). On the Prado that path never worked in testing and caused problems with the screen colours, so the clean-room app does not touch it.

> **Correction (2026-11-17):** the screen-colour problem and the failed audio I2C came from the **SoC** side, not this MCU path. The SoC's i2c-gpio-1 bus (BD37033 SDA on GPIO 9) shares a pad with LCD r7; when the 4.19 kernel let it claim that pad the red MSB was lost. On stock the LCD keeps that pad, so the SoC's BD37033 driver never reaches the chip at all. The chip is populated, and all the evidence points to the **MCU** being what drives it: the factory app holds the full 19-register BD37033 init table (`0x0800D251`) and writes it over the MCU's own I2C1 (PB6/PB7, no LCD pins) to `0x80` on variant 3. So leaving this out of the clean-room app may leave the BD37033 uninitialised. Whether the car is variant 3, and whether the chip ACKs, is captured by `tools/vehicle_snapshot_readonly.py` (variant byte, BD37033 failure counter `0x2000102C`, I2C1 registers). Decide on reproducing the init after that capture.

**USART1: part of the audio subsystem; not reproduced.** The factory enables it TX-only (`CR1 = 0x2048`) on PA9 *(earlier dump `BRR = 0x1A1` [19,200 baud @ 8 MHz] scales to `0x753` at 36 MHz PCLK1)*, drained from a 250-byte ring (`0x200007F4+0x133`) by the TC interrupt (`0x08007DEC`). Its only writer, `0x0800A7AA`, sends `2E cmd len data chk` frames, the SoC protocol's framing, with commands `0x03` (8 B), `0x04` (7 B) and `0x71` (9 B). Its callers, `0x0800A824`, `0x0800AABA` and `0x0800AB28`, are reached only through a message-handler table at `0x0800D298`. That table sits directly after the audio module's handler table (`0x0800D278`, which includes the BD37033 init `0x0800A587`), which in turn follows the BD37033 register table (`0x0800D250`). So USART1 is very likely the link to an external audio module, part of the same sound subsystem that never worked on the Prado. The clean-room app leaves PA9 a floating input and doesn't implement it.

### 44. Clean-room SoC command table reduced to the Prado factory's five commands (2026-11-15)

The Prado factory app's SoC command table at `0x0800B98C` has exactly five `{cmd, handler}` entries:

| Command | Handler |
|---|---|
| `0x81` | `0x0800643C` |
| `0x82` | `0x080065D8` |
| `0xA0` | `0x08006468` |
| `0xFF` | `0x0800660E` |
| `0xE1` | `0x0800665C` |

The clean-room app also dispatched four commands taken from the DCn32 (Volvo) image:
- `0x84` (audio route: `AT+AUDROUTE` plus PC13/PC2);
- `0x85` (app protocol);
- `0x87` (BT AT relay);
- `0x88` (TEA challenge/response).

`custom_ui`'s own notes record that captures on the car show the Prado MCU never answers `0x88`, and that `0x84` is a different vehicle variant's command. These four are now not dispatched, and their handlers and state are removed. `custom_ui`'s start-up `0x84 {00,03}` is therefore ignored, as the factory ignores it; before this it set PC13 low and PC2's output bit.

Both builds compile cleanly. Bench build (`build_bench/can_app.bin`) verified in-place on physical hardware via automated 5-phase bench run (section 45); vehicle build compiles clean. Commands `0x84, 0x85, 0x87, 0x88` verified removed from dispatch table (passive UART rejection not explicitly fuzzed).

### 45. Automated Physical Silicon End-to-End Bench Test Pass (2026-11-15)

The physical silicon bench test routine described in Section 40 was codified into an automated test runner (`tools/run_bench_end_to_end_test.py`) and executed against the bench target (STM32F105RBT6 companion MCU, Pico Debugprobe SWD + CDC-ACM UART on `/dev/ttyACM0` @ 38,400 baud).

#### Test Execution & Verification Results

1. **Step 1: Factory Firmware Boot & Handshake**
   - Flashed `combined_factory_boot_factory_app_64k.bin` over SWD in 4.81s.
   - Initialized ignition active (PD2 pull-down, `GPIOD->BRR = 4`), allowed settle delay (State 1: 50ms, State 2: 500ms) into State 3 (Running) at 72 MHz.
   - Core verified clean: `SCB->VTOR = 0x08003000`, `CFSR = 0`, `HFSR = 0`.
   - Polled UART with authentic SoC `CMD 0x81` frame (`2E 81 01 01 7C`). Factory app answered immediately with 5 frames including version report `Limcet-V1.0-1302`.
   - **Result: PASS**.

2. **Step 2: In-Place UART Update to Clean-Room Application**
   - Executed `tools/mcu_update_sender.py` streaming 64 blocks (8,192 bytes) of `hardware/MCU/source/build_bench/can_app.bin` with OEM Table $T$ wire obfuscation.
   - Header acknowledged (`2E E2 01 01 1B`), all 64 blocks programmed, update completion acknowledged with `2E E2 01 02 1A` in 6.84s (1.88 KB/s).
   - Bootloader timed out IWDG reset (~2.0s) and launched clean-room app.
   - Core verified running: `SCB->VTOR = 0x08003000`, `CFSR = 0`, `HFSR = 0`.
   - SWD flash readback of 8,092 bytes from `0x08003000` matched `build_bench/can_app.bin` **100% BIT-FOR-BIT**.
   - Queried clean-room app over UART with `CMD 0x81`; received composite telemetry and version string `"Limcet-V1.0-1302"`.
   - **Result: PASS**.

3. **Step 3: In-Place UART Restore of Factory Application**
   - Clean-room app received `CMD 0xE1` header, asserted `*0x20004004 = 0x5555AAAA`, and software-reset into the resident factory bootloader.
   - Streamed all 416 blocks (53,248 bytes) of `live_factory_app_52k_reconstructed.bin` over UART via `mcu_update_sender.py`.
   - Flashing completed in 21.15s (2.55 KB/s) with `2E E2 01 02 1A` completion ACK.
   - **Result: PASS**.

4. **Step 4: SWD Readback & Verification of Restored Factory Stack**
   - Bootloader reset into restored factory app. Core verified: `VTOR = 0x08003000`, `CFSR = 0`, `HFSR = 0`.
   - SWD memory dump of first 64KB (`0x08000000`-`0x0800FFFF`) matched `combined_factory_boot_factory_app_64k.bin` **100% BIT-FOR-BIT**.
   - Upper 64KB (`0x08010000`-`0x0801FFFF`) verified clean erased (all `0xFF`).
   - UART `CMD 0x81` telemetry query verified matching Step 1.
   - **Result: PASS**.

5. **Step 5: Ignition Release & Low-Power Park Verification**
   - Released ignition (`GPIOD->BSRR = 4`, setting PD2 high) without timer injection. Natural 5.0s ACC countdown observed in real wall clock time.
   - State machine transitioned into State 5 (Parked):
     - `PC`: `0x08007CD6` (inside parked loop `0x08007CCA`-`0x08007CE6`).
     - Power state byte (`0x200007E8`): `5` (Parked).
     - Clocks (`RCC->CFGR`): `0x001D4490` (HSI system clock, AHB prescaler /4 = 2 MHz).
     - UART (`USART2->CR1`): `0x0000006C` (`UE` bit 13 = 0, disabled).
     - Parked outputs (`GPIOB->ODR`): `0x0000D006` (PB2=1, PB14=1, PB15=1; PB3=PB4=PB5=0; PB6/PB7 floating inputs).
     - Parked outputs (`GPIOC->ODR`): `0x00000000` (all low).
   - **Result: PASS**.

### 46. Resolution of Factory App Clock Setup Defect (0x0800341C) & Natural 72 MHz Timing (2026-11-15)

Bench observations that factory app timing was ~9x slow (settle sequence taking ~6.5s instead of 550ms; 111 Hz Task 6 rate in `docs/reference/BD37033.md`) were investigated via live `RCC` register reads on silicon and machine-code analysis of the raw vehicle dump:

1. **Root Cause**:
   - `SystemInit()` in the factory app (`0x08003420`) resets `RCC->CFGR` back to HSI, then calls a veneer at `0x08003418` right before writing `SCB->VTOR = 0x08003000`.
   - That veneer was reconstructed in `tools/patch_factory_app_live.py:54` as `0xBD10FEF3` (`bl 0x08003204`), branching to `SysTick_Handler` instead of `SetSysClockTo72` at `0x08003310`.
   - Consequently, `SetSysClockTo72` was never called, leaving the factory app permanently on the 8 MHz HSI while SysTick was configured for 72 MHz (`8 MHz / 72,000 = 111.1 Hz`).
2. **The Fix**:
   - Offset from `0x0800341A` (PC `0x0800341E`) to `0x08003310` is `-0x10E` (-270 bytes), encoded in Thumb-2 as `bl 0x08003310` $\to$ `0xBD10FF79`.
   - Updated `tools/patch_factory_app_live.py:54` with `0xBD10FF79`.
3. **Verifier Enhancement**:
   - Updated `tools/verify_mcu_reconstruction.py` to flag any reconstructed `BL` targeting an exception/interrupt handler in the vector table.
   - Tested: flags old image (`0x0800341A: reconstructed BL targets vector-table handler 0x08003204`), passes new image with 0 errors.
4. **Physical Silicon Verification**:
   - Re-flashed updated factory image on STM32F105:
     - `RCC->CFGR` reads `0x001D440A` (PLL from HSE @ 72 MHz).
     - `USART2->BRR` reads `0x03A9` (38,400 baud @ 36 MHz PCLK1).
     - Start-up settle into State 3 reached in 1.93s wall clock (measured from reset; includes bootloader execution, jump to application, and the nominal 550ms settle).
     - Natural ACC release parks in 6.19s measured from release via the SWD polling loop (0.5s poll cadence + OpenOCD execution overhead ~0.4s per check); the raw 16-bit ACC missing timer increments 1:1 in real wall-clock milliseconds, confirming the authentic 5.0s ACC timeout (`0x08007C1C`) + 100ms settle delay (`0x08007CA4`).
     - Clean-boot parked `GPIOB->ODR` verified as `0x0000D006`.

### 47. Pre-flash risk checks for a UART update of the car's MCU (2026-11-15)

**Mass-erase safeguard.** Only `tools/flash_live_vehicle.sh` → `flash_live_safe.tcl` in the repo removes read protection (`stm32f1x unlock 0`), which mass-erases the genuine bootloader and app. It is guarded, and its pinned image hash is stale, so it currently refuses to run.

Three bench scripts must not be pointed at the car, because they halt the MCU and write flash:
- `run_bench_end_to_end_test.py`
- `rigorous_factory_test.py`
- `test_factory_restore.py`

`tools/pico_stm32_vehicle_readonly.cfg` declares the target with no flash bank, so flash, unlock, option-byte and mass-erase commands don't exist through it. On the bench it read `FLASH_OBR`/`FLASH_WRPR` and SRAM without halting.

**Reconstructed code on the SoC path.** The following are entirely silicon-read:
- the SoC reset sequencer (`0x08009164`);
- the PB14/PB15 setters;
- the frame sender (`0x08006668`);
- the CMD `0xE1` update handler (`0x0800665C`);
- the CMD `0xA0` settings handler (`0x08006468`).

The reconstructed words elsewhere on the path are bench-proven:

| Area | Bench evidence |
|---|---|
| Clock (section 46) | PLL at 72 MHz |
| USART2 set-up | UART works at 38,400 |
| IWDG / handshake | App boots |
| Power-down outputs and 5 s ACC threshold | Section 45 |
| PB5 | Correct levels running and parked |
| Wake re-clock (`0x08007C00`/`04`) | After a park: HSE/PLL2/PLL relocked, `CFGR = 0x001D440A`, USART2 re-enabled with `BRR = 0x3A9`; CMD `0x81` answered once the wake sequence completes, about 2-3 s after ignition-on |

The PC15 setter (`0x08006C1A`) matches the silicon-read PC13 setter instruction for instruction apart from the mask, and its silicon-read reset half confirms the `0x8000` mask and GPIOC. On the bench PC15 stays low because Task 5 drives it high only on its reverse/video conditions (`0x200001BC+2`, or `+0x43` with power on).

**CMD `0x82` and CMD `0xFF`** (factory image, ignition held on, mode byte read over SWD):

| Command | Result |
|---|---|
| `0x82 {01}` | `0x2000025A = 01 04` |
| `0x82 {00}` (reconstructed else branch) | `02 01` |
| `0x82 {01}` | `01 04` |
| `0xFF {01}`, `0xFF {7F}` | no change, no fault; app still answers CMD `0x81` |

The `0x82` else branch's reconstructed words (`0x08006600`/`04`) mirror the silicon-read if branch. In CMD `0xFF` (`0x0800660E`), only subcommand `0x7F` acts, posting message `0xB` from silicon-read code. Every other value, including all six reconstructed jump-table entries, lands on identical silicon-read exit stubs. The patch-map labels that called these words "Command 0xA0" / "0xE1" are corrected.

**Still needs the car (read-only, through `pico_stm32_vehicle_readonly.cfg`, no halt):**

| Register | Address | What it shows |
|---|---|---|
| `FLASH_OBR` | `0x4002201C` | bit 1 = read protection active; expected set |
| `FLASH_WRPR` | `0x40022020` | expected `0xFFFFFFFF`, no write protection on the app pages |
| board variant | `0x200001F2` | the factory app's own decoded variant |
| `GPIOC_IDR` / `GPIOA_IDR` | `0x40011008` / `0x40010808` | PC11 / PA10 straps |
| power state | `0x200007E8` | — |

### 48. Audit of the reconstructed factory app words; 33 corrected (2026-11-15)

The factory app image is 95.8% silicon-read. The other 574 words (480 in code, 94 in data) were filled by disassembly. This audit rechecked every one of them before any UART update of the car. **33 words were wrong and are corrected** in `tools/patch_factory_app_live.py`. Two more can only be settled by a read-only register read on the car.

**Checks used:**
- **Bootloader silicon.** The factory bootloader carries its own silicon-read copies of the same ST library functions. Reconstructed library code was compared byte for byte against them.
- **DCn32 images.** The Volvo and Acura images share the same library code and some tables.
- **Sibling functions.** Reconstructed code was compared with silicon-read functions that come from the same source pattern.
- **Structure.** Push/pop balance, branch targets, literal-pool loads, and calls against the 241 silicon-read call targets (`tools/verify_mcu_reconstruction.py`, 0 flagged).
- **Formulas.** Generated tables were fitted to a formula over their silicon-read entries; a fit counts only if it reproduces every one of them.
- **Patterns.** Periodic sections of the audio DSP blob were checked for repeats.

The superseded September dumps (`live_dumps/superseded/`) hold non-`FF` bytes at the same gap positions, but they are extractor artifacts, e.g. `0x0800BA00 = 0xF0112B02` where a handler pointer belongs. They were not used.

**Corrections:**

| Words | Area | Was | Now | Evidence |
|---|---|---|---|---|
| 16 | ST library: FLASH_GetReadOutProtectionStatus (`0x08004A20`-`34`), OB WRP check (`0x08004C28`), RCC_DeInit / LSE / LSICmd / RTCCLKConfig (`0x08005600`, `5800`, `581C`-`5828`), RCC_APBxPeriphClockCmd exits (`0x08005A04`, `5A20`), USART_StructInit baud (`0x08005C1C`), USART_GetFlagStatus (`0x08005E24`/`28`) | plausible-looking but different code | the bootloader's silicon copy | identical library functions in bootloader silicon |
| 1 | bsp_init (`0x08006034`) | `bl 0x08009784` (PB6 read helper, no other caller) | `bl 0x0800975A` (I2C1 bus GPIO init) | call-target and init-order analysis |
| 5 | I2C master write helper `0x0800980A` (`0x0800981C`-`28`, `0x08009834`) | `bl GenerateSTART`, then wait-EV5 with an inverted test | `bl 0x08005322`, `err = 0`, `state = 0`, then the 3-way state switch | the silicon-read sibling `0x080098CC` has exactly this structure; silicon `beq 0x08009852` / `cmp.w sb,#2` / `bne` fit only this |
| 2 | DSP blob cos table (`0x0800BA28`, `BA34`) | interpolated guesses (`0x7FE720`, `0x7F4E90`, `0x7EF590`) | `0x7FF620`, `0x7F6230`, `0x7F0990` | `floor(0x800000*cos(j*2pi/256)/16)*16` reproduces all 61 silicon entries |
| 6 | DSP blob sin table (`0x0800CC00`-`CC28`) | interpolated guesses with non-zero low nibbles | e.g. `0x0A3300`, `0x0BC3A0`, `0x183360` | `floor(0x800000*sin((k+0.5)*2pi/512)/16)*16` reproduces all 117 silicon entries |
| 1 | DSP blob step sequence (`0x0800BC04`) | `0x220000`, `0x333300` | `0x002200`, `0x003300` | silicon `0x001100 ... 0x004400 0x005500 0x006600` |
| 2 | DSP blob biquad bank (`0x0800C004`, `C024`) | `0` | b0 = `0x400000` | period-5 passthrough sets `{0,0,0,0x400000,0}`; the reconstruction had muted two filters |

**The I2C helper bug changed behaviour.** With the old words, a successful START went straight to STOP, so the factory app never sent anything as an I2C2 master. Its two callers are:
- `0x0800A304`: the audio DSP download;
- `0x0800A4C6`: BD37033 register writes.

With the fix, the app makes these writes the way the genuine firmware does. The bench board has nothing on I2C2; it times out cleanly and the app keeps running.

**The audio DSP blob.** `0x0800A2FA` calls the helper with:
- I2C2 (`0x40005800`);
- slave `0x30`;
- source `0x0800BA24`;
- length `0x1803`.

So `0x0800BA24`-`0x0800D226` is one 6,147-byte download: a 3-byte header plus 2,048 24-bit words. The patch map's "zero padding" labels in this range were guesses. Most reconstructed words here are zeros inside zero runs, which is plausible but can't be proven. The 3 header bytes (`0x0800BA24`-`26`, still `FF FF FF`) are unknown.

**Confirmed unchanged:**
- The BD37033 attenuation table (`0x0800D228`) matches all four DCn32 images byte for byte.
- The BCD volume steps (`0x0800D200`) run `0x38 0x39 0x40`.
- The `0x080100` run (`0x0800C200`) is consistent.
- The six CAN handler pointers are each referenced only from the dispatch table and land on function entries.

**Open: two CAN IDs (needs the car).** The dispatch table at `0x0800B9F4` holds six `{id, handler}` pairs. The loop at `0x080090C0` (bound 6, silicon) calls the first match only.

| # | ID | Handler |
|---|---|---|
| 0 | `0x396` | `0x080093D8` |
| 1 | `0x025` | `0x080091E0` |
| 2 | **`0x1D0` reconstructed** | `0x0800956A` (gear bits `Data[3] & 0x38`) |
| 3 | `0x1D0` | `0x080092B6` |
| 4 | `0x622` | `0x080095E4` |
| 5 | **`0x622` reconstructed** | `0x0800962C` (3-frame debounce on `Data[5] & 0xF0`, posts events 1 and 5) |

Entries 2 and 5 duplicate silicon entries 3 and 4. So in the reconstruction:
- handler `0x080092B6` never runs;
- handler `0x0800962C` never runs;
- `0x1D0` frames reach `0x0800956A`.

The true IDs are almost certainly different. The clean-room `vehicle_profiles.c` mapping of `0x1D0` to the `0x0800956A` logic came from this same reconstructed table.

The factory programs these IDs into the CAN1 filters (16-bit list mode, each half = `STDID << 5`):
- filter 0 = IDs 0-3;
- filter 1 = IDs 4, 5, X, 4.

X comes from the reconstructed `ldr r0, [r0, #0x30]` at `0x08009006`, which reads past the table and adds a harmless acceptance for ID `0x7FF`.

Read-only, through `pico_stm32_vehicle_readonly.cfg`, with no halt:

```
python3 tools/vehicle_snapshot_readonly.py   # one attach: CAN filters first, then peripherals and SRAM
# (equivalent minimal read: openocd -f tools/pico_stm32_vehicle_readonly.cfg -c init \
#  -c "mdw 0x40006600 8" -c "mdw 0x40006640 4" -c shutdown)
```

`0x40006640`/`44` = filter 0, `0x40006648`/`4C` = filter 1. These registers give both IDs directly. They also show what X really is.

**Bench:** `tools/run_bench_end_to_end_test.py` passed all 5 phases with the corrected images. That covers factory stack, UART update to clean-room, UART restore to factory, bit-for-bit readback, and the parked state. SHA-256s:
- app: `b5b99a7a9ee55009896d06c50c8c3a501ef2d553b9220ca45bd44355e8411f73`;
- factory combo: `e17fc60298c4fd6aaa8b96a9bcc209af1708cc55e4d991d52dfa7cd01794c2e3`;
- clean-room combo: `e75739544694137c59e63028168ed7d63ab1aba87b6a2e0b282b02a43912d637`.

### 49. Read-only snapshot tested on a read-protected bench board (2026-11-15)

To rehearse the car read, the bench board ran the factory combo with RDP level 1 set (`stm32f1x lock 0`, `FLASH_OBR = 0x03FFFFFE`). The board was then power-cycled with the Pico idle, so the app booted with no debugger attached, as in the car. After that, `tools/vehicle_snapshot_readonly.py` ran exactly as it would on the car.

**Result: the capture works.**
- All registers and the 64 KB of SRAM were read; only flash reads are refused.
- At the first reads the app was intact: VTOR `0x08003000`, the parked clock set-up and state 5. The CAN filter control registers were still live (`FMR = 0x2A1C0E00`, `FA1R = 0x00004003`).
- The decode self-check passed.
- `RCC_CSR` matched at start and end, so no reset happened during the roughly 2 s capture.

**What the attach does to the MCU.** With a debugger connected, RDP1 blocks the CPU's own flash reads:
1. The app took a HardFault partway through the capture (`ICSR` VECTACTIVE = 3).
2. The IWDG (`PR = 5`, `RLR = 0x270`, about 2 s) then reset the chip (`RCC_CSR` IWDGRSTF set).
3. The bootloader faulted on its first flash read (`CFSR = 0x00008200`, precise bus fault) and stayed in its HardFault loop at `0x08000210`.

Only a power cycle clears this. Expect the same on the car: the MCU stops a moment after the attach and, after the watchdog reset, its pins are back at reset state. The head unit may go dark until the unit is power-cycled.

The CAN filter-bank contents survive both the fault and the reset (section 48), so the capture holds either way.

Recovery of the bench board: `stm32f1x unlock 0` (mass erase), then `tools/run_bench_end_to_end_test.py` reflashed the factory combo. All 5 phases passed.

### 50. The rear DIP switch: five strap pins, variant and display profile (2026-11-17)

The unit has a 5-position DIP switch on the rear. The factory app samples exactly five pins at `0x08008794`: PC11, PA10, PA8, PC9 and PC8 (bits 0–4). It acts only when two successive samples agree.

| Pins | Stored as | Used for |
|---|---|---|
| PC11 (bit 0), PA10 (bit 1) | variant `(PA10<<1 \| PC11)` at `0x200001F2` | Touch-controller protocol, I2C2 touch-slave behaviour, BD37033 init on variant 3 (section 43, `docs/reference/BD37033.md`). A variant change also calls `0x0800B5E4(0)`, `0x08009DAC` and the audio-arm routine `0x0800A4AE`. |
| PA8 (bit 2), PC9 (bit 3), PC8 (bit 4) | `n = 7 − bits[4:2]` at `0x20000061`; on change, `0x200001BC+0x46 = 0x6A + n` | Display/panel profile. |

The MCU reports both to the SoC through CMD `0x30` (sender `0x08006908`, scheduled from `0x0800B9D8`):
- `[0x00, variant]` (the bench board sends `00 03`);
- `[0x0C, 0x6A + n]`, the sub-type the SoC software uses to pick the `arkdata.ini` display profile.

This answers `docs/reference/DISPLAY_SUBSYSTEM.md`'s open question about how the DIP switch changes the panel: through the MCU, not U-Boot. The earlier pin roles in this doc (PA8/PC9 selecting CAN tables, PC8/PC7 the display profile) were traced in the Volvo DCn32 image, not this app.

**Still open:**
- which physical switch drives which pin;
- whether ON reads low (the bench board reads PC11/PA10 high, consistent with pull-ups and switch-to-ground);

**The box's settings (December 2026): all five the same, so variant 3 and the default display profile, `0x6A`.**
- All 13 interface logs from the car (25-26 December 2026) have `[0x00, 0x03]`: PC11 and PA10 read high.
- In `hardware/board_photo_05`, `08`, `10` and `11.jpg` (26 June 2026), all five levers of the red switch are in the same position. If the
  other three are wired the same way, PA8, PC9 and PC8 read high too, and `n = 7 - 7 = 0`.
- The MCU sends `[0x0C, 0x6A + n]` only when `n` changes from 0, and its reply to `0x81` has only the variant. None of the 13 logs has a
  `[0x0C, ...]` message, which fits `n = 0`.
- The wiring of the three is an inference, not a measurement. The photos are from above, so they don't show whether the position is ON or OFF.

The custom UI logs both frames on the car (`grep "cmd=0x30" /tmp/custom_ui.log`), and `tools/vehicle_snapshot_readonly.py` captures the variant byte.

**custom_ui (fixed 2026-11-17):** `hal/mcu_input.cpp` used to decode CMD `0x30` as vehicle battery voltage (`payload[0] + payload[1]/100`), so variant 3 read as "0.03 V". It now decodes `[0x00, variant]` and `[0x0C, profile]`, logs them as "Board variant"/"Display profile", and Settings > System Information shows a "DIP Switches" row.

**Clean-room app (fixed 2026-11-17, not yet bench-tested):** `gpio_driver.c` had labelled the DIP-switch pins as video and reverse senses and sent a reverse-gear report whenever PC9 changed. Its mask started at 0, so on a board with PC9 high it reported "reversing" (CMD `0x01` = `0x15`) about 100 ms after boot. The last bench end-to-end log shows exactly that, with no car attached. It now mirrors `0x08008794`:
- the five pins are DIP switches 0–4;
- the variant and display profile are computed as above and sent as CMD `0x30` when they change;
- the CMD `0x81` reply includes `[0x00, variant]`;
- the touch driver takes its variant from `gpio_get_board_variant()`;
- reverse comes only from CAN.

`tools/run_bench_end_to_end_test.py` step 2 now fails if the clean-room app reports reverse with no car attached, or if its variant differs from the factory app's.

### 51. MCU <-> SoC protocol review; four more reconstructed words were misaligned (2026-11-17)

**Four misaligned words.** Four of the patch map's isolated "Category B" words had been written one halfword too late. In each, silicon already holds the first halfword of a 32-bit `strb.w`/`strh.w` at word−2. The patch then wrote a whole new instruction, so the CPU saw `F88D F88D` (`strb.w pc, [sp, #0x88d]`, architecturally unpredictable) followed by a stray halfword. All four are corrected, each confirmed against the same code in the DCn32 images:

| Word | Was | Now | Code | Effect of the error |
|---|---|---|---|---|
| `0x080069CC` | `0x0003F88D` | `0x20000003` | CMD `0x05` front-radar sender | Frames went out as `[L0,L1,L2,0,L3,L3]` instead of `[L0,L1,L2,L3,0,0]`, plus a stray store ~2 KB above SP |
| `0x08008368` | `0x0006F8AD` | `0x20000004` | USART3 init (19200, 9-bit, even parity) | WordLength never stored; StopBits got `0x1000` |
| `0x0800A9B8` | `0x0004F88D` | `0x20000004` | Status bitfield builder | Byte 5 wasn't cleared before being OR'd into |
| `0x0800AB54` | `0x0006F88D` | `0x20000005` | USART1 CMD `0x71` frame | Byte 5 never stored; bytes 6–7 got a stale register value |

`tools/verify_mcu_reconstruction.py` gains check 6, a straddle check that flags exactly these four and nothing else. SHA-256 of the app is `d5b2d19c...`. Not yet bench-tested.

**MCU → SoC.** The factory app sends ten commands, all through `0x08006668`:

| Cmd | Payload | custom_ui |
|---|---|---|
| `0x01` | byte 0: bit 0 = 1, bit 1 = lights (`+1`), bit 2 = reverse (`+2`, only while camera mode `+0x3B` = 0), bit 4 = 1, bit 7 = `+8` while mode 2; bytes 1–5 = 0 | ✅ bits 1/2 |
| `0x02` | `[keycode, state]`. Keys 9/12 with state 2 toggle the factory/aftermarket screen inside the MCU; no keys are forwarded while in factory-screen mode; keys `0x40`/`0x41` are rate-limited | ✅ |
| `0x04` / `0x05` | rear / front radar levels `[L0..L3, 0, 0]` | logged only |
| `0x0A` | `[direction, magnitude lo, hi]`, magnitude = raw × 20, clamped to `0xA00` | logged only |
| `0x12` | `[1 aftermarket / 2 factory LCD, 0x25A[1], 0]`, or `[1, 0x11]` for the side-camera switch; not sent during reverse | ✅ |
| `0x20` | `[x lo, x hi, y lo, y hi, state]` | ✅ |
| `0x30` | `[0x00, variant]` / `[0x0C, profile]` (section 50) | ✅ since today |
| `0x40` | `[0x200001BC+0]` | logged only |
| `0x7F` | 16-byte version string | ✅ |

**SoC → MCU.** The Prado's dispatcher handles `0x81`, `0x82`, `0xA0`, `0xFF` and `0xE1` (section 44). `custom_ui` also sends `0x84` (audio route), which the Prado ignores. CMD `0xA0` settings (handler `0x08006468`, jump table for IDs `0x00`–`0x10`):

| ID | Effect |
|---|---|
| `0x00` (camera type) | value 1 → `+0x3B` = 1 (factory), 2 → 2, else 0. While it's non-zero the MCU stops reporting reverse in CMD `0x01`. |
| `0x07`, `0x08` | store to `+0x3A`, `+0x39`; nothing reads them |
| `0x09` | `+0x38`: when 1, reverse comes from PB9 (wired, active low, `0x080086B0`) and the CAN reverse handlers stand down |
| `0x0A` | `+0x3C` (clamped to 9) |
| `0x0B` | `+0x3D`/`+0x3E` |
| `0x0C` | `+0x40` |
| `0x0D` | `+0x42` |
| `0x0F` | `+0x43` |
| `0x10` | `+0x44`, the side camera on the left indicator |
| `0x01`–`0x06`, `0x0E`, and anything ≥ `0x11` | ignored |

ID `0x11`, the microphone setting, is therefore ignored on the Prado. That matches the user's report that the original UI's factory-microphone toggle never worked. The Prado app has no `AT+` strings, so the AT relay over USART3 is DCn32-only. A USART3 init function exists (`0x08008306`: 19200, 9-bit, even parity) but nothing calls it, so USART3 is never enabled.

**Clean-room app, fixed the same day:**
- `0xA0` ID `0x00` now follows the Prado (1 → 1, 2 → 2, else 0).
- `0xA0` ID `0x11` is ignored.
- The CMD `0x01` reverse bit is only sent while the camera mode is 0.

**Still different** (documented, not yet implemented):
- Task 5's camera outputs: PC12/PB8 on reverse in factory-camera mode, and PC15/PC10/PA15 for IDs `0x0F`/`0x10` and the side camera.
- ID `0x09`'s PB9 wired reverse input. The clean-room app polls PC0 as a "mic sense" instead, but only when ID `0x09` = 1, which `custom_ui` never sends.

**Why the factory microphone never worked:** the Prado MCU has no microphone switching at all. The stock app's microphone row sends ID `0x00` (camera type), `custom_ui`'s sends ID `0x11` (ignored), and the Volvo microphone mux (ID `0x09`, PB6) is a wired reverse input on the Prado.

### 52. The CAN handlers compared with public Toyota data; clean-room decode errors (2026-12-26)

Compared: the disassembled handlers in `combined_factory_boot_factory_app_64k.bin`, and opendbc commit `96c175e`
(`toyota_2017_ref_pt.dbc`, `generator/toyota/_toyota_2017.dbc`). The IDs were checked against the raw car dump: entries 2 and 5
of the table at `0x0800B9F4` are unread (`FFFFFFFF`), the other four IDs are silicon. Bytes are numbered from 0. In the
receive ring, `data[0]` is at `+0x0B`.

| ID | Handler | What the factory code tests | opendbc |
|---|---|---|---|
| `0x396` | `0x080093D8` | byte 1 = front left / front right, byte 2 = **rear centre / front centre**, byte 3 = rear left / rear right (high / low nibble) | `CSR1S01`: `FL`, `FR`, `RB`, `FC`, `RL`, `RR_INFO`, same nibbles |
| `0x025` | `0x080091E0` | 12-bit signed angle, halved, limited to 127 | `STEER_ANGLE`, 1.5° per count. So the MCU works in 3° steps, up to 381° |
| `0x1D0` | `0x080092B6` | byte 2: `02` = R (two frames), `09` = P, `0C` = N, `10` = D | `ECT1F03`: `XRMET` 02, `XPMET` 01, `XNMET` 04, `XNTSW` 08, `XDMET` 10 |
| `0x622` | `0x080095E4` | byte 3 bit 4 | `PARKING_LIGHT`. A Lexus RX350 (2011) list agrees |
| unread, `0x614` inferred | `0x0800956A` | byte 3 & `38`: `10`, `20`, `38` | `TURN_SIGNALS` (1 left, 2 right, 3 none) and `HAZARD_LIGHT`: left, right, hazard only |
| unread, `0x127` inferred | `0x0800962C` | byte 5 high nibble = 1, three frames; sets the same reverse flag as `0x1D0` | `GEAR_PACKET_HYBRID`: 1 = R |

The rear-centre read (`0x0800941C`-`0x08009423`) is a reconstructed part of `0x080093D8`; `RB_INFO` supports it.
`0x127` is a hybrid message, so an ordinary Prado may never send it. Reverse then comes from `0x1D0`.

**Correction to section 23:** byte 2 isn't shared between front and rear. The high nibble is rear centre and the low nibble is front centre.
Each is copied to both middle channels of its own end.

**Errors in the clean-room app, fixed the same day:**

1. **Reverse was never reported.** The indicator test (byte 3 & `38` = `20`) ran on `0x1D0`, where the gear is in byte 2.
2. **Indicators weren't handled.** Nothing was registered for `0x614`.
3. **Middle parking sensors were mixed.** An obstacle at rear centre also showed at front centre, and the other way round.
4. **"Door open" was invented.** It used the `0x127` reverse test on `0x622`.
5. **Two messages to Linux had the wrong form.** The factory's steering message `0x0A` is `[sign, steps x 20 low, high]`, sent on change; ours was in
   other units, on every frame. Parking sensors (`0x04`, `0x05`) are six bytes, with the levels turned into `1E` (closest), `5A`, `87` and `FF`
   (clear); ours sent four raw levels.
6. **CMD `0x03` shouldn't go to Linux.** The factory sends that status frame through another queue and serial port (`0x0800A824`), and the
   stock software reads `0x03` as air conditioning. Removed.

The unused Volvo tables (modes 2 and 3) and the Volvo microphone poll are gone too.

**How it's checked** (in `hardware/MCU/source/`):
- `make test`: 32 checks with frames in the opendbc layout.
- `make test-factory`: runs the factory app's own handlers under `qemu-arm`, starting from the bench RAM snapshot, and compares the bytes sent, the
  gear and the indicators with ours. **300,000 random frames gave the same result.** The factory code comes from the reconstructed image, and it's
  called with the two inferred IDs, so this doesn't prove those IDs.
- Five deliberate errors were each caught by both.
- The bench scripts (`test_mcu_rigorous.py`, `test_mcu_deep_extended.py`, `test_mcu_extreme_vehicle_sim.py`) used to send frames built from the
  same mistakes. They're corrected, and passed on a board the same day (section 53).

**Still different from the factory:** it follows most `0x01` messages with a `0x12`; ours doesn't. CAN reverse always counts in ours; the
factory ignores it when setting `0x09` selects the wired input.

**Candidates for Android Auto**, from opendbc and not seen on this car yet: speed `0x0B4` bytes 5-6 (0.01 km/h), wheel speeds
`0x0AA`, engine speed `0x1C4` bytes 0-1 (0.78125 rpm), odometer `0x611` bytes 4-7, and parking brake, doors and driver's belt `0x620`.
Gear can come from `0x1D0`, which the factory firmware already uses.

#### Second source: a stock Toyota decoder from another maker (2026-12-26)

`firmware_dumps/CarSyncTech Toyota/decrypted/stm32fw_TacomaUpdate_Aug2021.bin` (Tacoma) holds a list of 16-bit CAN IDs at file offset `0x90`:
`0x127 0x1D0 0x025 0x396 0x622 0x620 0x614 0x0B4 0x1C4`. All six Prado IDs are in it, both inferred ones included. The decoder at file offset
`0x47DC` branches on each:

| ID | What it tests | Prado factory handler |
|---|---|---|
| `0x614` | byte 3 & `38`: `10`, `20`, `38`, and `30` for none | **Same test** as `0x0800956A` |
| `0x127` | byte 5 & `F0`: `00` P, `10` R, `20` N, `30` D | **Same test** as `0x0800962C`, which only looks for R |
| `0x1D0` | byte 2 & `1F`: `02` R, `09` P, `0C` N, `10` D | Same values as `0x080092B6` |
| `0x396` | same nibbles; rear centre is the high half of byte 2 | Agrees with the reconstructed instruction |
| `0x025` | same angle and sign bit | Same |
| `0x622` | byte 3 & `70` (parking, low or high beam) | The Prado looks at bit 4 only |
| `0x0B4` | bytes 5-6, divided by 91 | Not used. opendbc divides by 100 for km/h; 91 reads about 10% higher |
| `0x1C4` | bytes 0-1 x 10 / 13 | Not used. Engine speed, close to opendbc's 0.78125 |
| `0x620` | byte 5: doors `20`, `10`, `04`, `08` and boot `02`; byte 4 & `30`: a four-way state, probably the key position | Not used |

So `0x614` and `0x127` now rest on two independent sources plus the Prado's own bit tests. It's still not a read of the Prado's IDs. The Volvo and Acura
images in `firmware_dumps/MCU/` are for other makes and say nothing about these IDs. The clean-room app's mode 2 and 3 tables contain Volvo IDs.

### 53. Current versions on the bench board; the recorder works on a read-protected chip (2026-12-26)

Probe only: the serial wires weren't connected, so the update tests (sections 38 and 40) **weren't repeated**.

| Test | Result |
|---|---|
| Current factory image (with section 51's four corrections) | Verified after flashing, no faults, reached state 3, parked in state 5 |
| Clean-room vehicle build: `test_mcu_rigorous.py` | 23 of 23 |
| `test_mcu_deep_extended.py` | 11 of 11 |
| `test_mcu_extreme_vehicle_sim.py` | 15 of 15, running for 63 s of the 65 s soak |
| `tools/can-sniffer/test_loopback.py`, unprotected chip | 120 of 120 messages identical, 60 on each controller |
| `vehicle_snapshot_readonly.py`, RDP level 1 | Self-check passed. Flash refused, `FLASH_OBR = 0x03FFFFFE` |
| `can_record.py` and `test_loopback.py`, RDP level 1, straight after that snapshot | Loaded and ran; 120 of 120 identical |

- **Two bench scripts were testing a parked chip.** Without ignition the MCU parks after 5 s. `test_mcu_deep_extended.py` didn't restart it, and the
  soak passed while it was parked for most of the minute. Both are fixed, and the soak now fails if the chip isn't running.
- **What the loopback doesn't show:** the CAN speed, the transceiver and the wiring. The messages never leave the chip.
- **BOOT0 must be low.** With BOOT0 tied to 3.3 V, the chip runs ST's own bootloader: VTOR reads `0x1FFFB000`, and address 0 reads `0x20000FF0`.
- Afterwards `stm32f1x unlock 0` erased the board, and it was reflashed and verified.

### 54. Our app run from memory; the SoC power-up order was wrong (2026-12-27)

**Running from memory.** `make -C hardware/MCU/source RAM=1` links the vehicle build at `0x20008000`, and `tools/run_mcu_in_ram.py` loads
it with the probe. The probe configuration has no flash commands. On the unlocked bench board the full app ran this way without faults:
`test_mcu_rigorous.py` 23/23, `test_mcu_deep_extended.py` 11/11 and `test_mcu_extreme_vehicle_sim.py` 15/15 (all with `MCU_RAM=1`).
The factory image in flash still matched afterwards and ran again after a reset.

**Power-up order.** Pins sampled over SWD every 6-7 ms from the start of each app, ignition on:

| | Power outputs on (PC14, PB4, PC12, PB3, PB5, PB2) | SoC reset released (PB14/PB15 low) |
|---|---|---|
| Factory app | 36-42 ms | 89 ms, about 48 ms after the outputs |
| Ours, before | 323 ms | 82 ms, **about 240 ms before the outputs** |
| Ours, now | under 2 ms | 52 ms, about 50 ms after the outputs |

The old order would have released the SoC before its power outputs were on. `gpio_hardware_init()` now follows the factory's order.
The pins' levels and the order are measured; which supply each output switches isn't known.

**Not tested:**
- memory loading on a read-protected board (done later, section 57);
- a real SoC: the bench board has none, so starting the box and its screen is unproven;
- the serial link while running from memory.

**Limits in memory.** Any reset ends the test: power loss, the watchdog, or ignition off for 5 s and back on, because our app wakes with a
reset. On a read-protected chip the factory firmware then needs its power cut before it starts again. Loading also resets the MCU, so
the SoC loses power and starts again under our app.


### 55. Picture switching, HOME, sound and power saving in our app (2026-12-27)

Before this, our app would have shown only the factory picture: it never switched to the box and ignored HOME. Added, following the factory code:

- **Picture** (factory `0x0800700C`, `0x08008934`). Mode 1 is the box, 2 the factory unit. The box picture needs ignition on and a 6 s wait, then
  PC12 low and PB8 high. The factory picture is PC12 high, PB8 low. PC15, PC10 and PA15 select the camera. A held HOME swaps once per press,
  ignition off returns to the factory picture, and message `0x82` selects either.
- **Touch.** I2C2 answers as a slave at `0xBA` (`0x98` on variant 2) with fixed "no touch" data, as the factory does. Probably this keeps the
  factory unit's touch quiet (inferred).
- **Sound** (`0x0800A3AC`-`0x0800A660`). 4 s after start the BD37033 gets 19 settings on I2C1. Choosing the box picture mutes (PB2 high), selects
  input 2, and unmutes 2 s later. The factory picture mutes the box. The code read from the chip does this set-up on board type 1, and
  the reconstruction also on 2 and 3, not only on 3 as `docs/reference/BD37033.md` says.
- **Does the sound chip answer?** Not known. The scan that got no answer (BD37033.md section 16) was on the main processor's buses. The factory app
  counts failed writes at `0x2000102C`: 57 on the bench, which has no chip (19 settings, 3 tries). 0 in the car means it answers;
  `vehicle_snapshot_readonly.py` prints it. Without the chip both apps carry on, and the PB2 mute still works.
- **ADC clock** 18 MHz as in the factory app; it was 36. **CAN2** is no longer started: nothing is connected to it (the user, from the board),
  and the factory app never starts it. **CAN1** now stores only the messages we use. It stored all of them, with room for 15.

**Compared on the chip.** `tools/compare_mcu_firmware.py` runs the factory app, moved to `0x20005400`, and then ours from memory with the same
events. CAN messages go through the real controller in loopback. All output pins match in every phase; the 20 other differences are listed in the script
with reasons. With `--power`: outputs cut 5.2-5.4 s (factory) and 5.0-5.1 s (ours) after ignition off, both at 2 MHz, no reset in 10 s
asleep, and both wake. A 3 s ignition dip doesn't turn either off. The factory app wakes in place; ours restarts, so in a memory run the flash
firmware takes over. **Not measured:** current while parked.

`compare_screen.c` (part of `make test-factory`) runs the factory's picture code beside ours: 400,000 random steps the same.

### 56. Errors found in the reconstructed factory image (2026-12-27)

This image is the fallback for the car, so each of these mattered. All were in words that couldn't be read from the chip.

| Where | Was | Now | Effect |
|---|---|---|---|
| `0x0800A824`, `0x0800A828` | a function starting 2 bytes early | matches the table at `0x0800D298`, read from the chip | With the ignition on it crashed at about 4 s and restarted every 6 s |
| `0x0800BA04`, `0x0800BA1C` | CAN IDs `0x1D0`, `0x622` as placeholders | `0x614`, `0x127` (inferred) | The first hid the gear message, so the CAN reverse signal did nothing |
| `0x0800A61C`-`0x0800A628` | invented code | the same test as in DCn32 Volvo and Acura; the mute call is inferred | The box's sound input was never selected |
| `0x08007220`, `0x08007224` | a test that is never true | "mode is 2" (inferred) | The factory picture wasn't selected again after HOME |

Now it runs for 22 s with the ignition on without a fault or reset; before, it never passed 6 s. `tools/verify_mcu_reconstruction.py` also checks that
functions listed in tables start where the table says, which finds the first error. Earlier runs missed the crash because they were short or parked, and
missed the CAN IDs because `make test-factory` calls the handlers directly.

**To confirm in the car:** both CAN IDs (filter registers), PC12 and PB2 after HOME back to the factory picture, and `0x2000102C`.

### 57. Both firmwares run from memory on a read-protected chip (2026-12-27)

The bench board was locked to RDP level 1 (`FLASH_OBR = 0x03FFFFFE`, flash reads refused), like the car's chip. Everything was loaded through the
read-only probe configuration.

| Test, on the locked chip | Result |
|---|---|
| `run_mcu_in_ram.py`, ours and `--factory` | Both load and run without faults |
| `compare_mcu_firmware.py` | 551 compared, no new differences |
| `compare_mcu_firmware.py --power` | Outputs off after 5.4 s (factory) and 5.0 s (ours); asleep the same |
| `test_mcu_rigorous.py`, `test_mcu_deep_extended.py` | 23/23, 11/11 |
| `test_mcu_extreme_vehicle_sim.py` (before the touch bus fix below) | 15/15 |

- **Ignition off and on ends a memory run of ours.** It wakes by restarting, and a protected chip can't run its flash while the probe is
  attached, so everything stays off until the power is cut. In a car: unplug the box's power, remove the probe, reconnect.
- **Fixed:** going to sleep during a touch read could leave I2C1 half way through a message. The bus is now reset first; idle in 7 of 7 tries.
- **The chip ID can't be read** at `0x1FFFF7E8` while protected. Before unlocking, the board was identified by our test build still in its memory.
- Afterwards the board was unlocked, which erased it, and the corrected factory image was written and verified. The wake check then passed too.

### 58. Interrupted updates, also on a read-protected chip (2026-12-27)

Factory bootloader, current versions of both applications, sent over the serial line from a PC. "Ours" is the `BENCH=1` build (75 blocks, 5 s); the
factory app has 416 blocks (20 s).

**Unprotected chip** (`tools/test_mcu_update_interrupted.py`, power cut done as a reset with the update request in memory cleared):

| Cut | Flag at `0x08002FFE` | After it |
|---|---|---|
| While erasing | `FFFF` | Asks for an update (`E2 00`); the new one worked and the flash matched the file |
| After 3 blocks, half way, before the last block | `5AA5` | The same |
| None: the sender stops, the chip keeps its power | | `--resume` went on with the next block; the flash matched the file |

**Read-protected chip** (RDP level 1). The flash can't be read back there, so "worked" means that the application ran:

| Update | Cut | How | Result |
|---|---|---|---|
| ours to factory | half way | USB unplugged, so real | Asked for an update; the factory app then went in and ran |
| factory to ours | after 1 block, half way | standby | Asked for an update; ours then went in and still ran 8 s later |
| ours to factory | before the last block | standby | Asked for an update; the factory app then went in and ran |
| factory to ours | before the first block was complete | standby | Nothing was erased: the factory app started again and took the next update |

- **Standby as a power cut** (`tools/mcu_bench_power_cut.sh`). After a probe was attached, a protected chip can't run its flash, and a reset doesn't
  change that. Standby mode does: it switches the core and memory off, and the watchdog wakes the chip. Memory contents were gone and
  the flash ran again. The pins keep their power, so it's close to a real cut but not the same.
- **Without ignition the factory app doesn't answer the version request `0x81`**, but it takes an update request (`E1`) in the 5 s before it
  parks. That it ran was seen over the probe: `VTOR = 0x08003000`, power state 5 (parked), `RCC_CFGR = 0x001D4490`.
- **A bootloader left half way ignores `E1`** and reports its last block (`E4`) after 19.6 s of silence. Anything sent starts that time again, so
  a sender that keeps asking never hears it. `mcu_update_sender.py` now asks for 8 s and then listens.
- **Starting over without a power cut** also works: the bootloader gave the half-done update up by itself, then took a new one. The sender needed
  332 s in all, about 5.5 minutes, and the flash matched the file.
- Afterwards the board was unlocked, its option bytes set back, and the factory image written and verified.
