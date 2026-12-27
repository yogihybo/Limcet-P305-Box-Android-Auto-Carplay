/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#ifndef IAP2_MSG_H
#define IAP2_MSG_H

#include "cp_buf.h"

/* The messages of iAP2's control session: a number and a list of parameters. A parameter can hold a
 * list of parameters itself. */
enum {
    IAP2_START_IDENTIFICATION = 0x1d00,
    IAP2_IDENTIFICATION = 0x1d01,
    IAP2_IDENTIFICATION_ACCEPTED = 0x1d02,
    IAP2_IDENTIFICATION_REJECTED = 0x1d03,
    IAP2_CARPLAY_AVAILABILITY = 0x4300,
    IAP2_CARPLAY_START_SESSION = 0x4301,
    IAP2_REQUEST_WIFI_CONFIG = 0x5702,
    IAP2_WIFI_CONFIG = 0x5703,
    IAP2_REQUEST_CERTIFICATE = 0xaa00,
    IAP2_CERTIFICATE = 0xaa01,
    IAP2_REQUEST_CHALLENGE = 0xaa02,
    IAP2_CHALLENGE_RESPONSE = 0xaa03,
    IAP2_AUTH_FAILED = 0xaa04,
    IAP2_AUTH_SUCCEEDED = 0xaa05,
};

/* Writing. begin returns a mark; end with the same mark fills in the length. */
size_t iap2_msg_begin(cp_buf *b, uint16_t id);
void iap2_msg_end(cp_buf *b, size_t mark);
size_t iap2_group_begin(cp_buf *b, uint16_t id);
void iap2_group_end(cp_buf *b, size_t mark);
void iap2_put(cp_buf *b, uint16_t id, const void *data, size_t len);
void iap2_put_flag(cp_buf *b, uint16_t id); /* being there is what it means */
void iap2_put_u8(cp_buf *b, uint16_t id, uint8_t v);
void iap2_put_u16(cp_buf *b, uint16_t id, uint16_t v);
void iap2_put_u32(cp_buf *b, uint16_t id, uint32_t v);
void iap2_put_text(cp_buf *b, uint16_t id, const char *s);

/* Reading. Takes the next whole message from the front of `in`. False if there's none yet. */
bool iap2_msg_take(cp_buf *in, cp_buf *msg);
uint16_t iap2_msg_id(const cp_buf *msg);
/* The first parameter with this number. params is a message's parameters or a group's content. */
bool iap2_param(const uint8_t *params, size_t len, uint16_t id, const uint8_t **value, size_t *value_len);
static inline const uint8_t *iap2_params_of(const cp_buf *msg, size_t *len) {
    *len = msg->len - 6;
    return msg->data + 6;
}

#endif
