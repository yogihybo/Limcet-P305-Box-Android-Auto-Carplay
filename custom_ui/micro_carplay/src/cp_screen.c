/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#include "cp_screen.h"

#include "cp_crypto.h"

#include <stdio.h>
#include <string.h>

#define HEADER 128
#define MAX_RECORD (8u << 20)
enum { PICTURE = 0, SETTINGS = 1 };

static const uint8_t START[4] = {0, 0, 0, 1};

void cp_screen_init(cp_screen *s, const uint8_t key[32], void (*video)(void *, const uint8_t *, size_t), void *ctx) {
    memset(s, 0, sizeof(*s));
    memcpy(s->key, key, 32);
    s->video = video;
    s->ctx = ctx;
}

void cp_screen_free(cp_screen *s) {
    cp_buf_free(&s->in);
    cp_wipe(s, sizeof(*s));
}

/* Pictures come as parts with their length in front. Decoders want a start code there, which is just as
 * long, so it can be done in place. False if the lengths make no sense. */
static bool to_start_codes(uint8_t *p, size_t len) {
    for (int change = 0; change < 2; change++) { /* look at all of it first */
        size_t at = 0;
        while (len - at >= 4) {
            size_t n = (size_t)p[at] << 24 | (size_t)p[at + 1] << 16 | (size_t)p[at + 2] << 8 | p[at + 3];
            if (!n || n > len - at - 4) break;
            if (change) memcpy(p + at, START, 4);
            at += 4 + n;
        }
        if (at != len) return len >= 4 && memcmp(p, START, 4) == 0; /* perhaps it has them already */
    }
    return true;
}

/* The decoder's settings: an "avcC" atom, with or without its header. */
static bool settings(cp_screen *s, const uint8_t *p, size_t len) {
    const uint8_t *atom = len > 8 ? memmem(p + 4, len - 4, "avcC", 4) : NULL;
    if (atom) {
        len -= (size_t)(atom + 4 - p);
        p = atom + 4;
    }
    if (len < 7 || p[0] != 1 || (p[4] & 3) != 3) return false;
    cp_buf out = {0};
    size_t at = 5;
    bool ok = true;
    for (int list = 0; ok && list < 2; list++) { /* first the SPS, then the PPS */
        size_t count = at < len ? (list ? p[at] : p[at] & 0x1fu) : 0;
        at++;
        ok = count > 0;
        while (ok && count--) {
            size_t n = len >= at + 2 ? cp_be16(p + at) : 0;
            at += 2;
            ok = n && n <= len - at;
            if (!ok) break;
            cp_buf_put(&out, START, 4);
            cp_buf_put(&out, p + at, n);
            at += n;
        }
    }
    if (ok) s->video(s->ctx, out.data, out.len);
    cp_buf_free(&out);
    return ok;
}

static void picture(cp_screen *s, const uint8_t *head, uint8_t *body, size_t len) {
    if (len < CP_TAG_LEN) return; /* nothing in it */
    uint8_t nonce[12];
    cp_nonce_counter(nonce, s->count);
    if (!cp_chacha_open(body, s->key, nonce, body, len, head, HEADER)) {
        if (!s->refused++) fprintf(stderr, "[cp] a picture that can't be decrypted\n");
        return;
    }
    s->count++;
    len -= CP_TAG_LEN;
    if (!to_start_codes(body, len))
        fprintf(stderr, "[cp] a picture that isn't valid (%zu bytes)\n", len); /* the next one may be */
    else if (len)
        s->video(s->ctx, body, len);
}

bool cp_screen_run(cp_screen *s) {
    size_t at = 0;
    bool ok = true;
    while (ok && s->in.len - at >= HEADER) {
        uint8_t *p = s->in.data + at;
        size_t len = (size_t)p[0] | (size_t)p[1] << 8 | (size_t)p[2] << 16 | (size_t)p[3] << 24;
        if (len > MAX_RECORD) {
            fprintf(stderr, "[cp] a video record of %zu bytes can't be right\n", len);
            ok = false;
            break;
        }
        if (s->in.len - at < HEADER + len) break;
        if (p[4] == SETTINGS && !settings(s, p + HEADER, len)) {
            fprintf(stderr, "[cp] video that isn't H.264\n");
            ok = false;
        }
        if (p[4] == PICTURE) picture(s, p, p + HEADER, len);
        at += HEADER + len;
    }
    cp_buf_drop(&s->in, at);
    return ok;
}
