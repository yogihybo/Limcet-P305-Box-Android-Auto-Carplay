/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#ifndef CP_CLOCK_H
#define CP_CLOCK_H

#include "cp_buf.h"

/* Keeps a clock in step with the phone's, so both agree on when a sound is heard. Both sides send each
 * other small questions with the time (NTP, in RTP packets) and answer them. No input or output here.
 * `now` is our own steady time in nanoseconds. */
#define CP_CLOCK_PACKET 32

typedef struct {
    int64_t offset;  /* the phone's time minus ours, nanoseconds */
    bool synced;
    bool asked;      /* a question is on its way */
    uint64_t asked_at; /* its time, which the answer repeats */
    int samples;     /* the best of two answers counts */
    int64_t best_trip, best_offset;
    int64_t trips[8]; /* the last ones; an answer that took longer than all of these isn't used */
    unsigned trip;
} cp_clock;

void cp_clock_init(cp_clock *c, int64_t now, int64_t unix_now);
uint64_t cp_clock_ntp(const cp_clock *c, int64_t now); /* seconds since 1900 in 32.32 bits */
void cp_clock_ask(cp_clock *c, int64_t now, uint8_t out[CP_CLOCK_PACKET]);
/* Takes a packet from the phone. True if `out` is an answer to send back. */
bool cp_clock_heard(cp_clock *c, int64_t now, const uint8_t *data, size_t len, uint8_t out[CP_CLOCK_PACKET]);

#endif
