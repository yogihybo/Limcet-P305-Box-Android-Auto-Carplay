/* The box's sound: sets up the BD37033 sound processor on I2C1 and mutes the box while
 * the factory unit has the screen (factory 0x0800A3AC-0x0800A660; findings section 56).
 * PB2 high = muted. */
#include "sound.h"
#include "gpio_driver.h"
#include "power_manager.h"
#include "screen_switch.h"
#include "touch_driver.h"

extern uint32_t system_millis(void);

#define BD37033          0x80
#define START_MS         4000U
#define SETTLE_MS        200U
#define UNMUTE_MS        2000U

static const uint8_t k_setup[][2] = {       /* 0x0800D251 */
    { 0x01, 0xA7 }, { 0x02, 0x10 }, { 0x03, 0x01 }, { 0x05, 0x00 }, { 0x06, 0x00 },
    { 0x20, 0x80 }, { 0x28, 0x80 }, { 0x29, 0x80 }, { 0x2A, 0x80 }, { 0x2B, 0x80 },
    { 0x2C, 0x80 }, { 0x30, 0x80 }, { 0x41, 0x00 }, { 0x44, 0x00 }, { 0x47, 0x00 },
    { 0x51, 0x05 }, { 0x54, 0x00 }, { 0x57, 0x00 }, { 0x75, 0x05 },
};

static enum { WAITING, STARTING, SETTLING, RUNNING } s_step;
static uint32_t s_since, s_muted_since;
static bool     s_unmute_due;
static uint8_t  s_shown;
static uint8_t  s_next;     /* of k_setup; one per call, so CAN and touch aren't held up */

static void write(uint8_t reg, uint8_t value) {
    for (uint8_t i = 0; i < 3; i++) {
        power_manager_feed_watchdog();
        if (i2c1_write_register(BD37033, reg, value)) return;
    }
}

static void mute_for_now(void) {
    gpio_screen_pin(SCREEN_PIN_PB2, true);
    s_muted_since = system_millis();
    s_unmute_due = true;
}

void sound_task(void) {
    uint32_t now = system_millis();

    if (s_unmute_due && now - s_muted_since >= UNMUTE_MS) {
        s_unmute_due = false;
        gpio_screen_pin(SCREEN_PIN_PB2, false);
    }

    switch (s_step) {
    case WAITING:           /* for the DIP switches to be read */
        if (gpio_get_board_variant() == 0) return;
        s_since = now;
        s_step = STARTING;
        return;
    case STARTING:
        if (now - s_since < START_MS) return;
        if (s_next == 0) mute_for_now();
        write(k_setup[s_next][0], k_setup[s_next][1]);
        if (++s_next < sizeof k_setup / sizeof k_setup[0]) return;
        s_since = system_millis();
        s_step = SETTLING;
        return;
    case SETTLING:
        if (now - s_since < SETTLE_MS) return;
        s_step = RUNNING;
        return;
    case RUNNING:
        break;
    }

    if (screen_mode() == s_shown) return;
    s_shown = screen_mode();
    if (s_shown == SCREEN_BOX) {
        mute_for_now();
        write(0x06, 0x00);  /* input gain 0, not muted */
        write(0x05, 0x02);  /* input 2: the box */
    } else {
        s_unmute_due = false;
        gpio_screen_pin(SCREEN_PIN_PB2, true);
    }
}
