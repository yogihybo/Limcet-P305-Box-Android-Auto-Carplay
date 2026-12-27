/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#include "cp_media.h"

#include "cp_rtp.h"

#include <alsa/asoundlib.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

struct cp_mic {
    cp_mic_config c;
    pthread_t thread;
    bool running;
    atomic_bool stop;
    int fd;
    struct sockaddr_in6 phone;
    cp_rtp_sender sender;
    cp_encoder encoder;
};

static snd_pcm_t *capture_open(const cp_mic *m) {
    static const char *const devices[] = {"plughw:0,1", "plughw:0,0", "default"}; /* as Android Auto does */
    for (size_t i = 0; i < sizeof(devices) / sizeof(devices[0]); i++) {
        snd_pcm_t *pcm;
        if (snd_pcm_open(&pcm, devices[i], SND_PCM_STREAM_CAPTURE, 0) != 0) continue;
        if (snd_pcm_set_params(pcm, SND_PCM_FORMAT_S16_LE, SND_PCM_ACCESS_RW_INTERLEAVED, m->c.channels, m->c.rate, 1, 100000) == 0) {
            printf("[cp] microphone on (%s, %u Hz)\n", devices[i], m->c.rate);
            return pcm;
        }
        snd_pcm_close(pcm);
    }
    fprintf(stderr, "[cp] no microphone: the phone hears silence\n");
    return NULL;
}

static void *run(void *arg) {
    cp_mic *m = arg;
    unsigned samples = (m->c.rate * m->c.packet_ms + 999) / 1000;
    int16_t *data = cp_alloc((size_t)samples * m->c.channels * 2);
    snd_pcm_t *pcm = capture_open(m);
    cp_buf coded = {0}, packet = {0};
    while (!atomic_load(&m->stop)) {
        unsigned got = 0;
        while (pcm && got < samples && !atomic_load(&m->stop)) {
            snd_pcm_sframes_t n = snd_pcm_readi(pcm, data + got * m->c.channels, samples - got);
            if (n < 0) n = snd_pcm_recover(pcm, (int)n, 1);
            if (n < 0) {
                fprintf(stderr, "[cp] the microphone stopped: %s\n", snd_strerror((int)n));
                snd_pcm_close(pcm);
                pcm = NULL;
                break;
            }
            got += (unsigned)n;
        }
        if (!pcm) {
            memset(data, 0, (size_t)samples * m->c.channels * 2);
            usleep(m->c.packet_ms * 1000);
        }
        cp_buf_clear(&coded);
        cp_buf_clear(&packet);
        if (atomic_load(&m->stop) || !cp_encode(&m->encoder, data, samples, &coded)) continue;
        cp_rtp_seal(&m->sender, coded.data, coded.len, samples, &packet);
        sendto(m->fd, packet.data, packet.len, MSG_NOSIGNAL, (struct sockaddr *)&m->phone, sizeof(m->phone));
    }
    if (pcm) snd_pcm_close(pcm);
    cp_buf_free(&coded);
    cp_buf_free(&packet);
    free(data);
    return NULL;
}

cp_mic *cp_mic_open(const cp_iface *f, const uint8_t key[32], const cp_mic_config *c) {
    cp_mic *m = cp_alloc(sizeof(*m));
    m->c = *c;
    m->fd = cp_udp(f);
    m->phone = (struct sockaddr_in6){.sin6_family = AF_INET6, .sin6_port = htons(c->port), .sin6_addr = c->phone, .sin6_scope_id = f->index};
    memcpy(m->sender.key, key, 32);
    m->sender.type = c->type;
    m->running = m->fd >= 0 && cp_encoder_open(&m->encoder, c->codec, c->rate, c->channels, c->bitrate) &&
                 pthread_create(&m->thread, NULL, run, m) == 0;
    if (m->running) return m;
    fprintf(stderr, "[cp] can't open the microphone stream\n");
    cp_mic_close(m);
    return NULL;
}

void cp_mic_close(cp_mic *m) {
    if (!m) return;
    if (m->running) {
        atomic_store(&m->stop, true);
        pthread_join(m->thread, NULL);
        printf("[cp] microphone off\n");
    }
    if (m->fd >= 0) close(m->fd);
    cp_encoder_close(&m->encoder);
    explicit_bzero(&m->sender, sizeof(m->sender));
    free(m);
}
