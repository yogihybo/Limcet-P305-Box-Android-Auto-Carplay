#ifndef TOUCH_RELAY_H
#define TOUCH_RELAY_H

#include <stdint.h>
#include <stdbool.h>

void touch_relay_task(void);    /* call often; starts the bus once, 200 ms after power-up */

#endif
