/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#include "cp_tunnel.h"

#include <string.h>

#define HEADER 32
#define MAX_PACKAGE (4u << 20)

bool cp_tunnel_take(cp_buf *in, cp_buf *out) {
    size_t at = 0;
    bool ok = true;
    while (in->len - at >= HEADER) {
        const uint8_t *p = in->data + at;
        size_t n = (size_t)p[0] << 24 | (size_t)p[1] << 16 | (size_t)p[2] << 8 | p[3];
        ok = n >= HEADER && n <= MAX_PACKAGE;
        if (!ok || in->len - at < n) break;
        if (memcmp(p + 16, "comm", 4) == 0) cp_buf_put(out, p + HEADER, n - HEADER);
        at += n;
    }
    cp_buf_drop(in, at);
    return ok;
}
