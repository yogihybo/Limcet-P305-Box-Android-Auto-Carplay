/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#ifndef IAP2_LINK_H
#define IAP2_LINK_H

#include "cp_buf.h"

/* The link layer of iAP2, Apple's protocol for accessories: numbered packets that are acknowledged and
 * sent again when lost. It does no input or output itself, so it can be tested without a phone: give it
 * what was received and the time, and send what it leaves in `out`. */

enum { IAP2_CONTROL_SESSION = 10, IAP2_EA_SESSION = 11, IAP2_FILE_SESSION = 12 };

typedef enum { IAP2_IDLE, IAP2_DETECT, IAP2_NEGOTIATE, IAP2_NORMAL, IAP2_DEAD } iap2_state;

typedef struct {
    uint8_t max_outstanding;
    uint16_t max_packet_len;
    uint16_t retransmit_ms;
    uint16_t ack_ms;
    uint8_t max_retransmits;
    uint8_t max_cumulative_acks;
    uint8_t control_version; /* of the control session */
} iap2_params;

typedef struct {
    uint8_t number;
    uint8_t session;
    uint8_t retries;
    uint64_t deadline;
    cp_buf data;
} iap2_packet;

typedef struct {
    iap2_packet *items;
    size_t count, cap;
} iap2_packets;

typedef struct {
    iap2_state state;
    const char *why_dead; /* NULL if the connection was just closed */
    iap2_params ours, link; /* what we offer, and what the phone chose */

    bool saw_marker;
    cp_buf in;

    uint8_t sent, acked;
    iap2_packets in_flight, queue;

    uint8_t received;
    bool synced;
    iap2_packets early; /* came before a packet that is still missing */
    unsigned unacked;

    /* Times in milliseconds, 0 for none. */
    uint64_t ack_at, detect_at, syn_at;
    unsigned detect_tries, syn_tries;

    cp_buf out;
    void (*deliver)(void *ctx, uint8_t session, const uint8_t *data, size_t len);
    void *ctx;
} iap2_link;

void iap2_link_init(iap2_link *l, void (*deliver)(void *, uint8_t, const uint8_t *, size_t), void *ctx);
void iap2_link_free(iap2_link *l);
/* now is a time in milliseconds, and more than 0. */
void iap2_link_start(iap2_link *l, uint64_t now);
/* The same inside a CarPlay session: goes straight on, without waiting for the phone's greeting. The
 * connection below never loses anything, so nothing is acknowledged or sent again. */
void iap2_link_start_inside(iap2_link *l, uint64_t now);
void iap2_link_feed(iap2_link *l, const uint8_t *data, size_t len, uint64_t now);
void iap2_link_closed(iap2_link *l);
void iap2_link_tick(iap2_link *l, uint64_t now);
uint64_t iap2_link_deadline(const iap2_link *l); /* when to call tick at the latest, 0 for never */
void iap2_link_send(iap2_link *l, uint8_t session, const uint8_t *data, size_t len, uint64_t now);

#endif
