#!/usr/bin/env python3
"""Compare our MCU firmware with the factory's on a real chip. BENCH BOARD ONLY: it drives the outputs.

    make -C hardware/MCU/source RAM=1
    python3 tools/compare_mcu_firmware.py            pictures, sound, reversing, chip settings
    python3 tools/compare_mcu_firmware.py --power    power saving: ignition off, 10 s asleep, and waking

Runs the factory app and then ours from the chip's memory (its flash isn't changed), gives each the same
events, and lists every output pin and chip setting that differs. About a minute.
CAN messages are real ones, sent and received inside the chip (loopback), so nothing goes onto the bus.
The ignition input is held on through its pin; the picture is chosen by writing the mode byte that
HOME and Linux's message 0x82 set.
"""
import os
import re
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from run_mcu_in_ram import ROOT, load_commands  # noqa: E402

ELF = os.path.join(ROOT, "hardware/MCU/source/build_ram/can_app.elf")
SETTINGS = {
    "RCC_CFGR": 0x40021004, "RCC_AHBENR": 0x40021014, "RCC_APB2ENR": 0x40021018, "RCC_APB1ENR": 0x4002101C,
    "RCC_CFGR2": 0x4002102C, "AFIO_MAPR": 0x40010004,
    **{f"GPIO{p}_{r}": 0x40010800 + 0x400 * i + 4 * j for i, p in enumerate("ABCD") for j, r in enumerate(("CRL", "CRH"))},
    "USART1_BRR": 0x40013808, "USART1_CR1": 0x4001380C, "USART2_BRR": 0x40004408, "USART2_CR1": 0x4000440C,
    "I2C1_CR1": 0x40005400, "I2C1_CCR": 0x4000541C, "I2C2_CR1": 0x40005800, "I2C2_OAR1": 0x40005808,
    "CAN1_MCR": 0x40006400, "CAN1_BTR": 0x4000641C, "CAN2_MCR": 0x40006800, "CAN2_BTR": 0x4000681C,
    "CAN_FM1R": 0x40006604, "CAN_FS1R": 0x4000660C, "CAN_FA1R": 0x4000661C,
    "ADC1_CR2": 0x40012408, "ADC1_SQR1": 0x4001242C, "ADC1_SQR3": 0x40012434,
    "IWDG_PR": 0x40003004, "IWDG_RLR": 0x40003008, "NVIC_ISER0": 0xE000E100, "NVIC_ISER1": 0xE000E104,
    "SYST_RVR": 0xE000E014, "CFSR": 0xE000ED28,
}
ASLEEP = ["RCC_CFGR", "RCC_APB2ENR", "RCC_APB1ENR", "USART1_CR1", "USART2_CR1", "I2C1_CR1", "I2C2_CR1", "CAN1_MCR", "CFSR"]
REVERSE = (0x1D0, [0, 0, 0x02, 0, 0, 0, 0, 0])
DRIVE = (0x1D0, [0, 0, 0x10, 0, 0, 0, 0, 0])
# Differences that are known and harmless: setting -> why
EXPECTED = {
    "RCC_APB1ENR": "ours also turns on the power block's clock",
    "RCC_APB2ENR": "USART1: ours doesn't have the factory's audio module link",
    "GPIOA_CRH": "the same: USART1's pin", "USART1_BRR": "the same", "USART1_CR1": "the same",
    "GPIOB_CRL": "I2C1 pins: 2 MHz drive in ours, 50 in the factory's",
    "USART2_BRR": "38400 baud, rounded up instead of down",
    "USART2_CR1": "the factory sends by interrupt, ours waits",
    "CAN1_MCR": "automatic wake-up, FIFO options; ours holds CAN in reset while asleep",
    "CAN_FM1R": "the factory lets six CAN IDs in, ours all of them", "CAN_FS1R": "the same", "CAN_FA1R": "the same",
    "IWDG_PR": "watchdog: 2 s in both", "IWDG_RLR": "the same",
    "NVIC_ISER0": "button edge interrupts; ours reads them on a timer", "NVIC_ISER1": "USART1",
    "PB6": "I2C1 pins: this bit isn't used", "PB7": "the same",
}


# What the factory must do in each run; two firmwares that both do nothing would look the same
MUST_SEE = {
    False: {"ignition_on: PC12": 1, "box_picture: PC12": 0, "box_picture: PB8": 1, "box_picture: PB2": 1,
            "box_unmuted: PB2": 0, "reverse: PC15": 1, "out_of_reverse: PC15": 0,
            "out_of_reverse: PC12": 0, "factory_picture: PC12": 1},
    True: {"running: PC14": 1, "after_a_3s_dip: PC14": 1, "asleep: PC14": 0, "asleep: PB14": 1,
           "asleep_10s: PC14": 0, "awake_again: PC14": 1, "awake_again: PB14": 0},
}


