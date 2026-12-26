#include "screen_switch.h"
#include "touch_relay.h"
#include "sound.h"
#include "stm32f105.h"
#include "can_driver.h"
#include "uart_protocol.h"
#include "vehicle_profiles.h"
#include "swc_driver.h"
#include "touch_driver.h"
#include "gpio_driver.h"
#include "power_manager.h"

static void clock_init(void) {
    /* If SYSCLK is currently driven by PLL, switch back to HSI first */
    if ((RCC->CFGR & (3UL << 2)) == (2UL << 2)) {
        RCC->CR |= (1UL << 0); /* HSION */
        while ((RCC->CR & (1UL << 1)) == 0) {} /* Wait for HSIRDY */
        RCC->CFGR &= ~(3UL << 0); /* SW = HSI */
        while ((RCC->CFGR & (3UL << 2)) != (0UL << 2)) {} /* Wait for SWS = HSI */
    }

    /* Disable PLL and PLL2 before configuring RCC_CFGR2 (RM0008 §7.3.13) */
    RCC->CR &= ~((1UL << 24) | (1UL << 26)); /* PLLON = 0, PLL2ON = 0 */
    while ((RCC->CR & ((1UL << 25) | (1UL << 27))) != 0) {} /* Wait for PLLRDY=0, PLL2RDY=0 */

    /* Enable HSE (25.000 MHz crystal on STM32F105 Connectivity Line board)
     * with bounded timeout (~0x1000 loops) matching factory SetSysClockTo72 */
    RCC->CR |= (1UL << 16); /* HSEON */
    uint32_t hse_counter = 0x1000;
    while ((RCC->CR & (1UL << 17)) == 0 && --hse_counter) {} /* Wait for HSERDY */

    if (hse_counter == 0) {
        /* Crystal failed to start: stay on 8 MHz HSI safely rather than locking up */
        return;
    }

    /* FLASH Latency = 2 wait states + PRFTBE (prefetch buffer enable) for 72MHz (RM0008 §3.2.3) */
    *((volatile uint32_t *)0x40022000UL) = 0x12; /* FLASH_ACR: PRFTBE | 2WS */

    /* APB1 = HCLK / 2 = 36 MHz (PPRE1 = 4, matches OEM 0x080002A6) */
    RCC->CFGR |= (4UL << 8);

    /* Configure CFGR2 for 25 MHz HSE:
     * HSE (25 MHz) -> PREDIV2 (/5) = 5 MHz -> PLL2 (*8) = 40 MHz -> PREDIV1 (/5) = 8 MHz
     * Exact OEM register value disassembled at 0x080002AE: 0x00010644 */
    RCC->CFGR2 = (RCC->CFGR2 & 0xFFFEF000UL) | 0x00010644UL;

    /* Enable PLL2 and wait for lock */
    RCC->CR |= (1UL << 26); /* PLL2ON */
    while ((RCC->CR & (1UL << 27)) == 0) {} /* Wait for PLL2RDY */

    /* Configure Main PLL:
     * PLLSRC = 1 (PREDIV1 output = 8 MHz)
     * PLLMUL = 7 (x9) -> 8 MHz * 9 = 72 MHz SYSCLK
     * Matches OEM 0x080002EC */
    RCC->CFGR = (RCC->CFGR & ~0x003F0000UL) | 0x001D0000UL;
    RCC->CFGR = (RCC->CFGR & ~(3UL << 14)) | (1UL << 14);   /* ADC clock 18 MHz, as the factory */

    /* Enable Main PLL and wait for lock */
    RCC->CR |= (1UL << 24); /* PLLON */
    while ((RCC->CR & (1UL << 25)) == 0) {} /* Wait for PLLRDY */

    /* Switch SYSCLK to Main PLL */
    RCC->CFGR = (RCC->CFGR & ~3UL) | 2UL; /* SW = PLL */
    while ((RCC->CFGR & (3UL << 2)) != (2UL << 2)) {} /* Wait for SWS = PLL */
}

