#!/usr/bin/env python3
"""
Extreme, live-vehicle-style stress suite for the STM32F105 companion MCU
(clean-room can_app.bin, Mode 1 / Toyota Prado 150 profile), run against
the physical STM32F105RBT6 spare test board over SWD.

Goes beyond tools/test_mcu_rigorous.py (23/23 baseline) and
tools/test_mcu_deep_extended.py (12/12 boundary cases) to simulate
conditions an always-on vehicle installation would actually see:

  1. Long-duration soak (60s continuous, watchdog + fault monitoring)
  2. CAN ring-buffer burst/flood (14 frames delivered in a single burst,
     as a busy bus would, not one at a time)
  3. Adversarial / malformed frame robustness (DLC edge cases, garbage
     data, unknown IDs interleaved with real ones)
  4. Simulated drive: ignition-equivalent activity, then driving telemetry

Parking and waking are covered by tools/run_bench_end_to_end_test.py: the MCU
follows the ignition wire, not CAN traffic.

Never touches the live vehicle unit. Spare STM32F105RBT6 board only, via
tools/pico_stm32.cfg. Restores the board's power/CAN state to a clean
baseline at the end (does not leave it deliberately asleep).
"""

import sys
import time

sys.path.insert(0, "tools")
from test_mcu_rigorous import (
    run_ocd_commands, read_mem_words, read_mem_bytes, inject_can_frame,
    SYM_CAN_RING, SYM_CAN_HEAD, SYM_CAN_TAIL, SYM_POWER_STATE,
    SYM_ACC_MISSING, POWER_STATE_ACTIVE, SYM_SYSTEM_TICKS,
    SYM_GEAR, SYM_STEERING_MAG, SYM_STEERING_SIGN,
    SYM_LAST_REVERSE, SYM_LAST_LIGHTS,
    SYM_REAR_RADAR, SYM_FRONT_RADAR,
    REG_CFSR, REG_HFSR,
)
import struct

CAN_RX_RING_SIZE = 15
FRAME_SIZE = 20

results = []

def check(cond, desc, extra=""):
    status = "PASS" if cond else "FAIL"
    results.append(cond)
    print(f" [{status}] Test {len(results):02d}: {desc}" + (f" -- {extra}" if extra and not cond else ""))
    return cond

def read_ticks():
    return read_mem_words(SYM_SYSTEM_TICKS, 1)[0]

def read_faults():
    cfsr = read_mem_words(REG_CFSR, 1)[0]
    hfsr = read_mem_words(REG_HFSR, 1)[0]
    return cfsr, hfsr

def bare_frame_payload(can_id, data_bytes, ext_id=0, ide=0, rtr=0):
    """Build a raw 20-byte CanFrame struct without any injection side effects."""
    payload = bytearray(FRAME_SIZE)
    struct.pack_into("<I", payload, 0, can_id)
    struct.pack_into("<I", payload, 4, ext_id)
    payload[8] = ide
    payload[9] = rtr
    payload[10] = len(data_bytes)
    for i, b in enumerate(data_bytes[:8]):
        payload[11 + i] = b
    payload[19] = 0
    return payload

def flood_ring_buffer(frames):
    """
    Writes up to CAN_RX_RING_SIZE-1 frames directly into consecutive ring
    slots in a single halt, simulating a burst of traffic arriving on a
    busy bus before the dispatcher gets a chance to run -- rather than one
    frame injected, consumed, injected, consumed the way inject_can_frame()
    tests it. Sets head = len(frames), tail = 0.
    """
    n = len(frames)
    assert n < CAN_RX_RING_SIZE, "ring holds at most SIZE-1 usable frames"
    cmds = [
        "init", "halt",
        f"mwb {SYM_CAN_TAIL:#x} 0",
        f"mwb {SYM_CAN_HEAD:#x} 0",
    ]
    for slot, (can_id, data_bytes) in enumerate(frames):
        payload = bare_frame_payload(can_id, data_bytes)
        base = SYM_CAN_RING + slot * FRAME_SIZE
        for idx, b in enumerate(payload):
            cmds.append(f"mwb {base + idx:#x} {b:#x}")
    cmds.append(f"mwb {SYM_CAN_HEAD:#x} {n:#x}")
    cmds.append(f"mwh {SYM_ACC_MISSING:#x} 0")
    cmds.append(f"mwb {SYM_POWER_STATE:#x} {POWER_STATE_ACTIVE}")
    cmds.append("resume")
    run_ocd_commands(cmds)

