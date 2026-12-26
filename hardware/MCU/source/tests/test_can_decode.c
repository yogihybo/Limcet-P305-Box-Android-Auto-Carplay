/* Toyota-format frames (opendbc) through the clean-room decoder, on a PC. "make test". */
#include <stdio.h>
#include <string.h>
#include "uart_protocol.h"
#include "vehicle_profiles.h"

static char sent[512];
static int failed, count;

static void note(const char *fmt, int a) { sprintf(sent + strlen(sent), fmt, a); }

void uart_send_reverse_state(bool on) { note("reverse=%d ", on); }
void uart_send_headlights_state(bool on) { note("lights=%d ", on); }
void uart_send_packet(uint8_t cmd, const uint8_t *p, uint8_t len) {
    note("%02X:", cmd);
    for (int i = 0; i < len; i++) note("%02X", p[i]);
    strcat(sent, " ");
}

static void frame(uint32_t id, int len, const uint8_t *data) {
    CanFrame f;
    uint8_t n;
    const CanDispatchEntry *t = vehicle_get_dispatch_table(1, &n);
    memset(&f, 0, sizeof f);
    f.id = id;
    f.dlc = (uint8_t)len;
    memcpy(f.data, data, (size_t)len);
    for (int i = 0; i < n; i++)
        if (t[i].can_id == id) t[i].handler(&f);
}
#define SEND(id, ...) do { const uint8_t d_[] = { __VA_ARGS__ }; frame(id, sizeof d_, d_); } while (0)

static void expect(const char *what, const char *want) {
    count++;
    if (strcmp(sent, want)) {
        failed++;
        printf("FAIL %s\n  want: %s\n  got:  %s\n", what, want, sent);
    }
    sent[0] = 0;
}
static void expect_value(const char *what, int got, int want) {
    count++;
    if (got != want) { failed++; printf("FAIL %s: want %d, got %d\n", what, want, got); }
}

