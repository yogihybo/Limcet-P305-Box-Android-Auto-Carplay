/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#include "cp_clock.h"

#include <stdio.h>
#include <string.h>

enum { ASK = 210, ANSWER = 211 };
#define SECOND 1000000000ll
#define SINCE_1900 2208988800ll /* seconds, at the start of 1970 */
#define BIG_STEP (SECOND * 128 / 1000)
#define NEVER INT64_MAX

static uint64_t to_ntp(int64_t ns) {
    if (ns < 0) ns = 0;
    return (uint64_t)(ns / SECOND) << 32 | ((uint64_t)(ns % SECOND) << 32) / SECOND;
}

/* The difference of two times, in nanoseconds. */
static int64_t between(uint64_t from, uint64_t to) {
    int64_t d = (int64_t)(to - from), part = d & 0xffffffff;
    return (d - part) / (1ll << 32) * SECOND + (int64_t)((uint64_t)part * (uint64_t)SECOND >> 32);
}

static uint64_t read_time(const uint8_t *p) {
    uint64_t v = 0;
    for (int i = 0; i < 8; i++) v = v << 8 | p[i];
    return v;
}

static void write_time(uint8_t *p, uint64_t v) {
    for (int i = 0; i < 8; i++) p[i] = (uint8_t)(v >> (56 - 8 * i));
}

static void forget_trips(cp_clock *c) {
    for (int i = 0; i < 8; i++) c->trips[i] = NEVER;
    c->trip = 0;
}

void cp_clock_init(cp_clock *c, int64_t now, int64_t unix_now) {
    memset(c, 0, sizeof(*c));
    c->offset = unix_now + SINCE_1900 * SECOND - now;
    c->best_trip = NEVER;
    forget_trips(c);
}

uint64_t cp_clock_ntp(const cp_clock *c, int64_t now) { return to_ntp(now + c->offset); }

static void header(uint8_t *out, uint8_t type) {
    memset(out, 0, CP_CLOCK_PACKET);
    out[0] = 0x80;
    out[1] = type;
    out[3] = 7;
}

void cp_clock_ask(cp_clock *c, int64_t now, uint8_t out[CP_CLOCK_PACKET]) {
    header(out, ASK);
    c->asked = true;
    c->asked_at = cp_clock_ntp(c, now);
    write_time(out + 24, c->asked_at);
}

static void apply(cp_clock *c, int64_t offset) {
    bool step = !c->synced || offset > BIG_STEP || offset < -BIG_STEP;
    c->offset += step ? offset : offset / 8;
    if (!step) return;
    printf("[cp] our clock %s the phone's\n", c->synced ? "jumped to" : "follows");
    c->synced = true;
    c->asked = false;
    forget_trips(c);
}

/* t1: we asked, t2: the phone got it, t3: the phone answered, t4: we got that */
static void answered(cp_clock *c, uint64_t t1, uint64_t t2, uint64_t t3, uint64_t t4) {
    if (!c->asked || t1 != c->asked_at) return;
    c->asked = false;
    int64_t trip = between(t1, t4) - between(t2, t3);
    if (trip < 0) return;
    if (trip < c->best_trip) {
        c->best_trip = trip;
        c->best_offset = between(t1, t2) / 2 + between(t4, t3) / 2;
    }
    if (++c->samples < 2) return;
    bool use = true;
    for (int i = 0; i < 8; i++) use = use && c->best_trip <= c->trips[i];
    c->trips[c->trip++ % 8] = c->best_trip;
    c->samples = 0;
    c->best_trip = NEVER;
    if (use) apply(c, c->best_offset);
}

bool cp_clock_heard(cp_clock *c, int64_t now, const uint8_t *data, size_t len, uint8_t out[CP_CLOCK_PACKET]) {
    if (len < CP_CLOCK_PACKET) return false;
    uint64_t t = cp_clock_ntp(c, now);
    if (data[1] == ANSWER) answered(c, read_time(data + 8), read_time(data + 16), read_time(data + 24), t);
    if (data[1] != ASK) return false;
    header(out, ANSWER);
    memcpy(out + 8, data + 24, 8);
    write_time(out + 16, t);
    write_time(out + 24, t);
    return true;
}