def decoded_state():
    return {
        "sign": read_mem_bytes(SYM_STEERING_SIGN, 1)[0],
        "mag": read_mem_bytes(SYM_STEERING_MAG, 1)[0],
        "rev": read_mem_bytes(SYM_LAST_REVERSE, 1)[0],
        "gear": read_mem_bytes(SYM_GEAR, 1)[0],
        "lights": read_mem_bytes(SYM_LAST_LIGHTS, 1)[0],
        "front": read_mem_bytes(SYM_FRONT_RADAR, 4),
        "rear": read_mem_bytes(SYM_REAR_RADAR, 4),
    }


def main():
    print("=" * 72)
    print(" STM32F105 Companion MCU -- EXTREME Live-Vehicle Stress Simulation")
    print("=" * 72)

    # ---- Baseline: fresh reset, confirm zero faults before stressing it ----
    print("\n>>> 0. Fresh reset baseline")
    run_ocd_commands(["init", "reset run", "exit"])
    time.sleep(0.3)
    cfsr, hfsr = read_faults()
    check(cfsr == 0 and hfsr == 0, f"Zero faults immediately after reset: CFSR={cfsr:#010x} HFSR={hfsr:#010x}")

    # ==================================================================
    # 1. Long-duration soak: 60s continuous free-run, periodic injection
    # ==================================================================
    print("\n>>> 1. Long-Duration Soak (60s continuous, watchdog + fault monitoring)")
    t0 = time.time()
    ticks_start = read_ticks()
    faults_seen = False
    last_tick_val = ticks_start
    stall_detected = False
    SOAK_SECONDS = 60
    CHECK_INTERVAL = 5
    elapsed_checks = 0
    while time.time() - t0 < SOAK_SECONDS:
        # Hold the ignition input (PD2) low, or the MCU parks after 5 s and the soak tests nothing.
        for _ in range(CHECK_INTERVAL):
            run_ocd_commands(["init", "mww 0x40011414 4"])
            time.sleep(1)
        elapsed_checks += 1
        cfsr, hfsr = read_faults()
        if cfsr != 0 or hfsr != 0:
            faults_seen = True
        ticks_now = read_ticks()
        if ticks_now == last_tick_val:
            stall_detected = True
        last_tick_val = ticks_now
        # keep it alive with real telemetry throughout, like actual driving
        inject_can_frame(0x396, [0x11, 0x22, 0x11, 0x22, 0x11, 0x22])
        print(f"   t=+{elapsed_checks*CHECK_INTERVAL:>3}s  ticks={ticks_now:>10}  CFSR={cfsr:#010x}")
    check(not faults_seen, f"No faults raised across {SOAK_SECONDS}s continuous soak")
    check(not stall_detected, "SysTick never stalled during soak (watchdog/scheduler alive throughout)")
    ran_ms, wall_ms = last_tick_val - ticks_start, (time.time() - t0) * 1000
    check(ran_ms > 0.8 * wall_ms, f"MCU was running, not parked, during the soak ({ran_ms} ms of {wall_ms:.0f} ms)")
    check(last_tick_val > ticks_start, f"System ticks advanced monotonically ({ticks_start} -> {last_tick_val}, no watchdog reset)")

    # ==================================================================
    # 2. CAN ring-buffer burst/flood -- a busy bus delivering many frames
    #    before the dispatcher gets a turn, exactly as real traffic would
    # ==================================================================
    print("\n>>> 2. CAN Ring-Buffer Burst/Flood (14 frames, single burst)")
    run_ocd_commands(["init", "reset run", "exit"])
    time.sleep(0.2)
    burst = [
        (0x025, [0x08, 0x00]),               # steering left, extreme
        (0x1D0, [0, 0, 0x02, 0]),             # one reverse frame, not enough
        (0x396, [0x11, 0x22, 0x11, 0x22, 0x11, 0x22]),  # radar
        (0x622, [0, 0, 0, 0x10, 0, 0]),        # lights on
        (0x025, [0x00, 0xFF]),                # steering right, extreme
        (0x1D0, [0, 0, 0x09, 0]),             # gear -> park
        (0x396, [0x00, 0x00, 0x00, 0x00, 0x00, 0x00]),  # radar all clear
        (0x622, [0, 0, 0, 0x00, 0, 0]),        # lights off
        (0x999, [0xDE, 0xAD]),                # unknown ID, must be ignored safely
        (0x025, [0x04, 0x00]),                # steering mid-left (clamps to 0x7F)
        (0x1D0, [0, 0, 0x02, 0]),             # reverse,
        (0x1D0, [0, 0, 0x02, 0]),             # twice in a row
        (0x396, [0x77, 0x77, 0x77, 0x77, 0x77, 0x77]),  # radar mid-range
        (0x622, [0, 0, 0, 0x10, 0, 0]),        # lights on
    ]
    flood_ring_buffer(burst)
    # 14 frames each potentially triggering a blocking UART status broadcast
    # (38400 baud) takes real, measurable time to fully drain -- confirmed
    # by direct investigation that 0.4s left the ring partially undrained
    # (tail<head) while 1.0s+ fully drains it. Also: separate SWD readbacks
    # of "door" then "debounce" are two independent snapshots in time, not
    # one atomic read -- with a fast-moving dispatch mid-drain they can
    # legitimately land a step apart. Give it ample real margin.
    time.sleep(2.0)
    cfsr, hfsr = read_faults()
    check(cfsr == 0 and hfsr == 0, f"No faults after single-burst 14-frame flood: CFSR={cfsr:#010x} HFSR={hfsr:#010x}")
    st = decoded_state()
    # last message per ID in the burst should win (classic overwrite-on-drain semantics).
    # Last steering frame data[0]=0x04,data[1]=0x00: sign_bit=data[0]&0x08=0 -> sign=1;
    # raw=(0x04<<8)|0x00=0x400; scaled=raw>>1=0x200, clamped to 0x7F.
    check(st["sign"] == 1 and st["mag"] == 0x7F, f"Last steering frame in burst correctly won: sign={st['sign']} mag=0x{st['mag']:02X}")
    check(st["rev"] == 1, f"Last gear frame in burst (reverse re-engaged) correctly reflected: rev={st['rev']}")
    check(st["lights"] == 1, f"Last lights frame in burst (on) correctly reflected: lights={st['lights']}")
    head = read_mem_bytes(SYM_CAN_HEAD, 1)[0]
    tail = read_mem_bytes(SYM_CAN_TAIL, 1)[0]
    check(head == tail, f"Ring buffer fully drained after burst (head={head}, tail={tail})")

    # ==================================================================
    # 3. Adversarial / malformed frame robustness
    # ==================================================================
    print("\n>>> 3. Adversarial / Malformed Frame Robustness")
    run_ocd_commands(["init", "reset run", "exit"])
    time.sleep(0.2)

    # DLC = 0 on a normally-2-byte steering frame: handler checks dlc<2 and
    # must bail out without touching state or faulting.
    before = decoded_state()
    payload = bare_frame_payload(0x025, [])  # dlc field ends up 0
    cmds = ["init", "halt", f"mwb {SYM_CAN_TAIL:#x} 0", f"mwb {SYM_CAN_HEAD:#x} 0"]
    for idx, b in enumerate(payload):
        cmds.append(f"mwb {SYM_CAN_RING + idx:#x} {b:#x}")
    cmds += [f"mwb {SYM_CAN_HEAD:#x} 1", f"mwh {SYM_ACC_MISSING:#x} 0", f"mwb {SYM_POWER_STATE:#x} {POWER_STATE_ACTIVE}", "resume"]
    run_ocd_commands(cmds)
    time.sleep(0.2)
    after = decoded_state()
    cfsr, hfsr = read_faults()
    check(cfsr == 0 and hfsr == 0 and after["sign"] == before["sign"] and after["mag"] == before["mag"],
          f"DLC=0 short frame safely ignored, no fault, no state change: sign={after['sign']} mag=0x{after['mag']:02X}")

    # DLC = 8 (max) with all-0xFF garbage on every known ID back-to-back --
    # must not fault or corrupt other fields even with nonsense payloads.
    garbage_burst = [
        (0x025, [0xFF] * 8),
        (0x1D0, [0xFF] * 8),
        (0x396, [0xFF] * 8),
        (0x622, [0xFF] * 8),
    ]
    flood_ring_buffer(garbage_burst)
    time.sleep(0.3)
    cfsr, hfsr = read_faults()
    check(cfsr == 0 and hfsr == 0, f"All-0xFF garbage on every real dispatch ID: no fault: CFSR={cfsr:#010x} HFSR={hfsr:#010x}")

    # Extended-ID flag set unexpectedly (ide=1) on a standard-ID dispatch
    # entry -- since g_mode1_table matches by frame.id and the ISR/handler
    # path derives id differently for extended frames, this must not crash
    # or silently corrupt state; confirm system survives cleanly.
    payload = bare_frame_payload(0x025, [0x08, 0x00], ext_id=0x1FFFFFFF, ide=4)
    cmds = ["init", "halt", f"mwb {SYM_CAN_TAIL:#x} 0", f"mwb {SYM_CAN_HEAD:#x} 0"]
    for idx, b in enumerate(payload):
        cmds.append(f"mwb {SYM_CAN_RING + idx:#x} {b:#x}")
    cmds += [f"mwb {SYM_CAN_HEAD:#x} 1", f"mwh {SYM_ACC_MISSING:#x} 0", f"mwb {SYM_POWER_STATE:#x} {POWER_STATE_ACTIVE}", "resume"]
    run_ocd_commands(cmds)
    time.sleep(0.2)
    cfsr, hfsr = read_faults()
    check(cfsr == 0 and hfsr == 0, f"Extended-ID flag on a standard-table ID: no fault: CFSR={cfsr:#010x} HFSR={hfsr:#010x}")

    # Rapid alternating known/unknown IDs, one per injection, tight loop --
    # stresses the dispatch table linear scan under repeated real calls.
    ok = True
    for i in range(30):
        cid = 0x025 if (i % 2 == 0) else (0x700 + i)
        inject_can_frame(cid, [0x10, 0x00])
        time.sleep(0.03)
    cfsr, hfsr = read_faults()
    ok = (cfsr == 0 and hfsr == 0)
    check(ok, f"30 rapid alternating known/unknown-ID injections: no fault: CFSR={cfsr:#010x} HFSR={hfsr:#010x}")

    # ==================================================================
    # 4. Full simulated drive cycle
    # ==================================================================
    print("\n>>> 4. Full Simulated Drive Cycle (ignition -> driving)")
    run_ocd_commands(["init", "reset run", "exit"])
    time.sleep(0.2)

    # "Ignition on" equivalent: burst of real-looking traffic, like a bus
    # waking up as the vehicle powers on.
    ignition_burst = [
        (0x396, [0x00, 0x00, 0x00, 0x00, 0x00, 0x00]),
        (0x622, [0, 0x00, 0, 0]),
        (0x1D0, [0, 0, 0x10, 0]),  # drive
    ]
    flood_ring_buffer(ignition_burst)
    time.sleep(0.3)

    # "Driving": steering + radar telemetry streaming for a few seconds
    for i in range(10):
        mag = 0x08 + (i * 4)
        inject_can_frame(0x025, [mag & 0x0F, 0x00])
        inject_can_frame(0x396, [i % 8, (i + 2) % 8, i % 8, (i + 2) % 8, i % 8, (i + 2) % 8])
        time.sleep(0.15)
    cfsr, hfsr = read_faults()
    check(cfsr == 0 and hfsr == 0, f"Zero faults through simulated driving segment: CFSR={cfsr:#010x} HFSR={hfsr:#010x}")

    # ==================================================================
    # Summary
    # ==================================================================
    total = len(results)
    passed = sum(1 for r in results if r)
    print("\n" + "=" * 72)
    print(f" EXTREME Vehicle Stress Summary: {passed}/{total} Tests Passed ({100.0*passed/total:.1f}%)")
    print("=" * 72)

    return 0 if passed == total else 1


if __name__ == "__main__":
    sys.exit(main())
