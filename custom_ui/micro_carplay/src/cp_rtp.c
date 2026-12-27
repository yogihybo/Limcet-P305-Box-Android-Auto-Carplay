/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#include "cp_rtp.h"

#include "cp_crypto.h"

#include <stdio.h>
#include <string.h>

#define HEADER 12
#define TAIL (CP_TAG_LEN + 8) /* the tag, and the number used for the encryption */
#define ASK_TIMES 3
#define ASK_AGAIN_MS 100
#define ASK_MAX 64

void cp_rtp_init(cp_rtp *r, const uint8_t key[32]) {
    memset(r, 0, sizeof(*r));
    memcpy(r->key, key, 32);
}

static void drop_missing(cp_rtp *r, size_t i) {
    r->missing_count--;
    memmove(&r->missing[i], &r->missing[i + 1], (r->missing_count - i) * sizeof(r->missing[0]));
}

static void add_missing(cp_rtp *r, uint16_t number) {
    const size_t room = sizeof(r->missing) / sizeof(r->missing[0]);
    if (r->missing_count == room) drop_missing(r, 0);
    size_t i = 0;
    while (i < r->missing_count && r->missing[i].number < number) i++;
    if (i == r->missing_count || r->missing[i].number != number) {
        memmove(&r->missing[i + 1], &r->missing[i], (r->missing_count - i) * sizeof(r->missing[0]));
        r->missing_count++;
    }
    r->missing[i].number = number;
    r->missing[i].asked = 0;
}

static void check_number(cp_rtp *r, uint16_t number) {
    int gap = r->started ? (int16_t)(number - r->next) : 0;
    if (gap < 0) return; /* late */
    if (gap > ASK_MAX) gap = ASK_MAX;
    for (; gap > 0; gap--) add_missing(r, (uint16_t)(number - gap));
    r->next = (uint16_t)(number + 1);
}

bool cp_rtp_open(cp_rtp *r, const uint8_t *data, size_t len, bool again, cp_rtp_packet *out) {
    memset(out, 0, sizeof(*out));
    if (len < HEADER + TAIL || (again && !r->started)) return false;
    const uint8_t *tail = data + len - 8;
    uint64_t count = 0;
    for (int i = 7; i >= 0; i--) count = count << 8 | tail[i];
    uint8_t nonce[12];
    cp_nonce_counter(nonce, count);
    size_t sealed = len - HEADER - 8;
    if (!cp_chacha_open(cp_buf_grow(&out->data, sealed), r->key, nonce, data + HEADER, sealed, data + 4, 8)) {
        cp_buf_free(&out->data);
        return false;
    }
    out->data.len = sealed - CP_TAG_LEN;
    out->number = cp_be16(data + 2);
    out->sample = (uint32_t)cp_be16(data + 4) << 16 | cp_be16(data + 6);
    if (!again) check_number(r, out->number);
    for (size_t i = 0; i < r->missing_count; i++) {
        if (r->missing[i].number != out->number) continue;
        drop_missing(r, i);
        break;
    }
    r->started = true;
    return true;
}

size_t cp_rtp_missing(cp_rtp *r, uint64_t now, cp_rtp_run runs[CP_RTP_RUNS]) {
    bool retry = !r->asked_at || now - r->asked_at >= ASK_AGAIN_MS;
    size_t count = 0;
    for (size_t i = 0; i < r->missing_count;) {
        if (r->missing[i].asked >= ASK_TIMES && retry) {
            drop_missing(r, i); /* it won't come */
            continue;
        }
        uint16_t number = r->missing[i].number;
        bool joins = count && (uint16_t)(runs[count - 1].first + runs[count - 1].count) == number;
        if ((!r->missing[i].asked || retry) && (joins || count < CP_RTP_RUNS)) {
            r->missing[i].asked++;
            if (joins)
                runs[count - 1].count++;
            else
                runs[count++] = (cp_rtp_run){number, 1};
        }
        i++;
    }
    if (count) r->asked_at = now;
    return count;
}

void cp_rtp_ask(uint8_t out[CP_RTP_ASK_LEN], cp_rtp_run run) {
    const uint8_t text[CP_RTP_ASK_LEN] = {0x80, 0xd5, 0, 1, (uint8_t)(run.first >> 8), (uint8_t)run.first,
                                          (uint8_t)(run.count >> 8), (uint8_t)run.count};
    memcpy(out, text, sizeof(text));
}

const uint8_t *cp_rtp_answer(const uint8_t *data, size_t *len) {
    if (*len <= 4 + HEADER + TAIL || data[1] != 0xd6) return NULL;
    *len -= 4;
    return data + 4;
}

/* --- Waiting to be played --- */

void cp_queue_free(cp_queue *q) {
    for (size_t i = 0; i < q->count; i++) cp_buf_free(&q->items[i].data);
    memset(q, 0, sizeof(*q));
}

void cp_queue_put(cp_queue *q, cp_rtp_packet *p) {
    const size_t room = sizeof(q->items) / sizeof(q->items[0]);
    if (!q->started) {
        q->started = true;
        q->next = p->number;
    }
    int16_t place = (int16_t)(p->number - q->next);
    if (place < 0) { /* too late */
        cp_buf_free(&p->data);
        return;
    }
    size_t i = q->count;
    while (i && (int16_t)(q->items[i - 1].number - q->next) > place) i--;
    if (i && q->items[i - 1].number == p->number) { /* twice */
        cp_buf_free(&p->data);
        return;
    }
    if (q->count == room) { /* nobody plays them: forget the oldest */
        cp_rtp_packet old;
        cp_queue_take(q, &old);
        cp_buf_free(&old.data);
        if (i) i--;
    }
    memmove(&q->items[i + 1], &q->items[i], (q->count - i) * sizeof(q->items[0]));
    q->items[i] = *p;
    q->count++;
}

size_t cp_queue_gap(const cp_queue *q) { return q->count ? (uint16_t)(q->items[0].number - q->next) : 0; }

bool cp_queue_take(cp_queue *q, cp_rtp_packet *out) {
    if (!q->count) return false;
    *out = q->items[0];
    q->count--;
    memmove(&q->items[0], &q->items[1], q->count * sizeof(q->items[0]));
    q->next = (uint16_t)(out->number + 1);
    return true;
}

/* --- The microphone --- */

void cp_rtp_seal(cp_rtp_sender *s, const uint8_t *data, size_t len, uint32_t samples, cp_buf *out) {
    uint8_t nonce[12];
    size_t start = out->len;
    cp_buf_u8(out, 0x80);
    cp_buf_u8(out, s->type & 0x7f);
    cp_buf_be(out, s->number++, 2);
    cp_buf_be(out, s->sample, 4);
    cp_buf_be(out, 0, 4);
    cp_nonce_counter(nonce, s->count);
    uint8_t *at = cp_buf_grow(out, len + CP_TAG_LEN);
    cp_chacha_seal(at, s->key, nonce, data, len, out->data + start + 4, 8);
    cp_buf_put(out, nonce + 4, 8);
    s->sample += samples;
    s->count++;
}
