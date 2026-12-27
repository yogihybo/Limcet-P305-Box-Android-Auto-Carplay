/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#include "cp_tlv8.h"

/* The type of the last item, or -1 if the message is empty. */
static int last_type(const cp_buf *b) {
    int type = -1;
    for (size_t p = 0; p + 2 <= b->len; p += 2 + (size_t)b->data[p + 1]) type = b->data[p];
    return type;
}

void cp_tlv8_put(cp_buf *out, uint8_t type, const void *value, size_t len) {
    /* Two items of one type in a row would look like one value in pieces. */
    if (last_type(out) == type) cp_buf_put(out, "\xff\x00", 2);
    size_t off = 0;
    do {
        size_t n = len - off < 255 ? len - off : 255;
        cp_buf_u8(out, type);
        cp_buf_u8(out, (uint8_t)n);
        if (n) cp_buf_put(out, (const uint8_t *)value + off, n);
        off += n;
    } while (off < len);
}

bool cp_tlv8_get(cp_buf *value, const uint8_t *msg, size_t len, uint8_t type) {
    bool found = false, more = false;
    cp_buf_clear(value);
    for (size_t p = 0; p + 2 <= len;) {
        size_t n = msg[p + 1], have = len - p - 2;
        if (msg[p] == type) {
            if (!more) cp_buf_clear(value);
            cp_buf_put(value, msg + p + 2, n < have ? n : have);
            found = true;
            more = n == 255;
        } else {
            more = false;
        }
        p += 2 + n;
    }
    return found;
}