static void iwdg_init(void) {
    /* Freeze watchdog when core is halted during SWD debugging (RM0008 DBGMCU_CR) */
    DBGMCU->CR |= (1UL << 8) | (1UL << 9); /* DBG_IWDG_STOP | DBG_WWDG_STOP */

    /* Start Independent Watchdog (IWDG) with ~2 second timeout */
    IWDG->KR = 0x5555; /* Enable register access */
    IWDG->PR = 0x06;   /* Prescaler = 256 -> 40kHz / 256 = 156.25 Hz */
    IWDG->RLR = 312;   /* 312 / 156.25 = ~2.0 seconds */
    IWDG->KR = 0xAAAA; /* Reload counter */
    IWDG->KR = 0xCCCC; /* Start IWDG */
}

static inline void iwdg_feed(void) {
    IWDG->KR = 0xAAAA;
}

static volatile uint32_t g_system_ticks_ms = 0;

static void gpio_hardware_init(void) {
    /* Enable GPIOA, GPIOB, GPIOC, AFIO clocks */
    RCC->APB2ENR |= (1UL << 2) | (1UL << 3) | (1UL << 4) | (1UL << 0);

    /* Disable JTAG to free PB3, PB4, PA15 for GPIOs while keeping SWD (PA13/PA14) active */
    AFIO->MAPR = (AFIO->MAPR & ~(7UL << 24)) | (2UL << 24); /* SWJ_CFG: JTAG-DP Disabled, SW-DP Enabled */

    /* PA1: "Audio Amp Mute" -- label UNCONFIRMED, not re-derived from real
     * disassembly this session (General purpose output push-pull, 2MHz ->
     * Mode 10, CNF 00 -> 0x02). Its originally-cited address (0x0800599C)
     * was already independently proven wrong for this exact claim (it's a
     * GPIOA-bit-8 READ, unrelated -- see MCU_FIRMWARE_VERIFIED_FINDINGS.md),
     * and CMD 0x84 (Audio Route) -- the confirmed real audio-routing command
     * -- turned out not to touch PA1 at all (see uart_protocol.c's
     * handle_audio_route(), which sends real "AT+AUDROUTE=1/2" over USART3
     * and drives GPIOC13/PC2 instead). Kept as a boot-time pop-prevention
     * measure regardless, since driving it HIGH-then-LOW during power-up
     * stabilization is a sensible precaution independent of its true real
     * function, but do not treat "Audio Amp Mute" as a confirmed label. */
    /* PA1, PB0, PB1 and PB6 are NOT outputs on this unit (MCU_FIRMWARE_VERIFIED_FINDINGS.md section 42).
     * Live capture of the factory firmware: PA1/PB1 are the steering-wheel ADC
     * channels 1/9 as inputs with pull-up (the pull-up is the ladder's top
     * resistor), PB0 is a floating input, PB6/PB7 are I2C1. The "amp mute",
     * "touch relay", "mic select" and CMD 0xA0 id=0x00 outputs that used to be
     * set up here came from the DCn32 (Volvo) image. */

    /* PA15, PB8, PB9: CMD 0xA0 id=0x0b's coordinated 3-pin enable group (real finding --
     * all three fire HIGH together when struct offset 0x3d is cleared to 0; more consistent
     * with a subsystem power-up sequence than a single-purpose signal, but which subsystem
     * is unconfirmed without a schematic). PA15 is free for GPIO use here because JTAG was
     * already disabled above (SWJ_CFG), which frees PA15/PB3/PB4 from their JTDI/JTDO/NJTRST
     * alternate functions while leaving SWD (PA13/PA14) intact. Default LOW. */
    GPIOA->CRH &= ~(0x0FUL << 28);
    GPIOA->CRH |=  (0x02UL << 28);
    GPIOA->BRR  =  (1UL << 15);

    GPIOB->CRH &= ~(0x0FUL << 0);
    GPIOB->CRH |=  (0x02UL << 0);
    GPIOB->BRR  =  (1UL << 8);

    /* PB9 is a floating input in the factory; only PA15/PB8 of this group are outputs. */

    /* GPIOB Pin 14: ArkMicro ARK1668 SoC Hardware Reset line -- CORRECTED this
     * session. This clean-room source previously (wrongly) used PC13 for this,
     * inherited from a pasted handoff doc, never independently re-derived. Real
     * disassembly of can_app.bin (0x08005A18, port literal 0x40010C00 = GPIOB,
     * mask 0x4000 = pin 14) plus this project's own earlier LIVE HARDWARE
     * finding (connecting SWD halts the CPU before this pin's boot-time
     * release call runs, holding the whole SoC in reset -- see
     * docs/mcu/MCU_FIRMWARE_VERIFIED_FINDINGS.md's "CRITICAL SAFETY FINDING")
     * both independently confirm GPIOB Pin 14 is the real reset-release pin,
     * not GPIOC Pin 13.
     *
     * POLARITY CORRECTED 2026-11-15 (MCU_FIRMWARE_VERIFIED_FINDINGS.md section 41):
     * on this unit PB14 (and PB15 with it) HIGH holds the SoC in reset and LOW
     * releases it. The factory's SoC sequencer (0x08009164, timer from the 1 ms
     * task) drives both high for 50 ms then low, and they stay low while running
     * (read live on the bench); power-down drives them high again. The old
     * low-then-high order came from the DCn32 (Volvo) image and would have held
     * the SoC in reset for as long as the MCU ran. */
    GPIOB->CRH &= ~(0x0FUL << 24);
    GPIOB->CRH |=  (0x02UL << 24);
    GPIOB->CRH &= ~(0x0FUL << 28);   /* PB15: pulsed together with PB14 */
    GPIOB->CRH |=  (0x02UL << 28);

    /* The factory's order, traced on the bench (section 54): hold the SoC in
     * reset, switch the power outputs on, wait 50 ms, release the reset.
     * Levels go first, so no output starts at the wrong one. */
    GPIOB->BSRR = (1UL << 14) | (1UL << 15);
    GPIOC->BRR  = (1UL << 13) | (1UL << 15);
    GPIOC->BSRR = (1UL << 14) | (1UL << 12);
    GPIOB->BSRR = (1UL << 4) | (1UL << 3) | (1UL << 2) | (1UL << 5);
    GPIOC->CRH = (GPIOC->CRH & ~0xFFFF0000UL) | 0x22220000UL;  /* PC12-PC15 */
    GPIOB->CRL = (GPIOB->CRL & ~0x00FFFF00UL) | 0x00222200UL;  /* PB2-PB5 */

    uint32_t start = g_system_ticks_ms;
    while (g_system_ticks_ms - start < 50) {}

    GPIOB->BRR = (1UL << 14) | (1UL << 15);

    /* PC13: CMD 0xA0 id=0x11's real target (GPIOC Pin 13) -- NOT the SoC
     * reset line (see above). Real firmware asserts this LOW as part of the
     * same boot-time hardware-init sequence this function reimplements
     * (0x080056C0, confirmed this session), then releases it later via a
     * main-loop-polled condition -- also reachable from CMD 0xA0 id=0x11
     * (see docs/archive/MCU_FIRMWARE_DECOMPILATION.md's "Camera Type / Video
     * Relay Multiplexer" claim and docs/mcu/MCU_FIRMWARE_VERIFIED_FINDINGS.md's
     * discussion of it -- plausible given the structural match, but that
     * doc's adjacent id=0x0d "camera" claim is independently falsified, so
     * this is not re-confirmed, just no longer blocked by the reset
     * collision). Default LOW at boot, matching real firmware's own
     * boot-time default. */
    GPIOC->CRH &= ~(0x0FUL << 20);
    GPIOC->CRH |=  (0x02UL << 20);
    GPIOC->BRR  =  (1UL << 13);
}


