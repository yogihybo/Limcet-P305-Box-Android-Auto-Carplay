/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#include "iap2_link.h"

#include <stdlib.h>
#include <string.h>

#define HEADER 9
#define SYN 0x80
#define ACK 0x40
#define EAK 0x20 /* names the packets that are missing */
#define RST 0x10
#define HALF 128 /* packet numbers go round after 255 */

#define DETECT_MS 1000
#define DETECT_TRIES 30
#define SYN_MS 500
#define SYN_TRIES 20

static const uint8_t MARKER[6] = {0xff, 0x55, 0x02, 0x00, 0xee, 0x10};

static uint8_t ahead(uint8_t from, uint8_t to) { return (uint8_t)(to - from); }

static uint8_t sum(const uint8_t *p, size_t n) {
    uint8_t s = 0;
    while (n--) s = (uint8_t)(s + *p++);
    return s;
}

/* --- Lists of packets --- */

static iap2_packet *insert(iap2_packets *q, size_t at) {
    if (q->count == q->cap) {
        q->cap = q->cap ? 2 * q->cap : 8;
        iap2_packet *more = realloc(q->items, q->cap * sizeof(*more));
        if (!more) abort();
        q->items = more;
    }
    memmove(q->items + at + 1, q->items + at, (q->count - at) * sizeof(*q->items));
    q->count++;
    memset(&q->items[at], 0, sizeof(*q->items));
    return &q->items[at];
}

/* Takes a packet out of the list. Its data then belongs to the caller. */
static iap2_packet take(iap2_packets *q, size_t at) {
    iap2_packet p = q->items[at];
    q->count--;
    memmove(q->items + at, q->items + at + 1, (q->count - at) * sizeof(*q->items));
    return p;
}

static void clear(iap2_packets *q) {
    for (size_t i = 0; i < q->count; i++) cp_buf_free(&q->items[i].data);
    q->count = 0;
}

/* --- Sending --- */

static void put_packet(iap2_link *l, uint8_t control, uint8_t number, uint8_t session, const cp_buf *data) {
    size_t start = l->out.len, len = data ? HEADER + data->len + 1 : HEADER;
    cp_buf_put(&l->out, "\xff\x5a", 2);
    cp_buf_be(&l->out, len, 2);
    cp_buf_u8(&l->out, control);
    cp_buf_u8(&l->out, number);
    cp_buf_u8(&l->out, l->received);
    cp_buf_u8(&l->out, session);
    cp_buf_u8(&l->out, (uint8_t)-sum(l->out.data + start, HEADER - 1));
    if (data) {
        cp_buf_put(&l->out, data->data, data->len);
        cp_buf_u8(&l->out, (uint8_t)-sum(data->data, data->len));
    }
}

static void acked_now(iap2_link *l) {
    l->unacked = 0;
    l->ack_at = 0;
}

static void send_ack(iap2_link *l) {
    put_packet(l, ACK, l->sent, 0, NULL);
    acked_now(l);
}

static void send_syn(iap2_link *l, uint64_t now) {
    const iap2_params *p = &l->ours;
    const uint8_t sessions[] = {IAP2_CONTROL_SESSION, 0, p->control_version, IAP2_EA_SESSION, 2, 1, IAP2_FILE_SESSION, 1, 2};
    cp_buf b = {0};
    cp_buf_u8(&b, 1);
    cp_buf_u8(&b, p->max_outstanding);
    cp_buf_be(&b, p->max_packet_len, 2);
    cp_buf_be(&b, p->retransmit_ms, 2);
    cp_buf_be(&b, p->ack_ms, 2);
    cp_buf_u8(&b, p->max_retransmits);
    cp_buf_u8(&b, p->max_cumulative_acks);
    cp_buf_put(&b, sessions, sizeof(sessions));
    put_packet(l, SYN, l->sent, 0, &b);
    cp_buf_free(&b);
    l->syn_at = now + SYN_MS;
}

