/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#ifndef CP_BUF_H
#define CP_BUF_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* A growing byte buffer. All zero is an empty one. Running out of memory ends the program. */
typedef struct {
    uint8_t *data;
    size_t len;
    size_t cap;
} cp_buf;

void *cp_alloc(size_t size); /* zeroed, never NULL */
void cp_buf_free(cp_buf *b);
void cp_buf_clear(cp_buf *b);
uint8_t *cp_buf_grow(cp_buf *b, size_t n); /* n more bytes at the end, returns where they start */
void cp_buf_put(cp_buf *b, const void *data, size_t n);
void cp_buf_str(cp_buf *b, const char *s); /* without the final zero */
void cp_buf_u8(cp_buf *b, uint8_t v);
void cp_buf_be(cp_buf *b, uint64_t v, size_t size); /* the low `size` bytes, highest first */
void cp_buf_drop(cp_buf *b, size_t n);              /* removes n bytes from the front */

static inline uint16_t cp_be16(const uint8_t *p) { return (uint16_t)(p[0] << 8 | p[1]); }

#endif
