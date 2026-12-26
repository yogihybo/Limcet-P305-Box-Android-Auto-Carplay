#!/usr/bin/env python3
"""
Rigorous Hardware-In-The-Loop (HIL) Test Suite for STM32F105 Companion MCU Firmware
Communicates directly with the live STM32F105RBT6 test board via OpenOCD SWD.
"""

import os
import sys
import time
import subprocess
import struct
import shutil
import re

CFG_FILE = "tools/pico_stm32.cfg"
# MCU_RAM=1 tests the `make RAM=1` build, running from the chip's memory instead of flash.
IN_RAM = os.environ.get("MCU_RAM") == "1"
ELF_FILE = f"hardware/MCU/source/{'build_ram' if IN_RAM else 'build'}/can_app.elf"

# ----------------------------------------------------------------------------
# Symbol resolution: every SRAM address below is derived from the CURRENTLY
# BUILT ELF (via `nm -S`), not hardcoded. Hardcoded addresses have broken
# repeatedly this project (three separate times in one session: a wrong
# manual guess, a two-byte confusion between adjacent .bss variables, and
# every single one shifting after any unrelated source edit added/removed a
# global -- .bss/.data layout is purely sequential, so ANY change anywhere
# in the firmware source can silently invalidate every hardcoded address in
# this file). Resolving from the real build eliminates that whole class of
# bug. Stops if a symbol can't be found: a wrong address tests nothing.
_NEEDED_SYMBOLS = [
    "g_active_mode", "g_rear_radar", "g_front_radar", "g_vehicle_status_byte",
    "s_power_state", "g_system_ticks_ms", "g_can_rx_ring", "g_vehicle_gear",
    "g_vehicle_indicators", "g_steering_mag", "g_steering_sign",
    "g_last_lights_state", "g_last_reverse_state", "s_acc_missing_timer_ms",
]

def _find_nm():
    for name in ("arm-none-eabi-nm", "arm-linux-gnueabihf-nm", "nm"):
        p = shutil.which(name)
        if p:
            return p
    return None

def _resolve_symbols():
    """{name: (address, size)} from `nm -S` on the current ELF build."""
    nm = _find_nm()
    out = subprocess.run([nm, "-S", ELF_FILE], capture_output=True, text=True).stdout if nm else ""
    syms = {}
    for line in out.splitlines():
        m = re.match(r"^([0-9a-fA-F]{8})\s+([0-9a-fA-F]{8})\s+\S\s+(\S+)$", line.strip())
        if m:
            syms[m.group(3)] = (int(m.group(1), 16), int(m.group(2), 16))
    missing = [k for k in _NEEDED_SYMBOLS if k not in syms]
    if missing:
        sys.exit(f"Not found in {ELF_FILE}: {', '.join(missing)}.\n"
                 "Run `make` in hardware/MCU/source first.")
    return syms

_SYMS = _resolve_symbols()

def _addr(name):
    return _SYMS[name][0]

def _size(name):
    return _SYMS[name][1]

def run_ocd_commands(cmds):
    """Executes a batch of OpenOCD commands and returns the stdout."""
    cmd_args = ["openocd", "-f", CFG_FILE]
    for c in cmds:
        cmd_args.extend(["-c", c])
    cmd_args.extend(["-c", "exit"])
    res = subprocess.run(cmd_args, capture_output=True, text=True)
    output = res.stdout + "\n" + res.stderr
    if res.returncode != 0:
        raise RuntimeError(f"OpenOCD failed (code {res.returncode}):\n{output}")
    return output

def restart_mcu():
    if IN_RAM:
        subprocess.run([sys.executable, "tools/run_mcu_in_ram.py"], check=True, stdout=subprocess.DEVNULL)
    else:
        run_ocd_commands(["init", "reset run"])

def read_mem_words(addr, count):
    """Reads 32-bit words from target memory."""
    out = run_ocd_commands(["init", "halt", f"mdw 0x{addr:08X} {count}", "resume"])
    words = []
    prefix = f"0x{addr:08x}:"
    for line in out.splitlines():
        line_s = line.strip().lower()
        if line_s.startswith(prefix):
            parts = line_s[len(prefix):].strip().split()
            for p in parts:
                words.append(int(p, 16))
    return words