def script(commands, mode, power):
    def can(message):
        ident, data = message
        low, high = (sum(b << 8 * i for i, b in enumerate(part)) for part in (data[:4], data[4:]))
        return (f"for {{set i 0}} {{$i<5}} {{incr i}} {{ mww 0x40006584 8; mww 0x40006588 {low}; "
                f"mww 0x4000658C {high}; mww 0x40006580 {ident << 21 | 1}; hold 60 }}")
    settings = "\n".join(f'echo "SET {n} [format %08x [read_memory {a} 32 1]]"' for n, a in SETTINGS.items())
    start = "\n".join(commands) + f"""
proc hold ms {{ set t [clock milliseconds]
 while {{[clock milliseconds]-$t<$ms}} {{ mww 0x40011414 4; mww 0x40011414 4; mww 0x40011414 4 }} }}
proc show name {{ set s ""
 foreach {{p a}} {{A 0x4001080C B 0x40010C0C C 0x4001100C D 0x4001140C}} {{ append s " $p=[format %04x [read_memory $a 32 1]]" }}
 echo "PINS $name$s" }}
resume
"""
    if power:
        settings = "\n".join(f'echo "SET asleep_{n} [format %08x [read_memory {SETTINGS[n]} 32 1]]"' for n in ASLEEP)
        return start + f"""
mww 0x40021024 0x01000000
hold 7000
mwb {mode} 1
mwb {mode + 1} 4
hold 1000
show running
mww 0x40011410 4
sleep 3000
hold 1000
show after_a_3s_dip
mww 0x40011410 4
set t0 [clock milliseconds]
while {{([read_memory 0x4001100C 32 1] >> 14 & 1) && [clock milliseconds]-$t0 < 9000}} {{ sleep 5 }}
echo "SET ms_until_power_off [expr {{[clock milliseconds]-$t0}}]"
sleep 1000
show asleep
{settings}
echo "SET asleep_clocks_on [format %08x [expr {{[read_memory 0x40021000 32 1] & 0x05010001}}]]"
sleep 9000
show asleep_10s
echo "SET resets_so_far [format %08x [expr {{[read_memory 0x40021024 32 1] & 0xFC000000}}]]"
echo "SET faults_asleep [read_memory 0xE000ED28 32 1]"
echo "SET protected [expr {{[read_memory 0x4002201C 32 1] >> 1 & 1}}]"
hold 3000
show awake_again
echo "SET faults_at_end [read_memory 0xE000ED28 32 1]"
shutdown
"""
    return start + f"""
hold 3000
show starting
{settings}
hold 4500
show ignition_on
mwb {mode} 1
mwb {mode + 1} 4
hold 600
show box_picture
hold 2200
show box_unmuted
mww 0x40006400 0x00010001
hold 5
set btr [read_memory 0x4000641C 32 1]
mww 0x4000641C [expr {{$btr | 0xC0000000}}]
mww 0x40006400 0x00010040
hold 50
{can(REVERSE)}
hold 500
show reverse
{can(DRIVE)}
hold 1500
show out_of_reverse
mwb {mode} 2
mwb {mode + 1} 1
hold 500
show factory_picture
mww 0x40011410 4
sleep 1000
show ignition_off
echo "SET faults_at_end [read_memory 0xE000ED28 32 1]"
shutdown
"""


def run(factory, workdir, power):
    commands, _, _ = load_commands(factory, workdir)
    if factory:
        mode = 0x2000025A
    else:
        names = subprocess.run(["arm-linux-gnueabihf-nm", ELF], capture_output=True, text=True).stdout
        mode = int(re.search(r"^(\w+) \w s_mode$", names, re.M).group(1), 16)
    text = script(commands, mode, power)
    if not factory:     # ours has no second mode byte
        text = re.sub(rf"^mwb {mode + 1} .*\n", "", text, flags=re.M)
    path = os.path.join(workdir, "run.tcl")
    with open(path, "w") as f:
        f.write(text)
    out = subprocess.run(["openocd", "-f", os.path.join(ROOT, "tools/pico_stm32_vehicle_readonly.cfg"),
                          "-c", "cortex_m reset_config sysresetreq", "-c", "adapter speed 4000", "-f", path],
                         capture_output=True, text=True, timeout=60)
    log = out.stdout + out.stderr
    result = {}
    for kind, name, value in re.findall(r"^(PINS|SET) (\S+) (.*)$", log, re.M):
        if kind == "SET":
            result[name] = value
        else:
            for port, level in re.findall(r"(\w)=(\w+)", value):
                for bit in range(16):
                    result[f"{name}: P{port}{bit}"] = int(level, 16) >> bit & 1
    if "faults_at_end" not in result:
        sys.exit("The run didn't finish:\n" + log[-1500:])
    return result


def main():
    if sys.argv[1:] not in ([], ["--power"]):
        sys.exit(__doc__)
    power = bool(sys.argv[1:])
    with tempfile.TemporaryDirectory() as workdir:
        factory, ours = run(True, workdir, power), run(False, workdir, power)
    for key, value in MUST_SEE[power].items():
        if factory[key] != value:
            sys.exit(f"The factory app didn't do what this test needs: {key} is {factory[key]}")
    if power and int(factory["protected"]):
        # Ours wakes by restarting, and a protected chip can't run its flash with a probe attached
        print("Protected chip: waking not compared. Cut the board's power to restart its own firmware.")
        factory = {k: v for k, v in factory.items() if not k.startswith(("awake_again", "faults_at_end"))}
    timing = [r.pop("ms_until_power_off", None) for r in (factory, ours)]
    if power:
        print(f"power off after the ignition: factory {timing[0]} ms, ours {timing[1]} ms")
    different = [k for k in factory if factory[k] != ours.get(k)]
    new = [k for k in different if k.split(": ")[-1].replace("asleep_", "") not in EXPECTED]
    print(f"{len(factory)} compared, {len(different) - len(new)} known differences, {len(new)} new")
    for key in new:
        print(f"  {key:28} factory {factory[key]}   ours {ours.get(key)}")
    return 1 if new else 0


if __name__ == "__main__":
    sys.exit(main())
