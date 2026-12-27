/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#ifndef CP_TLV8_H
#define CP_TLV8_H

#include "cp_buf.h"

/* The message format of Apple's pairing: type, length, value, with values over 255 bytes in pieces. */
enum {
    CP_TLV_IDENTIFIER = 0x01,
    CP_TLV_SALT = 0x02,
    CP_TLV_PUBLIC_KEY = 0x03,
    CP_TLV_PROOF = 0x04,
    CP_TLV_ENCRYPTED_DATA = 0x05,
    CP_TLV_STATE = 0x06,
    CP_TLV_ERROR = 0x07,
    CP_TLV_SIGNATURE = 0x0a,
};

/* Adds one item to a message made only with this function. */
void cp_tlv8_put(cp_buf *out, uint8_t type, const void *value, size_t len);
/* Puts the value of the last item of this type into `value`. False if there's none. */
bool cp_tlv8_get(cp_buf *value, const uint8_t *msg, size_t len, uint8_t type);

#endif
