/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#include "iap2_msg.h"

#include <string.h>

static void set_len(cp_buf *b, size_t mark, size_t at) {
    size_t n = b->len - mark;
    b->data[mark + at] = (uint8_t)(n >> 8);
    b->data[mark + at + 1] = (uint8_t)n;
}

size_t iap2_msg_begin(cp_buf *b, uint16_t id) {
    size_t mark = b->len;
    cp_buf_put(b, "\x40\x40\0\0", 4);
    cp_buf_be(b, id, 2);
    return mark;
}

void iap2_msg_end(cp_buf *b, size_t mark) { set_len(b, mark, 2); }

size_t iap2_group_begin(cp_buf *b, uint16_t id) {
    size_t mark = b->len;
    cp_buf_be(b, 0, 2);
    cp_buf_be(b, id, 2);
    return mark;
}

void iap2_group_end(cp_buf *b, size_t mark) { set_len(b, mark, 0); }

void iap2_put(cp_buf *b, uint16_t id, const void *data, size_t len) {
    cp_buf_be(b, len + 4, 2);
    cp_buf_be(b, id, 2);
    cp_buf_put(b, data, len);
}

void iap2_put_flag(cp_buf *b, uint16_t id) { iap2_put(b, id, NULL, 0); }
void iap2_put_u8(cp_buf *b, uint16_t id, uint8_t v) { iap2_put(b, id, &v, 1); }

void iap2_put_u16(cp_buf *b, uint16_t id, uint16_t v) {
    size_t mark = iap2_group_begin(b, id);
    cp_buf_be(b, v, 2);
    iap2_group_end(b, mark);
}

void iap2_put_u32(cp_buf *b, uint16_t id, uint32_t v) {
    size_t mark = iap2_group_begin(b, id);
    cp_buf_be(b, v, 4);
    iap2_group_end(b, mark);
}

void iap2_put_text(cp_buf *b, uint16_t id, const char *s) { iap2_put(b, id, s, strlen(s) + 1); }

bool iap2_msg_take(cp_buf *in, cp_buf *msg) {
    for (;;) {
        size_t at = 0;
        while (at + 1 < in->len && (in->data[at] != 0x40 || in->data[at + 1] != 0x40)) at++;
        cp_buf_drop(in, at);
        if (in->len < 6) return false;
        size_t n = cp_be16(in->data + 2);
        if (n < 6) {
            cp_buf_drop(in, 1);
            continue;
        }
        if (in->len < n) return false;
        cp_buf_clear(msg);
        cp_buf_put(msg, in->data, n);
        cp_buf_drop(in, n);
        return true;
    }
}

uint16_t iap2_msg_id(const cp_buf *msg) { return cp_be16(msg->data + 4); }

bool iap2_param(const uint8_t *p, size_t len, uint16_t id, const uint8_t **value, size_t *value_len) {
    while (len >= 4) {
        size_t n = cp_be16(p);
        if (n < 4 || n > len) return false;
        if (cp_be16(p + 2) == id) {
            *value = p + 4;
            *value_len = n - 4;
            return true;
        }
        p += n;
        len -= n;
    }
    return false;
}
