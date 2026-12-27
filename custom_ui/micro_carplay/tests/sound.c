/* SPDX-License-Identifier: GPL-3.0-or-later */

/* The phone's side of the sound formats, for the tests: sound CODEC RATE CHANNELS
 *   aac, opus   16 bit samples in, packets out: each with its length in front, 32 bits, low byte first
 *   opus-back   the other way round */
#include <libavcodec/avcodec.h>
#include <opus/opus.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void put(const void *data, uint32_t n) {
    fwrite(&n, 4, 1, stdout);
    fwrite(data, 1, n, stdout);
}

static int aac(int rate, int channels) {
    AVCodecContext *c = avcodec_alloc_context3(avcodec_find_encoder(AV_CODEC_ID_AAC));
    AVFrame *f = av_frame_alloc();
    AVPacket *p = av_packet_alloc();
    int16_t in[2048];
    c->sample_rate = rate;
    c->sample_fmt = AV_SAMPLE_FMT_FLTP;
    c->bit_rate = 160000;
    c->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
    av_channel_layout_default(&c->ch_layout, channels);
    if (avcodec_open2(c, NULL, NULL) < 0) return 1;
    f->nb_samples = c->frame_size;
    f->format = c->sample_fmt;
    av_channel_layout_copy(&f->ch_layout, &c->ch_layout);
    av_frame_get_buffer(f, 0);
    for (int done = 0; !done;) {
        done = fread(in, 2 * (size_t)channels, 1024, stdin) != 1024;
        if (!done) {
            av_frame_make_writable(f);
            for (int i = 0; i < 1024 * channels; i++) ((float *)(void *)f->extended_data[i % channels])[i / channels] = in[i] / 32768.0f;
            f->pts = c->frame_num * 1024;
        }
        if (avcodec_send_frame(c, done ? NULL : f) < 0) return 1;
        while (avcodec_receive_packet(c, p) == 0) {
            put(p->data, (uint32_t)p->size);
            av_packet_unref(p);
        }
    }
    avcodec_free_context(&c);
    av_frame_free(&f);
    av_packet_free(&p);
    return 0;
}

int main(int argc, char **argv) {
    static int16_t samples[11520];
    static uint8_t packet[4000];
    int e, rate = argc == 4 ? atoi(argv[2]) : 0, channels = argc == 4 ? atoi(argv[3]) : 0;
    if (argc != 4) return 2;
    if (!strcmp(argv[1], "aac")) return aac(rate, channels);
    if (!strcmp(argv[1], "opus")) {
        OpusEncoder *o = opus_encoder_create(rate, channels, OPUS_APPLICATION_AUDIO, &e);
        while (fread(samples, 2 * (size_t)channels, (size_t)rate / 50, stdin) == (size_t)rate / 50)
            put(packet, (uint32_t)opus_encode(o, samples, rate / 50, packet, sizeof(packet)));
        opus_encoder_destroy(o);
        return 0;
    }
    OpusDecoder *o = opus_decoder_create(rate, channels, &e);
    uint32_t n;
    while (fread(&n, 4, 1, stdin) == 1 && n <= sizeof(packet) && fread(packet, 1, n, stdin) == n) {
        int got = opus_decode(o, packet, (int)n, samples, 5760, 0);
        if (got < 0) return 1;
        fwrite(samples, 2 * (size_t)channels, (size_t)got, stdout);
    }
    opus_decoder_destroy(o);
    return 0;
}
