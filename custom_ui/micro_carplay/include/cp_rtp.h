/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#ifndef CP_RTP_H
#define CP_RTP_H

#include "cp_buf.h"

/* Sound packets (RTP over UDP, each one encrypted), in both directions. No input or output here. */

typedef struct {
    uint16_t number;
    uint32_t sample; /* the time, in samples */
    cp_buf data;
} cp_rtp_packet;

typedef struct {
    uint8_t key[32];
    bool started;
    uint16_t next; /* the number expected next */
    struct {
        uint16_t number;
        uint8_t asked; /* times */
    } missing[256];
    size_t missing_count;
    uint64_t asked_at; /* milliseconds, 0 for never */
} cp_rtp;

void cp_rtp_init(cp_rtp *r, const uint8_t key[32]);
/* False if it isn't from the phone. `again` is for one that was asked for again. */
bool cp_rtp_open(cp_rtp *r, const uint8_t *data, size_t len, bool again, cp_rtp_packet *out);

/* Lost packets to ask for now: runs of packets that follow each other. Each is asked for up to three
 * times, 100 ms apart. Returns the number of runs. */
typedef struct {
    uint16_t first, count;
} cp_rtp_run;
#define CP_RTP_RUNS 64
size_t cp_rtp_missing(cp_rtp *r, uint64_t now, cp_rtp_run runs[CP_RTP_RUNS]);
#define CP_RTP_ASK_LEN 8
void cp_rtp_ask(uint8_t out[CP_RTP_ASK_LEN], cp_rtp_run run);
/* The packet inside an answer to that, or NULL. */
const uint8_t *cp_rtp_answer(const uint8_t *data, size_t *len);

/* Packets that wait to be played, sorted by number. */
typedef struct {
    cp_rtp_packet items[512];
    size_t count;
    bool started;
    uint16_t next; /* the number to play next */
} cp_queue;

void cp_queue_free(cp_queue *q);
void cp_queue_put(cp_queue *q, cp_rtp_packet *p); /* takes over its data */
/* How many are missing before the first one in the queue. */
size_t cp_queue_gap(const cp_queue *q);
bool cp_queue_take(cp_queue *q, cp_rtp_packet *out); /* the first one, whatever is missing before it */

/* The microphone. */
typedef struct {
    uint8_t key[32];
    uint8_t type;
    uint16_t number;
    uint32_t sample;
    uint64_t count;
} cp_rtp_sender;
void cp_rtp_seal(cp_rtp_sender *s, const uint8_t *data, size_t len, uint32_t samples, cp_buf *out);

#endif