static void die(iap2_link *l, const char *why) {
    if (l->state == IAP2_DEAD) return;
    l->state = IAP2_DEAD;
    l->why_dead = why;
    l->ack_at = l->detect_at = l->syn_at = 0;
    clear(&l->in_flight);
    clear(&l->queue);
}

static size_t max_payload(const iap2_link *l) {
    return l->link.max_packet_len > HEADER + 2 ? l->link.max_packet_len - HEADER - 1u : 1;
}

static void flush(iap2_link *l, uint64_t now) {
    if (l->state != IAP2_NORMAL) return;
    while (l->queue.count && ahead(l->acked, l->sent) < l->link.max_outstanding) {
        iap2_packet p = take(&l->queue, 0);
        size_t max = max_payload(l);
        if (p.data.len > max) { /* the rest goes in the next packet */
            iap2_packet *rest = insert(&l->queue, 0);
            rest->session = p.session;
            cp_buf_put(&rest->data, p.data.data + max, p.data.len - max);
            p.data.len = max;
        }
        p.number = ++l->sent;
        put_packet(l, ACK, p.number, p.session, &p.data);
        acked_now(l);
        if (l->link.max_retransmits && l->link.retransmit_ms) {
            p.deadline = now + l->link.retransmit_ms;
            p.retries = 0;
            *insert(&l->in_flight, l->in_flight.count) = p;
        } else {
            l->acked = l->sent;
            cp_buf_free(&p.data);
        }
    }
}

void iap2_link_send(iap2_link *l, uint8_t session, const uint8_t *data, size_t len, uint64_t now) {
    if (l->state == IAP2_DEAD || !len) return;
    iap2_packet *p = insert(&l->queue, l->queue.count);
    p->session = session;
    cp_buf_put(&p->data, data, len);
    flush(l, now);
}

/* Sends packets again: those named in `missing`, or the overdue ones if it's NULL. */
static void retransmit(iap2_link *l, const uint8_t *missing, size_t count, uint64_t now) {
    bool sent = false;
    for (size_t i = 0; i < l->in_flight.count; i++) {
        iap2_packet *p = &l->in_flight.items[i];
        if (missing ? !memchr(missing, p->number, count) : p->deadline > now) continue;
        if (p->retries >= l->link.max_retransmits) {
            die(l, "a packet was never acknowledged");
            return;
        }
        p->retries++;
        p->deadline = now + l->link.retransmit_ms;
        put_packet(l, ACK, p->number, p->session, &p->data);
        sent = true;
    }
    if (sent) acked_now(l);
}

/* --- Receiving --- */

static void on_syn(iap2_link *l, const uint8_t *d, size_t len, uint8_t number) {
    if (len < 10 || d[0] != 1) return;
    /* In the normal state the phone may still wait for our answer, because that got lost. */
    if (l->state == IAP2_NORMAL && l->synced) {
        if (number != l->received) return;
    } else if (l->state == IAP2_NEGOTIATE || l->state == IAP2_NORMAL) {
        l->link.max_outstanding = d[1] < 1 ? 1 : d[1] > HALF - 1 ? HALF - 1 : d[1];
        l->link.max_packet_len = cp_be16(d + 2);
        l->link.retransmit_ms = cp_be16(d + 4);
        l->link.ack_ms = cp_be16(d + 6);
        l->link.max_retransmits = d[8];
        l->link.max_cumulative_acks = d[9];
        l->received = number;
        l->synced = true;
    } else {
        return;
    }
    send_ack(l);
}

static void on_ack(iap2_link *l, uint8_t number, uint64_t now) {
    if (l->state == IAP2_NEGOTIATE && number == l->sent) {
        l->state = IAP2_NORMAL;
        l->syn_at = 0;
        flush(l, now);
    } else if (l->state == IAP2_NORMAL) {
        uint8_t n = ahead(l->acked, number);
        if (!n || n > ahead(l->acked, l->sent)) return;
        l->acked = number;
        while (n-- && l->in_flight.count) {
            iap2_packet p = take(&l->in_flight, 0);
            cp_buf_free(&p.data);
        }
        flush(l, now);
    }
}