int main(void) {
    const char *clear = "04:FFFFFFFF0000 05:FFFFFFFF0000 ";
    char want[128];

    /* 0x1D0 ECT1F03, byte 2: XPMET 01, XRMET 02, XNMET 04, XNTSW 08, XDMET 10. */
    vehicle_profiles_init();
    SEND(0x1D0, 0, 0, 0x09, 0, 0, 0, 0, 0);  expect("park says nothing", "");
    expect_value("gear P", g_vehicle_gear, VEHICLE_GEAR_P);
    SEND(0x1D0, 0, 0, 0x02, 0, 0, 0, 0, 0);  expect("one reverse frame isn't enough", "");
    SEND(0x1D0, 0, 0, 0x02, 0, 0, 0, 0, 0);
    sprintf(want, "reverse=1 %s", clear);    expect("reverse on", want);
    expect_value("gear R", g_vehicle_gear, VEHICLE_GEAR_R);
    SEND(0x1D0, 0, 0, 0x02, 0, 0, 0, 0, 0);
    SEND(0x1D0, 0, 0, 0x02, 0, 0, 0, 0, 0);  expect("reverse is reported once", "");
    SEND(0x1D0, 0, 0, 0x0C, 0, 0, 0, 0, 0);  expect("neutral ends reverse", "reverse=0 ");
    expect_value("gear N", g_vehicle_gear, VEHICLE_GEAR_N);
    SEND(0x1D0, 0, 0, 0x10, 0, 0, 0, 0, 0);
    expect_value("gear D", g_vehicle_gear, VEHICLE_GEAR_D);
    SEND(0x1D0, 0, 0, 0x10, 0x20, 0, 0, 0, 0);
    SEND(0x1D0, 0, 0, 0x10, 0x20, 0, 0, 0, 0); expect("byte 3 isn't the gear", "");
    SEND(0x1D0, 0, 0, 0x02, 0, 0, 0, 0, 0);
    SEND(0x1D0, 0, 0, 0x10, 0, 0, 0, 0, 0);
    SEND(0x1D0, 0, 0, 0x02, 0, 0, 0, 0, 0);  expect("the two frames must be in a row", "");

    /* 0x127 GEAR_PACKET_HYBRID, byte 5 high half: 0 P, 1 R, 2 N, 3 D. */
    vehicle_profiles_init();
    SEND(0x127, 0, 0, 0, 0, 0, 0x10, 0, 0);
    SEND(0x127, 0, 0, 0, 0, 0, 0x10, 0, 0);  expect("two hybrid frames aren't enough", "");
    SEND(0x127, 0, 0, 0, 0, 0, 0x10, 0, 0);  expect("hybrid reverse on", want);
    SEND(0x127, 0, 0, 0, 0, 0, 0x30, 0, 0);  expect("hybrid drive ends reverse", "reverse=0 ");

    /* 0x614 BLINKERS_STATE, byte 3: TURN_SIGNALS bits 5-4 (1 left, 2 right, 3 none), HAZARD bit 3. */
    vehicle_profiles_init();
    SEND(0x614, 0, 0, 0, 0x10, 0, 0, 0, 0);  expect_value("left", g_vehicle_indicators, VEHICLE_INDICATOR_LEFT);
    SEND(0x614, 0, 0, 0, 0x20, 0, 0, 0, 0);  expect_value("right", g_vehicle_indicators, VEHICLE_INDICATOR_RIGHT);
    SEND(0x614, 0, 0, 0, 0x38, 0, 0, 0, 0);  expect_value("hazard", g_vehicle_indicators, VEHICLE_INDICATOR_HAZARD);
    SEND(0x614, 0, 0, 0, 0x30, 0, 0, 0, 0);  expect_value("none", g_vehicle_indicators, 0);
    expect("indicators send nothing", "");

    /* 0x396 CSR1S01: byte 1 FL|FR, byte 2 rear centre|front centre, byte 3 RL|RR. */
    vehicle_profiles_init();
    SEND(0x396, 0, 0, 0x10, 0, 0, 0, 0);     expect("rear centre only", "04:FF1E1EFF0000 ");
    SEND(0x396, 0, 0, 0x01, 0, 0, 0, 0);     expect("front centre only", "04:FFFFFFFF0000 05:FF1E1EFF0000 ");
    SEND(0x396, 0, 0x14, 0x23, 0x51, 0, 0, 0); expect("all six", "04:875A5A1E0000 05:1E5A5A870000 ");
    SEND(0x396, 0, 0x14, 0x23, 0x51, 0, 0, 0); expect("no change, no message", "");
    SEND(0x396, 0, 0xFF, 0xFF, 0xFF, 0, 0, 0); expect("out of range means clear", clear);

    /* 0x622 LIGHT_STALK, byte 3: PARKING_LIGHT bit 4. */
    vehicle_profiles_init();
    SEND(0x622, 0, 0, 0, 0x10, 0, 0, 0, 0);  expect("lights on", "lights=1 ");
    SEND(0x622, 0, 0, 0, 0x30, 0, 0x10, 0, 0);
    SEND(0x622, 0, 0, 0, 0x30, 0, 0x10, 0, 0);
    SEND(0x622, 0, 0, 0, 0x30, 0, 0x10, 0, 0); expect("byte 5 isn't a door or a gear", "");
    SEND(0x622, 0, 0, 0, 0, 0, 0, 0, 0);     expect("lights off", "lights=0 ");

    /* 0x025 STEER_ANGLE_SENSOR: 12-bit signed, 1.5 degrees. */
    vehicle_profiles_init();
    SEND(0x025, 0x00, 20, 0, 0, 0, 0, 0, 0); expect("+30 degrees", "0A:01C800 ");
    SEND(0x025, 0x00, 20, 0, 0, 0, 0, 0, 0); expect("no change, no message", "");
    SEND(0x025, 0x0F, 0xEC, 0, 0, 0, 0, 0, 0); expect("-30 degrees", "0A:00B400 ");
    SEND(0x025, 0x01, 0x40, 0, 0, 0, 0, 0, 0); expect("+480 degrees is limited", "0A:01EC09 ");

    /* Short frames must be ignored. */
    vehicle_profiles_init();
    SEND(0x025, 1); SEND(0x127, 0, 0, 0, 0, 0); SEND(0x1D0, 0, 0);
    SEND(0x396, 0, 0x11, 0x11); SEND(0x614, 0, 0, 0); SEND(0x622, 0, 0, 0);
    expect("short frames", "");

    printf("CAN decoding: %d of %d passed\n", count - failed, count);
    return failed != 0;
}