def read_mem_bytes(addr, count):
    """Reads bytes from target memory."""
    out = run_ocd_commands(["init", "halt", f"mdb 0x{addr:08X} {count}", "resume"])
    bytes_out = []
    prefix = f"0x{addr:08x}:"
    for line in out.splitlines():
        line_s = line.strip().lower()
        if line_s.startswith(prefix):
            parts = line_s[len(prefix):].strip().split()
            for p in parts:
                bytes_out.append(int(p, 16))
    return bytes_out

# Memory Map Constants -- resolved from the current build via nm (see
# _resolve_symbols() above), not hardcoded. g_can_rx_ring's head/tail
# fields are struct members (not standalone symbols), computed as an
# offset from the struct's own real, resolved base address: CanRingBuffer
# = CanFrame frames[15] (20 bytes each = 300 = 0x12C) + head(1) + tail(1),
# per can_driver.h -- offsets 0x12C/0x12D are struct layout, not a
# separately-fragile address.
SYM_ACTIVE_MODE      = _addr("g_active_mode")
SYM_REAR_RADAR       = _addr("g_rear_radar")       # 4 bytes [RL, RML, RMR, RR]
SYM_FRONT_RADAR      = _addr("g_front_radar")      # 4 bytes [FL, FML, FMR, FR]
SYM_VEHICLE_STATUS   = _addr("g_vehicle_status_byte")  # 1 byte
SYM_POWER_STATE      = _addr("s_power_state")      # power_state_t; size is
                                                    # TOOLCHAIN-DEPENDENT (an
                                                    # enum with only 6 values
                                                    # may be sized 1 or 4
                                                    # bytes depending on the
                                                    # compiler) -- always
                                                    # read/write this one via
                                                    # the byte-sized helpers
                                                    # (read_mem_bytes/mwb),
                                                    # never mdw/mww, to stay
                                                    # correct either way.
SYM_SYSTEM_TICKS     = _addr("g_system_ticks_ms")  # 4 bytes uint32
SYM_CAN_RING         = _addr("g_can_rx_ring")      # CanRingBuffer
SYM_CAN_HEAD         = SYM_CAN_RING + 0x12C        # uint8_t (struct offset)
SYM_CAN_TAIL         = SYM_CAN_RING + 0x12D        # uint8_t (struct offset)
SYM_GEAR             = _addr("g_vehicle_gear")     # uint8_t, VEHICLE_GEAR_*
SYM_INDICATORS       = _addr("g_vehicle_indicators")  # uint8_t, VEHICLE_INDICATOR_*
SYM_STEERING_MAG     = _addr("g_steering_mag")     # uint8_t
SYM_STEERING_SIGN    = _addr("g_steering_sign")    # uint8_t
SYM_LAST_REVERSE     = _addr("g_last_reverse_state")  # uint8_t
SYM_LAST_LIGHTS      = _addr("g_last_lights_state")   # uint8_t
SYM_ACC_MISSING      = _addr("s_acc_missing_timer_ms")  # uint16_t, parks the MCU at 5000
POWER_STATE_ACTIVE   = 3                              # power_manager.h

# Hardware Peripherals
REG_CFSR             = 0xE000ED28
REG_HFSR             = 0xE000ED2C
REG_RCC_CR           = 0x40021000
REG_RCC_CFGR         = 0x40021004
REG_AFIO_MAPR        = 0x40010004
REG_CAN1_MSR         = 0x40006404
REG_CAN1_BTR         = 0x4000641C
REG_CAN1_IER         = 0x40006414
REG_CAN2_MSR         = 0x40006804
REG_CAN2_BTR         = 0x4000681C
REG_CAN2_IER         = 0x40006814
REG_CAN_FA1R         = 0x4000661C  # Filter Active Reg