static bool is_early(const iap2_link *l, uint8_t number) {
    for (size_t i = 0; i < l->early.count; i++)
        if (l->early.items[i].number == number) return true;
    return false;
}

static void send_missing(iap2_link *l, uint8_t newest) {
    cp_buf missing = {0};
    for (uint8_t i = 1; i < ahead(l->received, newest); i++) {
        uint8_t number = (uint8_t)(l->received + i);
        if (!is_early(l, number)) cp_buf_u8(&missing, number);
    }
    put_packet(l, ACK | EAK, l->sent, 0, &missing);
    cp_buf_free(&missing);
    acked_now(l);
}

static void received(iap2_link *l, uint8_t number, uint8_t session, const uint8_t *data, size_t len) {
    l->received = number;
    l->unacked++;
    if (session == IAP2_CONTROL_SESSION || session == IAP2_FILE_SESSION) l->deliver(l->ctx, session, data, len);
}

static void on_data(iap2_link *l, uint8_t number, uint8_t session, const uint8_t *data, size_t len, uint64_t now) {
    if (!l->synced) {
        l->received = (uint8_t)(number - 1);
        l->synced = true;
    }
    uint8_t distance = ahead(l->received, number);
    if (!distance || distance >= HALF || distance > l->link.max_outstanding) {
        send_ack(l); /* we had it already */
        return;
    }
    if (distance > 1) {
        if (is_early(l, number)) return;
        uint8_t newest = 0;
        for (size_t i = 0; i < l->early.count; i++) {
            uint8_t d = ahead(l->received, l->early.items[i].number);
            if (d > newest) newest = d;
        }
        iap2_packet *p = insert(&l->early, l->early.count);
        p->number = number;
        p->session = session;
        cp_buf_put(&p->data, data, len);
        /* Each gap is reported once. The phone gives up after a few reports. */
        if (distance > newest + 1) send_missing(l, number);
        return;
    }

    received(l, number, session, data, len);
    for (size_t i = 0; i < l->early.count;) {
        if (l->early.items[i].number != (uint8_t)(l->received + 1)) {
            i++;
            continue;
        }
        iap2_packet p = take(&l->early, i);
        received(l, p.number, p.session, p.data.data, p.data.len);
        cp_buf_free(&p.data);
        i = 0;
    }

    if (!l->link.max_cumulative_acks) return;
    if (l->unacked >= l->link.max_cumulative_acks || !l->link.ack_ms)
        send_ack(l);
    else if (!l->ack_at)
        l->ack_at = now + l->link.ack_ms;
}

/* data is NULL for a packet that is only a header. */
static void on_packet(iap2_link *l, const uint8_t *head, const uint8_t *data, size_t len, uint64_t now) {
    uint8_t control = head[4], number = head[5], ack = head[6];
    if (control & RST) {
        die(l, "the phone reset the link");
        return;
    }
    if (control & SYN && data) on_syn(l, data, len, number);
    if (control & ACK) on_ack(l, ack, now);
    if (control & SYN) return;
    if (control & EAK) {
        if (data && l->state == IAP2_NORMAL) retransmit(l, data, len, now);
        return;
    }
    if (data && l->state == IAP2_NORMAL) on_data(l, number, head[7], data, len, now);
}

