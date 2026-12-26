#include "screen_switch.h"
#include "gpio_driver.h"
#include "uart_protocol.h"
#include "vehicle_profiles.h"

extern uint32_t system_millis(void);

#define KEY_5            5
#define KEY_9            9
#define KEY_HOME         12
#define HOLDOFF_MS       6000U
#define SETTLE_MS        200U

static uint8_t  s_mode;
static bool     s_ignition;
static uint32_t s_ignition_since;
static bool     s_holdoff;
static uint8_t  s_ignition_count, s_wire_count;
static bool     s_wired_camera;     /* camera type 2 only */
static bool     s_swapped;          /* this press has already swapped the picture */
static bool     s_camera, s_camera_last;
static uint32_t s_camera_since, s_drive_since;
static uint8_t  s_gear_last;

void screen_init(void) {
    s_mode = SCREEN_FACTORY;
    s_ignition = s_holdoff = s_wired_camera = s_swapped = false;
    s_camera = s_camera_last = false;
    s_ignition_count = s_wire_count = 0;
    s_camera_since = s_drive_since = system_millis();
    s_gear_last = 0;
}

uint8_t screen_mode(void)        { return s_mode; }
void screen_camera_off(void)     { s_camera = false; }
bool screen_ignition_on(void)    { return s_ignition; }
bool screen_wired_camera(void)   { return s_wired_camera; }

bool screen_holdoff_done(void) {
    if (s_holdoff && system_millis() - s_ignition_since >= HOLDOFF_MS) s_holdoff = false;
    return !s_holdoff;
}

/* Factory 0x08006A24. Nothing is sent while reversing. */
void screen_send_report(void) {
    if (vehicle_reverse() || s_wired_camera) return;
    uint8_t payload[3] = { SCREEN_BOX, 0x11, 0 };
    if (!s_camera) {
        payload[0] = s_mode;
        payload[1] = (s_mode == SCREEN_BOX) ? 4 : 1;
    }
    uart_send_packet(MCU_CMD_LCD_SOURCE_REPORT, payload, 3);
}

/* Factory 0x080065D8. */
void screen_select(bool box) {
    s_mode = box ? SCREEN_BOX : SCREEN_FACTORY;
    uart_send_status();
}

/* Factory 0x08006778. Holding HOME (or key 9) swaps the picture once per press. */
void screen_key(uint8_t key, uint8_t state) {
    bool swap_key = key == KEY_HOME || key == KEY_9;

    if (swap_key && state == MCU_KEY_STATE_HELD && !s_swapped) {
        s_mode = (s_mode == SCREEN_FACTORY) ? SCREEN_BOX : SCREEN_FACTORY;
        s_swapped = true;
        screen_send_report();
    } else if (swap_key && state == MCU_KEY_STATE_RELEASE) {
        s_swapped = false;
    }
    if (key == KEY_5 && state == MCU_KEY_STATE_RELEASE && s_swapped) {
        s_mode = SCREEN_FACTORY;
        screen_send_report();
    }

    if (key == KEY_9 && state == MCU_KEY_STATE_HELD) return;
    if (s_mode == SCREEN_FACTORY) return;   /* the buttons belong to the factory unit */
    uart_send_key_event(key, state);
}

/* Factory 0x080088AC. Returns true if it took the picture back to the factory unit. */
static bool check_ignition(void) {
    bool on = gpio_get_acc_status();
    if (on == s_ignition) {
        s_ignition_count = 0;
        return false;
    }
    if (++s_ignition_count < (s_ignition ? 2 : 4)) return false;
    s_ignition_count = 0;
    s_ignition = on;
    if (on) {
        s_ignition_since = system_millis();
        s_holdoff = true;
    } else if (s_mode == SCREEN_BOX) {
        s_mode = SCREEN_FACTORY;
        return true;
    }
    return false;
}

/* Factory 0x080086B0 and 0x08008722. Returns the new state. */
static bool check_wire(bool active) {
    bool reverse = gpio_get_reverse_wire();
    if (reverse == active) {
        s_wire_count = 0;
        return active;
    }
    if (++s_wire_count < (active ? 4 : 8)) return active;
    s_wire_count = 0;
    return reverse;
}

static void check_reverse_wire(void) {
    const McuSettings *set = mcu_settings_get();

    if (set->mode_3b == 2) {
        bool wire = check_wire(s_wired_camera);
        if (wire == s_wired_camera) return;
        s_wired_camera = wire;
        uart_send_status();
        return;
    }
    s_wired_camera = false;
    if (set->wired_reverse_38 == 1) {
        bool wire = check_wire(vehicle_reverse());
        if (wire != vehicle_reverse()) {
            vehicle_set_wired_reverse(wire);
            uart_send_status();
        }
    }
}

void screen_input_task(void) {
    bool swapped = check_ignition();
    check_reverse_wire();
    if (swapped) screen_send_report();
}

static void set_camera_pins(bool pc15, bool pc10, bool pa15) {
    gpio_screen_pin(SCREEN_PIN_PC15, pc15);
    gpio_screen_pin(SCREEN_PIN_PC10, pc10);
    gpio_screen_pin(SCREEN_PIN_PA15, pa15);
}

static void show_box(void) {
    gpio_screen_pin(SCREEN_PIN_PC12, false);
    gpio_screen_pin(SCREEN_PIN_PB8, true);
}

/* Factory 0x0800700C. Two of its conditions, on bytes +0x0F and +0x12 of its settings,
 * are left out: nothing in the factory app ever sets those bytes. */
void screen_output_task(void) {
    const McuSettings *set = mcu_settings_get();
    uint32_t now = system_millis();
    bool reverse = vehicle_reverse();
    bool ready = s_ignition && screen_holdoff_done();

    if (g_vehicle_gear != s_gear_last) {
        s_gear_last = g_vehicle_gear;
        if (s_gear_last == VEHICLE_GEAR_D) s_drive_since = now;
    }

    if (reverse) {
        set_camera_pins(true, false, true);
    } else if ((set->value_43 == 1 && s_ignition) ||
               (set->value_44 == 1 && g_vehicle_indicators == VEHICLE_INDICATOR_LEFT)) {
        s_camera = true;
        set_camera_pins(true, true, false);
    } else if (set->group_3d && g_vehicle_gear == VEHICLE_GEAR_D &&
               now - s_drive_since < set->value_40) {
        s_camera = true;
        set_camera_pins(true, true, true);
    } else {
        s_camera = false;
        set_camera_pins(false, false, false);
    }

    if (s_camera != s_camera_last) {
        s_camera_last = s_camera;
        s_camera_since = now;
        screen_send_report();
    }
    if (now - s_camera_since < SETTLE_MS) return;

    if (set->mode_3b == 1 && reverse) {         /* the factory's own camera */
        gpio_screen_pin(SCREEN_PIN_PC12, true);
        gpio_screen_pin(SCREEN_PIN_PB8, true);
        return;
    }
    if ((set->mode_3b == 2 && s_wired_camera) ||
        (set->mode_3b == 0 && (reverse || s_camera))) {
        if (ready) show_box();
        return;
    }
    if ((set->mode_3b == 1 && s_camera) || s_mode == SCREEN_BOX) {
        if (ready) {
            show_box();
            return;
        }
    } else {
        gpio_screen_pin(SCREEN_PIN_PC12, true);
        gpio_screen_pin(SCREEN_PIN_PB2, true);
    }
    gpio_screen_pin(SCREEN_PIN_PC13, false);
    gpio_screen_pin(SCREEN_PIN_PB8, false);
}
