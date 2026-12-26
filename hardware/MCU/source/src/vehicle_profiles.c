#include "vehicle_profiles.h"
#include "uart_protocol.h"

/* Toyota Prado 150 CAN decoding.
 *
 * Follows the factory app's six handlers (Limcet-V1.0-1302). Every bit used here
 * was checked against opendbc's Toyota files and a stock Tacoma decoder:
 * docs/mcu/MCU_FIRMWARE_VERIFIED_FINDINGS.md, section 52. "make test" checks it
 * against Toyota-format frames, "make test-factory" against the factory code itself.
 * Bytes are numbered from 0. */

static bool    g_last_reverse_state = false;
static bool    g_last_lights_state = false;
static bool    g_ignore_can_reverse = false;
static uint8_t g_reverse_count_1d0 = 0;
static uint8_t g_reverse_count_127 = 0;
static uint8_t g_steering_sign = 0;
static uint8_t g_steering_mag = 0;
/* Distance levels: 1 closest, 5, 8, 12 nothing there. Left, two middles, right. */
static uint8_t g_front_radar[4] = { 12, 12, 12, 12 };
static uint8_t g_rear_radar[4] = { 12, 12, 12, 12 };

/* Not sent to Linux yet, so they need external linkage to be kept. */
uint8_t g_vehicle_gear = VEHICLE_GEAR_UNKNOWN;
uint8_t g_vehicle_indicators = 0;

void vehicle_profiles_init(void) {
    g_last_reverse_state = false;
    g_last_lights_state = false;
    g_reverse_count_1d0 = 0;
    g_reverse_count_127 = 0;
    g_steering_sign = 0;
    g_steering_mag = 0;
    for (uint8_t i = 0; i < 4; i++) g_front_radar[i] = g_rear_radar[i] = 12;
    g_vehicle_gear = VEHICLE_GEAR_UNKNOWN;
    g_vehicle_indicators = 0;
}

bool vehicle_reverse(void)                     { return g_last_reverse_state; }
void vehicle_set_wired_reverse(bool reverse)   { g_last_reverse_state = reverse; }
void vehicle_ignore_can_reverse(bool ignore)   { g_ignore_can_reverse = ignore; }

/* Factory 0x080093A6. */
static uint8_t map_radar_distance(uint8_t raw_val) {
    if (raw_val >= 4 && raw_val <= 7) return 8;
    if (raw_val == 2 || raw_val == 3) return 5;
    if (raw_val == 1) return 1;
    return 12;
}

/* Factory 0x0800698E: the levels become the numbers the stock software expects. */
static uint8_t radar_level_to_wire(uint8_t level) {
    static const uint8_t kWire[13] = {
        0x0F, 0x1E, 0x2D, 0x3C, 0x4B, 0x5A, 0x69, 0x78, 0x87, 0x96, 0xA5, 0xB6, 0xFF
    };
    return level < sizeof kWire ? kWire[level] : 0;
}

static void send_radar(bool front) {
    const uint8_t *levels = front ? g_front_radar : g_rear_radar;
    uint8_t payload[6] = { 0, 0, 0, 0, 0, 0 };
    for (uint8_t i = 0; i < 4; i++) payload[i] = radar_level_to_wire(levels[i]);
    uart_send_packet(front ? MCU_CMD_FRONT_RADAR : MCU_CMD_RADAR_LEVEL, payload, 6);
}

/* The factory sends the parking sensors again when reverse goes on, but not off. */
static void set_reverse(bool reverse) {
    if (reverse == g_last_reverse_state) return;
    g_last_reverse_state = reverse;
    uart_send_reverse_state(reverse);
    if (reverse) {
        send_radar(false);
        send_radar(true);
    }
}

/* 0x025, factory 0x080091E0 and 0x08006942: 12-bit signed angle, 1.5 degrees per
 * count, halved to 3-degree steps and limited to 127. Sent as [sign, steps x 20]. */
static void handle_steering(const CanFrame *f) {
    if (f->dlc < 2) return;

    uint16_t raw = (uint16_t)(((f->data[0] & 0x0F) << 8) | f->data[1]);
    uint8_t sign = 1;
    if (f->data[0] & 0x08) {
        sign = 0;
        raw = 0x0FFF - raw;
    }
    raw >>= 1;
    if (raw > 0x7F) raw = 0x7F;

    if (sign == g_steering_sign && raw == g_steering_mag) return;
    g_steering_sign = sign;
    g_steering_mag = (uint8_t)raw;

    uint16_t wire = (uint16_t)(raw * 20);
    uint8_t payload[3] = { sign, (uint8_t)wire, (uint8_t)(wire >> 8) };
    uart_send_packet(MCU_CMD_STEERING_ANGLE, payload, 3);
}