void iap2_link_feed(iap2_link *l, const uint8_t *data, size_t len, uint64_t now) {
    if (l->state == IAP2_DEAD) return;
    cp_buf_put(&l->in, data, len);
    if (!l->saw_marker) {
        if (l->in.len < sizeof(MARKER)) return;
        if (memcmp(l->in.data, MARKER, sizeof(MARKER)) != 0) {
            die(l, "the phone doesn't speak iAP2");
            return;
        }
        cp_buf_drop(&l->in, sizeof(MARKER));
        l->saw_marker = true;
        l->state = IAP2_NEGOTIATE;
        l->detect_at = 0;
        send_syn(l, now);
    }
    size_t at = 0;
    while (l->state != IAP2_DEAD && l->in.len - at >= 2) {
        const uint8_t *p = l->in.data + at;
        size_t left = l->in.len - at;
        if (p[0] != 0xff || p[1] != 0x5a) { /* look for the next packet */
            at++;
            continue;
        }
        if (left < HEADER) break;
        size_t n = cp_be16(p + 2);
        if (sum(p, HEADER) || n < HEADER) {
            at++;
            continue;
        }
        if (left < n) break;
        if (n == HEADER)
            on_packet(l, p, NULL, 0, now);
        else if (!sum(p + HEADER, n - HEADER))
            on_packet(l, p, p + HEADER, n - HEADER - 1, now);
        at += n;
    }
    cp_buf_drop(&l->in, at);
}

/* --- The rest --- */

void iap2_link_init(iap2_link *l, void (*deliver)(void *, uint8_t, const uint8_t *, size_t), void *ctx) {
    memset(l, 0, sizeof(*l));
    l->ours = (iap2_params){4, 0xffff, 1500, 100, 5, 2, 1};
    l->link = l->ours;
    l->deliver = deliver;
    l->ctx = ctx;
}

void iap2_link_free(iap2_link *l) {
    clear(&l->in_flight);
    clear(&l->queue);
    clear(&l->early);
    free(l->in_flight.items);
    free(l->queue.items);
    free(l->early.items);
    cp_buf_free(&l->in);
    cp_buf_free(&l->out);
    memset(l, 0, sizeof(*l));
}

void iap2_link_start(iap2_link *l, uint64_t now) {
    if (l->state != IAP2_IDLE) return;
    l->state = IAP2_DETECT;
    cp_buf_put(&l->out, MARKER, sizeof(MARKER));
    l->detect_at = now + DETECT_MS;
}

void iap2_link_start_inside(iap2_link *l, uint64_t now) {
    if (l->state != IAP2_IDLE) return;
    l->ours.retransmit_ms = l->ours.ack_ms = 0;
    l->ours.max_retransmits = l->ours.max_cumulative_acks = 0;
    l->link = l->ours;
    cp_buf_put(&l->out, MARKER, sizeof(MARKER));
    l->saw_marker = true; /* the phone's own is skipped, like anything that isn't a packet */
    l->state = IAP2_NEGOTIATE;
    send_syn(l, now);
}

void iap2_link_closed(iap2_link *l) { die(l, NULL); }

void iap2_link_tick(iap2_link *l, uint64_t now) {
    if (l->state == IAP2_DEAD) return;
    if (l->detect_at && l->detect_at <= now) {
        if (l->detect_tries++ >= DETECT_TRIES) {
            die(l, "no answer from the phone");
            return;
        }
        cp_buf_put(&l->out, MARKER, sizeof(MARKER));
        l->detect_at = now + DETECT_MS;
    }
    if (l->syn_at && l->syn_at <= now) {
        if (l->syn_tries++ >= SYN_TRIES) {
            die(l, "the phone didn't agree on a link");
            return;
        }
        send_syn(l, now);
    }
    if (l->ack_at && l->ack_at <= now) send_ack(l);
    retransmit(l, NULL, 0, now);
}

uint64_t iap2_link_deadline(const iap2_link *l) {
    uint64_t times[3] = {l->detect_at, l->syn_at, l->ack_at}, first = 0;
    for (int i = 0; i < 3; i++)
        if (times[i] && (!first || times[i] < first)) first = times[i];
    for (size_t i = 0; i < l->in_flight.count; i++)
        if (!first || l->in_flight.items[i].deadline < first) first = l->in_flight.items[i].deadline;
    return first;
}
