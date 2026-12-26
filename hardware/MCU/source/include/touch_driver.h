#ifndef TOUCH_DRIVER_H
#define TOUCH_DRIVER_H

#include "stm32f105.h"
#include <stdbool.h>

/* Screen resolution bounds matching OEM disassembly */
#define TOUCH_MAX_X             800
#define TOUCH_MAX_Y             480

/* Touch state values matching MCU_CMD_STATUS_QUERY (0x20) */
#define TOUCH_STATE_RELEASE     0x00
#define TOUCH_STATE_PRESS       0x01

/* Rotary Encoder Event Codes matching disassembly 0x0800ADA0 / 0x0800ADAE */
#define ROTARY_EVENT_CW         0x40
#define ROTARY_EVENT_CCW        0x41


/* Timing intervals */
#define TOUCH_KNOB_INTERVAL_MS  5   /* Task 11 */
#define TOUCH_DIGI_INTERVAL_MS  5   /* touch task: called often, schedules itself (20 ms poll) */

void touch_init(void);
void touch_process_knob(void);
void touch_process_digitizer(void);
void touch_bus_reset(void);
bool i2c1_write_register(uint8_t dev_addr, uint8_t reg, uint8_t value);
void touch_set_relay(bool soc_mode);

/* Diagnostic accessors */
bool touch_get_coordinates(uint16_t *x, uint16_t *y, uint8_t *state);

#endif /* TOUCH_DRIVER_H */