def inject_can_frame(can_id, data_bytes):
    """
    Injects a CAN frame directly into the MCU's CAN RX ring buffer in SRAM,
    advancing the head pointer so the cooperative dispatcher (Task 1) will consume it.
    Also restarts the no-ignition countdown, so the MCU doesn't park mid-test.
    """
    slot_addr = SYM_CAN_RING
    payload = bytearray(20)
    struct.pack_into("<I", payload, 0, can_id)
    struct.pack_into("<I", payload, 4, 0)
    payload[8] = 0   # standard ID
    payload[9] = 0   # data frame
    payload[10] = len(data_bytes)
    for i, b in enumerate(data_bytes[:8]):
        payload[11 + i] = b
    payload[19] = 0

    cmds = [
        "init",
        "halt",
        f"mwb {SYM_CAN_TAIL:#x} 0",
        f"mwb {SYM_CAN_HEAD:#x} 0",
    ]
    for idx, byte in enumerate(payload):
        cmds.append(f"mwb {slot_addr + idx:#x} {byte:#x}")
    cmds.append(f"mwb {SYM_CAN_HEAD:#x} 1")
    cmds.append(f"mwb {SYM_POWER_STATE:#x} {POWER_STATE_ACTIVE}")  # byte write -- see SYM_POWER_STATE's own comment
    cmds.append(f"mwh {SYM_ACC_MISSING:#x} 0")
    cmds.append("resume")
    run_ocd_commands(cmds)

