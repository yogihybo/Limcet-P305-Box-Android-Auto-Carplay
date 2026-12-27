/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#ifndef CP_CODEC_H
#define CP_CODEC_H

#include "cp_buf.h"

/* Turns the phone's sound packets into 16 bit samples, and the microphone's samples into packets. */
typedef enum { CP_PCM, CP_AAC, CP_OPUS } cp_codec;

typedef struct {
    cp_codec codec;
    unsigned rate, channels;
    void *decoder, *packet, *frame;
} cp_decoder;

bool cp_decoder_open(cp_decoder *d, cp_codec codec, unsigned rate, unsigned channels);
/* Appends the samples to `out`. False for a damaged packet. */
bool cp_decode(cp_decoder *d, const uint8_t *data, size_t len, cp_buf *out);
void cp_decoder_close(cp_decoder *d);

typedef struct {
    cp_codec codec; /* CP_PCM or CP_OPUS */
    unsigned channels;
    void *encoder;
} cp_encoder;

bool cp_encoder_open(cp_encoder *e, cp_codec codec, unsigned rate, unsigned channels, unsigned bitrate);
/* One packet of `samples` samples per channel. */
bool cp_encode(cp_encoder *e, const int16_t *data, unsigned samples, cp_buf *out);
void cp_encoder_close(cp_encoder *e);

#endif
