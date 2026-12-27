/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#ifndef CP_SCREEN_H
#define CP_SCREEN_H

#include "cp_buf.h"

/* The video connection: records of a 128 byte header and one encrypted H.264 picture, or the decoder's
 * settings. Gives the video in the form decoders take ("Annex B"). No input or output here. */
typedef struct {
    uint8_t key[32];
    uint64_t count;
    unsigned refused; /* pictures that couldn't be decrypted */
    cp_buf in;
    void (*video)(void *ctx, const uint8_t *data, size_t len);
    void *ctx;
} cp_screen;

void cp_screen_init(cp_screen *s, const uint8_t key[32], void (*video)(void *, const uint8_t *, size_t), void *ctx);
void cp_screen_free(cp_screen *s);
/* Handles the whole records in `in`, and leaves a partial one. False if the stream is no use any more. */
bool cp_screen_run(cp_screen *s);

#endif