def main():
    print("=" * 70)
    print(" STM32F105 Companion MCU — Comprehensive HIL Hardware Test Suite")
    print("=" * 70)
    
    passed = 0
    total = 0

    def assert_test(cond, desc, details=""):
        nonlocal passed, total
        total += 1
        if cond:
            passed += 1
            print(f" [PASS] Test {total:02d}: {desc}")
        else:
            print(f" [FAIL] Test {total:02d}: {desc} -- {details}")

    # Boot the MCU cleanly into application
    restart_mcu()
    time.sleep(0.15)

    # TEST 1: Core Health, Exception Flags, and Fault Registers
    print("\n>>> 1. Core Health & System Fault Registers")
    words = read_mem_words(REG_CFSR, 2)
    cfsr = words[0] if words else 0xFFFFFFFF
    hfsr = words[1] if len(words) > 1 else 0xFFFFFFFF
    assert_test(cfsr == 0, "CFSR Fault Register is Zero", f"CFSR = 0x{cfsr:08X}")
    assert_test(hfsr == 0, "HFSR HardFault Register is Zero", f"HFSR = 0x{hfsr:08X}")

    # TEST 2: Clock Tree & PLL Stability
    print("\n>>> 2. Clock Tree & PLL Lock")
    rcc = read_mem_words(REG_RCC_CR, 2)
    cr = rcc[0] if len(rcc) > 0 else 0
    cfgr = rcc[1] if len(rcc) > 1 else 0
    hse_rdy = (cr & (1 << 17)) != 0
    pll_rdy = (cr & (1 << 25)) != 0
    sws_pll = ((cfgr >> 2) & 0x03) == 0x02  # SWS=10 -> PLL used as SYSCLK
    assert_test(hse_rdy and pll_rdy, "HSE 25MHz & PLL Clock Locked", f"CR = 0x{cr:08X}")
    assert_test(sws_pll, "SYSCLK Driven by PLL (72 MHz)", f"CFGR = 0x{cfgr:08X}")

    # TEST 3: SysTick 1.000 kHz Hardware Timebase
    print("\n>>> 3. Millisecond SysTick Engine Progression")
    t_start = time.time()
    t1_list = read_mem_words(SYM_SYSTEM_TICKS, 1)
    t1 = t1_list[0] if t1_list else 0
    time.sleep(1.0)
    t2_list = read_mem_words(SYM_SYSTEM_TICKS, 1)
    t2 = t2_list[0] if t2_list else 0
    elapsed_ms = (time.time() - t_start) * 1000.0
    delta = t2 - t1
    assert_test(abs(delta - elapsed_ms) < 250, f"SysTick Progressed Linearly (~1000 Hz): delta = {delta} ms (elapsed = {elapsed_ms:.0f} ms)", f"t1={t1}, t2={t2}")

    # TEST 4: Dual bxCAN Peripheral States (CAN1 & CAN2)
    print("\n>>> 4. Dual bxCAN Peripheral Registers (CAN1 & CAN2)")
    can1_msr = read_mem_words(REG_CAN1_MSR, 1)[0]
    can1_btr = read_mem_words(REG_CAN1_BTR, 1)[0]
    can1_ier = read_mem_words(REG_CAN1_IER, 1)[0]
    
    can2_msr = read_mem_words(REG_CAN2_MSR, 1)[0]
    can2_btr = read_mem_words(REG_CAN2_BTR, 1)[0]
    can2_ier = read_mem_words(REG_CAN2_IER, 1)[0]
    
    fa1r = read_mem_words(REG_CAN_FA1R, 1)[0]
    
    assert_test((can1_msr & 0x03) == 0, "CAN1 in Normal Operating Mode (Not Sleep/Init)", f"MSR=0x{can1_msr:08X}")
    assert_test((can2_msr & 0x03) == 0, "CAN2 in Normal Operating Mode (Not Sleep/Init)", f"MSR=0x{can2_msr:08X}")
    assert_test(can1_btr == 0x00140008, "CAN1 500 kbps @ 75% Sample Point Timing", f"BTR=0x{can1_btr:08X}")
    assert_test(can2_btr == 0x00140008, "CAN2 500 kbps @ 75% Sample Point Timing", f"BTR=0x{can2_btr:08X}")
    assert_test((can1_ier & 0x02) != 0 and (can2_ier & 0x02) != 0, "CAN1 & CAN2 FMPIE0 Interrupts Active", f"IER1=0x{can1_ier:08X}, IER2=0x{can2_ier:08X}")
    assert_test((fa1r & (1 << 0)) != 0 and (fa1r & (1 << 14)) != 0, "CAN Filter Bank 0 (CAN1) & Bank 14 (CAN2) Active", f"FA1R=0x{fa1r:08X}")

    # TEST 5: AFIO Remap & Power Manager Active State
    print("\n>>> 5. AFIO Pin Remap & Power Manager Executive")
    mapr = read_mem_words(REG_AFIO_MAPR, 1)[0]
    swj_cfg = (mapr >> 24) & 0x07
    assert_test(swj_cfg == 0x02, "SWJ_CFG Remapped (JTAG Disabled, SW-DP Enabled for PB3/PB4)", f"MAPR=0x{mapr:08X}")
    
    pwr_state = read_mem_bytes(SYM_POWER_STATE, 1)[0]
    assert_test(pwr_state in (1, 2, 3), f"Power manager is starting or active (state {pwr_state}, 1-3 expected)")

    # TEST 6: CAN Steering Wheel Angle (0x025) Decoding
    print("\n>>> 6. CAN Steering Wheel Angle (0x025) Decoding")
    # Left turn: data[0] bit 3 set (0x08). raw = (0x0FFF - 0x0800) = 0x07FF. scaled = 0x03FF -> clamped to 0x7F, sign = 0.
    inject_can_frame(0x025, [0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00])
    time.sleep(0.15)
    sign = read_mem_bytes(SYM_STEERING_SIGN, 1)[0]
    mag = read_mem_bytes(SYM_STEERING_MAG, 1)[0]
    assert_test(sign == 0 and mag == 0x7F, f"Left Turn Clamped: sign={sign}, mag=0x{mag:02X} (Expected 0, 0x7F)")

    # Right turn: data[0] bit 3 clear (0x00). raw = 0x0040. scaled = 0x20, sign = 1.
    inject_can_frame(0x025, [0x00, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00])
    time.sleep(0.15)
    sign = read_mem_bytes(SYM_STEERING_SIGN, 1)[0]
    mag = read_mem_bytes(SYM_STEERING_MAG, 1)[0]
    assert_test(sign == 1 and mag == 0x20, f"Right Turn: sign={sign}, mag=0x{mag:02X} (Expected 1, 0x20)")

    # TEST 7: gear in byte 2 (opendbc ECT1F03); reverse needs two frames in a row
    print("\n>>> 7. CAN gear (0x1D0)")
    for _ in range(2):
        inject_can_frame(0x1D0, [0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00])
        time.sleep(0.15)
    rev = read_mem_bytes(SYM_LAST_REVERSE, 1)[0]
    gear = read_mem_bytes(SYM_GEAR, 1)[0]
    stat = read_mem_bytes(SYM_VEHICLE_STATUS, 1)[0]
    assert_test(rev == 1 and gear == 2 and (stat & 0x04) != 0,
                f"Reverse on: rev={rev}, gear={gear}, stat=0x{stat:02X} (Expected 1, 2, bit 2 set)")

    inject_can_frame(0x1D0, [0x00, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x00])
    time.sleep(0.15)
    rev = read_mem_bytes(SYM_LAST_REVERSE, 1)[0]
    gear = read_mem_bytes(SYM_GEAR, 1)[0]
    stat = read_mem_bytes(SYM_VEHICLE_STATUS, 1)[0]
    assert_test(rev == 0 and gear == 4 and (stat & 0x04) == 0,
                f"Drive: rev={rev}, gear={gear}, stat=0x{stat:02X} (Expected 0, 4, bit 2 clear)")

    # TEST 8: six sensors, one per half byte (opendbc CSR1S01)
    print("\n>>> 8. CAN parking sensors (0x396)")
    inject_can_frame(0x396, [0x00, 0x14, 0x20, 0x51, 0x00, 0x00, 0x00, 0x00])
    time.sleep(0.15)
    front = read_mem_bytes(SYM_FRONT_RADAR, 4)
    rear = read_mem_bytes(SYM_REAR_RADAR, 4)
    expected_front = [1, 12, 12, 8]  # left 1, centre clear, right 4
    expected_rear = [8, 5, 5, 1]     # left 5, centre 2, right 1
    assert_test(front == expected_front, f"Front: {front} (Expected {expected_front})")
    assert_test(rear == expected_rear, f"Rear: {rear} (Expected {expected_rear})")

    # TEST 9: parking lights (opendbc LIGHT_STALK) and indicators (BLINKERS_STATE)
    print("\n>>> 9. CAN lights (0x622) and indicators (0x614)")
    inject_can_frame(0x622, [0x00, 0x00, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00])
    time.sleep(0.15)
    lights = read_mem_bytes(SYM_LAST_LIGHTS, 1)[0]
    stat = read_mem_bytes(SYM_VEHICLE_STATUS, 1)[0]
    assert_test(lights == 1 and (stat & 0x02) != 0, f"Lights on: lights={lights}, stat=0x{stat:02X} (Expected bit 1 set)")

    got = []
    for data3 in (0x10, 0x20, 0x38, 0x30):
        inject_can_frame(0x614, [0x00, 0x00, 0x00, data3, 0x00, 0x00, 0x00, 0x00])
        time.sleep(0.15)
        got.append(read_mem_bytes(SYM_INDICATORS, 1)[0])
    assert_test(got == [1, 2, 4, 0], f"Left, right, hazard, none: {got} (Expected [1, 2, 4, 0])")

    # TEST 10: Sustained Execution & Watchdog Stability (5.0s run)
    print("\n>>> 10. Sustained Execution & Watchdog (IWDG) Stability Run")
    t_ticks_start = read_mem_words(SYM_SYSTEM_TICKS, 1)[0]
    print(" Running continuously for 5.0 seconds on physical silicon...")
    time.sleep(5.0)
    words_end = read_mem_words(REG_CFSR, 2)
    cfsr_end = words_end[0] if words_end else 0xFFFFFFFF
    ticks_end = read_mem_words(SYM_SYSTEM_TICKS, 1)[0]
    delta_sustained = ticks_end - t_ticks_start
    assert_test(cfsr_end == 0, f"No Faults After Sustained Execution (CFSR=0x{cfsr_end:08X})")
    assert_test(delta_sustained >= 4500, f"SysTick Active Across Test Run: delta = {delta_sustained} ms (ticks={ticks_end})")

    print("\n" + "=" * 70)
    print(f" HIL Test Summary: {passed}/{total} Tests Passed ({100.0 * passed / total:.1f}%)")
    print("=" * 70)
    
    return 0 if passed == total else 1

if __name__ == "__main__":
    sys.exit(main())