void SysTick_Handler(void) {
    g_system_ticks_ms++;
}

static void systick_init(void) {
    /* 1 ms at the clock actually running: 72 MHz on the PLL, or 8 MHz if
     * clock_init() fell back to the HSI (no crystal) -- otherwise every
     * millisecond timer, including the 5 s ACC-off timeout, runs 9x slow. */
    uint32_t sysclk = (((RCC->CFGR >> 2) & 3UL) == 2UL) ? 72000000UL : 8000000UL;
    SysTick->LOAD = (sysclk / 1000UL) - 1UL;
    SysTick->VAL  = 0;
    /* Enable SysTick, enable SysTick interrupt, use processor clock (bits [2:0] = 111) */
    SysTick->CTRL = (1UL << 2) | (1UL << 1) | (1UL << 0);
}

static inline uint32_t millis(void) {
    return g_system_ticks_ms;
}

uint32_t system_millis(void) {
    return g_system_ticks_ms;
}

int main(void) {
    /* Initialize System Clocks (72 MHz) */
    clock_init();

    /* Initialize 1 ms SysTick Timer */
    systick_init();

    /* Initialize Hardware GPIOs & Sequence ARK1668 Power-On Reset */
    gpio_hardware_init();
    gpio_driver_init();

    /* Initialize MCU Power Management & Standby State Machine (Task 4) */
    power_manager_init();

    /* Initialize Steering Wheel Controls ADC & DMA Driver (Task 2) */
    swc_init();

    /* Initialize Touchscreen Digitizer & Rotary Encoder Driver (Tasks 8 & 11) */
    touch_init();

    /* Initialize Vehicle Profiles (Toyota Prado 150 CAN Matrix) */
    vehicle_profiles_init();

    screen_init();

    /* Initialize UART to SoC (/dev/ttyHS0 @ 38400 baud) */
    uart_protocol_init(38400);

    /* Initialize CAN Bus (500 kbit/s ISO 11898-2) */
    can_init(500000);

    /* Every pin to the factory's running configuration (modes, pulls, levels),
     * except the touch I2C pins the clean-room touch driver bit-bangs. */
    gpio_apply_factory_run_config();

    /* Start Independent Watchdog (~2 second timeout, serviced in main loop) */
    iwdg_init();

    /* Broadcast initial status announcements to SoC (matches real firmware boot sequence) */
    uart_send_version_report();
    uart_send_status();

    uint32_t last_knob_tick = 0;
    uint32_t last_swc_tick = 0;
    uint32_t last_touch_tick = 0;
    uint32_t last_gpio_tick = 0;
    uint32_t last_power_tick = 0;
    uint32_t last_screen_in_tick = 0;
    uint32_t last_screen_out_tick = 0;

    /* Main Event Loop */
    while (1) {
        uint32_t now = millis();

        /* Service Watchdog */
        iwdg_feed();

        /* Process Inbound UART Messages from SoC */
        uart_process_rx();

        /* Process Inbound CAN Messages & Dispatch Vehicle Events */
        can_dispatch_process();

        /* Task 11: Rotary Encoder Knob Processing (5 ms interval) */
        if ((now - last_knob_tick) >= TOUCH_KNOB_INTERVAL_MS) {
            last_knob_tick = now;
            touch_process_knob();
        }

        /* Task 2: Analog Steering Wheel Controls Resistor Ladder (25 ms interval) */
        if ((now - last_swc_tick) >= SWC_POLL_INTERVAL_MS) {
            last_swc_tick = now;
            swc_process();
        }

        /* Task 8: Capacitive / Digitizer Touchscreen Processing (25 ms interval) */
        if ((now - last_touch_tick) >= TOUCH_DIGI_INTERVAL_MS) {
            last_touch_tick = now;
            touch_process_digitizer();
        }

        /* Task 5: Discrete Hardware Input Polling & Debounce (50 ms interval, matches 0x0800700C) */
        if ((now - last_gpio_tick) >= GPIO_POLL_INTERVAL_MS) {
            last_gpio_tick = now;
            gpio_poll_senses();
        }

        /* Ignition and reverse wire (35 ms), then the picture outputs (50 ms) */
        if ((now - last_screen_in_tick) >= SCREEN_INPUT_INTERVAL_MS) {
            last_screen_in_tick = now;
            screen_input_task();
        }
        if ((now - last_screen_out_tick) >= SCREEN_OUTPUT_INTERVAL_MS) {
            last_screen_out_tick = now;
            screen_output_task();
        }
        touch_relay_task();
        sound_task();

        /* Task 4: MCU Power Management & Sleep Executive (100 ms interval, matches 0x08007C2C) */
        if ((now - last_power_tick) >= POWER_TASK_INTERVAL_MS) {
            last_power_tick = now;
            power_manager_task();
        }
    }

    return 0;
}
