#ifndef GPIO_DRIVER_H
#define GPIO_DRIVER_H

#include <stdint.h>
#include <stdbool.h>

/* ==============================================================================
 * Discrete Hardware Input Pins (Reversed from factory dump 0x08006EAC - 0x08007000)
 * ============================================================================== */
/* Rear 5-position DIP switch, sampled by the factory at 0x08008794 (pin readers
 * 0x08006EC6-0x08006EFE) -- MCU_FIRMWARE_VERIFIED_FINDINGS.md section 50.
 * Switches 0/1 give the board variant (PA10 << 1 | PC11): touch-controller
 * protocol and, on variant 3, the factory's BD37033 init. Switches 2-4 give
 * the display profile. None of them is a reverse or video-sense input. */
#define GPIO_PIN_DIP0               11  /* GPIOC Pin 11: variant bit 0 */
#define GPIO_PIN_DIP1               10  /* GPIOA Pin 10: variant bit 1 */
#define GPIO_PIN_DIP2               8   /* GPIOA Pin 8:  display-profile bit 0 */
#define GPIO_PIN_DIP3               9   /* GPIOC Pin 9:  display-profile bit 1 */
#define GPIO_PIN_DIP4               8   /* GPIOC Pin 8:  display-profile bit 2 */
#define GPIO_PIN_ACC_SENSE          2   /* GPIOD Pin 2: ACC / ignition, ACTIVE LOW (0x08006EAC). Read
                                          * by the factory power state machine (0x08007CD2) and ACC
                                          * gate (0x080088B0); MCU_FIRMWARE_VERIFIED_FINDINGS.md 30.3. */
#define GPIO_PIN_MIC_SENSE          0   /* GPIOC Pin 0: mic-mux (CMD 0xA0 id=0x09) sense input.
                                          * Real firmware's own apply chain for this setting
                                          * (0x08006B28 -> 0x080085F0 -> 0x0800598C, traced from
                                          * hardware/MCU/other_vehicles/volvo_dcn32_v2.10_20240909_can_app.bin) READS this pin -- it never
                                          * writes a GPIO output to switch mic audio. This
                                          * corrects an earlier clean-room implementation that
                                          * wrongly drove GPIOB Pin 6 as an output here (which
                                          * also collided with touch_driver.c's I2C1 SCL use of
                                          * that same pin -- see docs/mcu/BOOTLOADER_HANG_TRACE_2026-09-14.md
                                          * section 28). Pin polarity not independently confirmed
                                          * from disassembly alone; configured floating rather
                                          * than guessing a pull direction. */

/* ==============================================================================
 * Discrete Output / Relay Control Pins (Reversed from factory dump 0x08006C1A - 0x08006CDE)
 * ============================================================================== */
typedef enum {
    RELAY_VIDEO_MUX     = 0,    /* GPIOB Pin 2: Video Relay Multiplexer (0x08006C3A) */
    RELAY_AV_POWER      = 1,    /* GPIOC Pin 13: Audio Relay / Video Power Switch (0x08006C52) */
    RELAY_AUX1          = 2,    /* GPIOB Pin 3: Aux Control Line 1 (0x08006C70) */
    RELAY_AUX2          = 3,    /* GPIOC Pin 12: Aux Relay 2 (0x08006C8A) */
    RELAY_POWER_HOLD    = 4,    /* GPIOB Pin 4: Main System Power Hold (0x08006CA8) */
    RELAY_SOC_RESET_C14 = 5,    /* GPIOC Pin 14: SoC Hardware Reset Dispatcher (0x08006CC2) */
    RELAY_SOC_RESET_B14 = 6,    /* GPIOB Pin 14: ARK1668 reset -- HIGH = held in reset, LOW = running
                                 * (factory sequencer 0x08009164; findings section 41) */
    RELAY_OUT_PB5       = 7,    /* GPIOB Pin 5: Output (0x08006C00) */
    RELAY_OUT_PC15      = 8,    /* GPIOC Pin 15: Output (0x08006C1A) */
    RELAY_OUT_PB15      = 9     /* GPIOB Pin 15: Output (0x08006E86) */
} gpio_relay_id_t;

/* Polling interval matching factory Task 5 */
#define GPIO_POLL_INTERVAL_MS       50

/* ==============================================================================
 * Function Prototypes
 * ============================================================================== */
void gpio_driver_init(void);
void gpio_set_relay(gpio_relay_id_t relay_id, bool active);
void gpio_set_run_mode_outputs(void);
void gpio_set_powerdown_outputs(void);
void gpio_apply_factory_run_config(void);
bool gpio_get_acc_status(void);
bool gpio_get_mic_sense(void);
/* Board variant 0-3 from DIP switches 0/1 (0 until the first stable sample). */
uint8_t gpio_get_board_variant(void);
/* Display profile byte sent as CMD 0x30 [0x0C, profile] (0 = not set). */
uint8_t gpio_get_display_profile(void);
void gpio_poll_senses(void);

#endif /* GPIO_DRIVER_H */
