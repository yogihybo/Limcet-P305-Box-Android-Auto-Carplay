/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#include "cp_codec.h"

#include <libavcodec/avcodec.h>
#include <math.h>
#include <opus/opus.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define OPUS_FRAMES 5760 /* the longest packet: 120 ms */

static bool open_aac(cp_decoder *d) {
    static const unsigned rates[] = {96000, 88200, 64000, 48000, 44100, 32000, 24000, 22050, 16000};
    unsigned index = 0;
    while (index < 8 && rates[index] != d->rate) index++;
    unsigned config = 2u << 11 | index << 7 | d->channels << 3; /* AAC-LC */
    AVCodecContext *c = avcodec_alloc_context3(avcodec_find_decoder(AV_CODEC_ID_AAC));
    d->decoder = c;
    d->packet = av_packet_alloc();
    d->frame = av_frame_alloc();
    if (!c || !d->packet || !d->frame) return false;
    c->extradata = av_mallocz(2 + AV_INPUT_BUFFER_PADDING_SIZE);
    if (!c->extradata) return false;
    c->extradata[0] = (uint8_t)(config >> 8);
    c->extradata[1] = (uint8_t)config;
    c->extradata_size = 2;
    c->sample_rate = (int)d->rate;
    return avcodec_open2(c, NULL, NULL) == 0;
}

bool cp_decoder_open(cp_decoder *d, cp_codec codec, unsigned rate, unsigned channels) {
    int error = 0;
    memset(d, 0, sizeof(*d));
    d->codec = codec;
    d->rate = rate;
    d->channels = channels;
    bool ok = channels == 1 || channels == 2;
    if (ok && codec == CP_AAC) {
        av_log_set_level(AV_LOG_QUIET);
        ok = open_aac(d);
    } else if (ok && codec == CP_OPUS) {
        d->decoder = opus_decoder_create((opus_int32)rate, (int)channels, &error);
        ok = d->decoder && error == OPUS_OK;
    }
    if (!ok) cp_decoder_close(d);
    return ok;
}

void cp_decoder_close(cp_decoder *d) {
    if (d->codec == CP_AAC) {
        AVCodecContext *c = d->decoder;
        AVPacket *p = d->packet;
        AVFrame *f = d->frame;
        avcodec_free_context(&c);
        av_packet_free(&p);
        av_frame_free(&f);
    } else if (d->codec == CP_OPUS && d->decoder) {
        opus_decoder_destroy(d->decoder);
    }
    memset(d, 0, sizeof(*d));
}

static int16_t sample(float v) {
    v *= 32768.0f;
    return v >= 32767.0f ? 32767 : v <= -32768.0f ? -32768 : (int16_t)lrintf(v);
}

static bool decode_aac(cp_decoder *d, const uint8_t *data, size_t len, cp_buf *out) {
    AVPacket *p = d->packet;
    AVFrame *f = d->frame;
    if (av_new_packet(p, (int)len) != 0) return false;
    memcpy(p->data, data, len);
    bool ok = avcodec_send_packet(d->decoder, p) == 0;
    av_packet_unref(p);
    while (ok && avcodec_receive_frame(d->decoder, f) == 0) {
        size_t n = (size_t)f->nb_samples, channels = (size_t)f->ch_layout.nb_channels;
        ok = f->format == AV_SAMPLE_FMT_FLTP && channels > 0;
        if (!ok) break;
        int16_t *to = (int16_t *)(void *)cp_buf_grow(out, n * d->channels * 2);
        for (size_t c = 0; c < d->channels; c++) {
            const float *from = (const float *)(const void *)f->extended_data[c < channels ? c : 0];
            for (size_t i = 0; i < n; i++) to[i * d->channels + c] = sample(from[i]);
        }
        av_frame_unref(f);
    }
    return ok;
}

bool cp_decode(cp_decoder *d, const uint8_t *data, size_t len, cp_buf *out) {
    if (!len || len > 1 << 16 || out->len % 2) return false;
    if (d->codec == CP_AAC) return decode_aac(d, data, len, out);
    if (d->codec == CP_OPUS) {
        size_t start = out->len, frame = 2 * d->channels;
        int16_t *to = (int16_t *)(void *)cp_buf_grow(out, OPUS_FRAMES * frame);
        int n = opus_decode(d->decoder, data, (opus_int32)len, to, OPUS_FRAMES, 0);
        out->len = start + (n > 0 ? (size_t)n * frame : 0);
        return n > 0;
    }
    if (len % (2 * d->channels)) return false;
    uint8_t *to = cp_buf_grow(out, len); /* it comes with the high byte first */
    for (size_t i = 0; i < len; i += 2) {
        to[i] = data[i + 1];
        to[i + 1] = data[i];
    }
    return true;
}

bool cp_encoder_open(cp_encoder *e, cp_codec codec, unsigned rate, unsigned channels, unsigned bitrate) {
    int error = OPUS_OK;
    memset(e, 0, sizeof(*e));
    e->codec = codec;
    e->channels = channels;
    if (codec == CP_PCM) return true;
    if (codec != CP_OPUS) return false;
    e->encoder = opus_encoder_create((opus_int32)rate, (int)channels, OPUS_APPLICATION_VOIP, &error);
    if (!e->encoder || error != OPUS_OK) return false;
    opus_encoder_ctl(e->encoder, OPUS_SET_BITRATE((opus_int32)bitrate));
    opus_encoder_ctl(e->encoder, OPUS_SET_COMPLEXITY(3)); /* the box has one slow processor */
    return true;
}

bool cp_encode(cp_encoder *e, const int16_t *data, unsigned samples, cp_buf *out) {
    if (e->codec == CP_OPUS) {
        enum { ROOM = 1275 };
        size_t start = out->len;
        int n = opus_encode(e->encoder, data, (int)samples, cp_buf_grow(out, ROOM), ROOM);
        out->len = start + (n > 0 ? (size_t)n : 0);
        return n > 0;
    }
    for (size_t i = 0; i < (size_t)samples * e->channels; i++) cp_buf_be(out, (uint16_t)data[i], 2);
    return true;
}

void cp_encoder_close(cp_encoder *e) {
    if (e->encoder) opus_encoder_destroy(e->encoder);
    memset(e, 0, sizeof(*e));
}