/* 0x1D0, factory 0x080092B6: gear in byte 2. Reverse needs two frames in a row;
 * anything else clears it at once. */
static void handle_gear(const CanFrame *f) {
    if (f->dlc < 3 || g_ignore_can_reverse) return;

    uint8_t gear = f->data[2];
    if (gear == 0x02) {
        if (++g_reverse_count_1d0 < 2) return;
        g_reverse_count_1d0 = 0;
        g_vehicle_gear = VEHICLE_GEAR_R;
        set_reverse(true);
        return;
    }
    g_reverse_count_1d0 = 0;
    set_reverse(false);
    if (gear == 0x09) g_vehicle_gear = VEHICLE_GEAR_P;
    else if (gear == 0x0C) g_vehicle_gear = VEHICLE_GEAR_N;
    else if (gear == 0x10) g_vehicle_gear = VEHICLE_GEAR_D;
}

/* 0x127 (ID inferred), factory 0x0800962C: hybrids' gear, byte 5 high half, 1 = R.
 * Three frames in a row. */
static void handle_gear_hybrid(const CanFrame *f) {
    if (f->dlc < 6 || g_ignore_can_reverse) return;

    if ((f->data[5] & 0xF0) == 0x10) {
        if (++g_reverse_count_127 < 3) return;
        g_reverse_count_127 = 0;
        set_reverse(true);
    } else {
        g_reverse_count_127 = 0;
        set_reverse(false);
    }
}

/* 0x614 (ID inferred), factory 0x0800956A: byte 3 & 0x38. */
static void handle_indicators(const CanFrame *f) {
    if (f->dlc < 4) return;

    switch (f->data[3] & 0x38) {
        case 0x10: g_vehicle_indicators = VEHICLE_INDICATOR_LEFT; break;
        case 0x20: g_vehicle_indicators = VEHICLE_INDICATOR_RIGHT; break;
        case 0x38: g_vehicle_indicators = VEHICLE_INDICATOR_HAZARD; break;
        default:   g_vehicle_indicators = 0; break;
    }
}

/* 0x396, factory 0x080093D8: six sensors, one per half byte. The centre one of each
 * end fills both middle channels. */
static void handle_parking_sensors(const CanFrame *f) {
    if (f->dlc < 4) return;

    uint8_t rear_centre  = map_radar_distance(f->data[2] >> 4);
    uint8_t front_centre = map_radar_distance(f->data[2] & 0x0F);
    const uint8_t levels[2][4] = {
        { map_radar_distance(f->data[3] >> 4), rear_centre, rear_centre,
          map_radar_distance(f->data[3] & 0x0F) },
        { map_radar_distance(f->data[1] >> 4), front_centre, front_centre,
          map_radar_distance(f->data[1] & 0x0F) },
    };
    for (uint8_t end = 0; end < 2; end++) {
        uint8_t *now = end ? g_front_radar : g_rear_radar;
        bool changed = false;
        for (uint8_t i = 0; i < 4; i++) {
            if (now[i] != levels[end][i]) changed = true;
            now[i] = levels[end][i];
        }
        if (changed) send_radar(end != 0);
    }
}

/* 0x622, factory 0x080095E4: parking lights, byte 3 bit 4. */
static void handle_lights(const CanFrame *f) {
    if (f->dlc < 4) return;

    bool lights_on = (f->data[3] & 0x10) != 0;
    if (lights_on != g_last_lights_state) {
        g_last_lights_state = lights_on;
        uart_send_headlights_state(lights_on);
    }
}

/* Mode 1 is the Prado, and the only mode. */
static const CanDispatchEntry g_mode1_table[] = {
    { TOYOTA_CAN_PARKING_SENSORS, handle_parking_sensors },
    { TOYOTA_CAN_STEERING,        handle_steering },
    { TOYOTA_CAN_INDICATORS,      handle_indicators },
    { TOYOTA_CAN_GEAR,            handle_gear },
    { TOYOTA_CAN_LIGHTS,          handle_lights },
    { TOYOTA_CAN_GEAR_HYBRID,     handle_gear_hybrid },
};

const CanDispatchEntry* vehicle_get_dispatch_table(uint8_t mode, uint8_t *out_count) {
    if (!out_count) return 0;
    if (mode != 1) {
        *out_count = 0;
        return 0;
    }
    *out_count = sizeof(g_mode1_table) / sizeof(g_mode1_table[0]);
    return g_mode1_table;
}
