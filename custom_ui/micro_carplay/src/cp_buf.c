/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#include "cp_buf.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void *checked(void *p) {
    if (!p) {
        fputs("[cp] out of memory\n", stderr);
        abort();
    }
    return p;
}

void *cp_alloc(size_t size) { return checked(calloc(1, size ? size : 1)); }

void cp_buf_free(cp_buf *b) {
    free(b->data);
    memset(b, 0, sizeof(*b));
}

void cp_buf_clear(cp_buf *b) { b->len = 0; }

uint8_t *cp_buf_grow(cp_buf *b, size_t n) {
    if (n > SIZE_MAX / 2 - b->len) checked(NULL);
    if (b->len + n > b->cap || !b->data) {
        size_t cap = b->cap ? b->cap : 64;
        while (cap < b->len + n) cap *= 2;
        b->data = checked(realloc(b->data, cap));
        b->cap = cap;
    }
    uint8_t *at = b->data + b->len;
    b->len += n;
    return at;
}

void cp_buf_put(cp_buf *b, const void *data, size_t n) {
    if (n) memcpy(cp_buf_grow(b, n), data, n);
}

void cp_buf_str(cp_buf *b, const char *s) { cp_buf_put(b, s, strlen(s)); }

void cp_buf_u8(cp_buf *b, uint8_t v) { *cp_buf_grow(b, 1) = v; }

void cp_buf_be(cp_buf *b, uint64_t v, size_t size) {
    uint8_t *at = cp_buf_grow(b, size);
    for (size_t i = 0; i < size; i++) at[i] = (uint8_t)(v >> (8 * (size - 1 - i)));
}

void cp_buf_drop(cp_buf *b, size_t n) {
    if (n >= b->len) {
        b->len = 0;
    } else if (n) {
        memmove(b->data, b->data + n, b->len - n);
        b->len -= n;
    }
}
