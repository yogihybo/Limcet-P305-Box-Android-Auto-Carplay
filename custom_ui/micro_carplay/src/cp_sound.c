/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#include "cp_media.h"

#include "cp_rtp.h"

#include <alsa/asoundlib.h>
#include <poll.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/eventfd.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

/* A packet is heard latency_ms after it came. Until then it waits: first in our queue, where a lost one
 * can still arrive, then in ALSA's buffer. */
#define MIN_LATENCY_MS 100
#define DEVICE_MIN_MS 90
#define DEVICE_MAX_MS 200
#define STEP_MS 10
#define RESERVE_MS 40 /* with less than this in the device, don't wait for a lost packet any more */

struct cp_sound {
    cp_sound_config c;
    char device[32];
    pthread_t thread;
    int data, control, stop;

    pthread_mutex_t lock; /* for what the main thread sees */
    bool heard;
    uint32_t first;       /* sample ... */
    uint64_t first_at;    /* ... that came then */
    float level;          /* wanted */
    unsigned level_ms;

    /* The thread's own */
    cp_rtp rtp;
    cp_queue queue;
    cp_decoder decoder;
    snd_pcm_t *pcm;
    bool playing; /* or filling the device already, until start_at */
    uint64_t start_at;
    size_t packet_frames; /* in one packet */
    cp_buf ready;         /* decoded, not yet given to the device */
    float gain, gain_step;
    double ahead_ms;      /* smoothed: sound that waits */
    unsigned lost, late_starts;
    struct sockaddr_in6 phone;
};

static size_t frame_size(const cp_sound *s) { return 2 * s->c.channels; }
static double ms_of(const cp_sound *s, double frames) { return frames * 1000 / s->c.rate; }

/* --- The device --- */

static unsigned device_ms(const cp_sound *s) {
    unsigned ms = s->c.latency_ms / 2;
    return ms < DEVICE_MIN_MS ? DEVICE_MIN_MS : ms > DEVICE_MAX_MS ? DEVICE_MAX_MS : ms;
}

/* By itself ALSA starts when its buffer is full. We fill it early and start it when it's time. */
static int start_by_hand(snd_pcm_t *pcm) {
    snd_pcm_sw_params_t *p;
    snd_pcm_uframes_t never;
    snd_pcm_sw_params_alloca(&p);
    int e = snd_pcm_sw_params_current(pcm, p);
    if (e == 0) e = snd_pcm_sw_params_get_boundary(p, &never);
    if (e == 0) e = snd_pcm_sw_params_set_start_threshold(pcm, p, never);
    return e == 0 ? snd_pcm_sw_params(pcm, p) : e;
}

static void device_open(cp_sound *s) {
    int e = snd_pcm_open(&s->pcm, s->device, SND_PCM_STREAM_PLAYBACK, SND_PCM_NONBLOCK);
    if (e == 0) e = snd_pcm_set_params(s->pcm, SND_PCM_FORMAT_S16_LE, SND_PCM_ACCESS_RW_INTERLEAVED, s->c.channels, s->c.rate, 1, device_ms(s) * 1000);
    if (e == 0) e = start_by_hand(s->pcm);
    if (e == 0) return;
    fprintf(stderr, "[cp] no sound from %s: %s\n", s->device, snd_strerror(e));
    if (s->pcm) snd_pcm_close(s->pcm);
    s->pcm = NULL;
}

static snd_pcm_sframes_t device_delay(cp_sound *s) {
    snd_pcm_sframes_t n = 0;
    return s->pcm && snd_pcm_delay(s->pcm, &n) == 0 && n > 0 ? n : 0;
}

/* Gives the device what it takes. False if it ran empty before. */
static bool device_feed(cp_sound *s) {
    size_t size = frame_size(s), done = 0;
    bool ok = true;
    while (done + size <= s->ready.len) {
        snd_pcm_sframes_t n = snd_pcm_writei(s->pcm, s->ready.data + done, (s->ready.len - done) / size);
        if (n == -EAGAIN || n == 0) break;
        if (n < 0) {
            snd_pcm_prepare(s->pcm);
            ok = false;
            break;
        }
        done += (size_t)n * size;
    }
    cp_buf_drop(&s->ready, done);
    return ok;
}

/* --- Between the queue and the device --- */

static void fade(cp_sound *s, size_t start) {
    float level;
    unsigned ms;
    pthread_mutex_lock(&s->lock);
    level = s->level;
    ms = s->level_ms;
    pthread_mutex_unlock(&s->lock);
    if (s->gain == level && level == 1) return;
    if (s->gain != level && s->gain_step == 0) s->gain_step = ms ? 1000.0f / (float)ms / (float)s->c.rate : 2;
    int16_t *p = (int16_t *)(void *)(s->ready.data + start);
    for (size_t n = (s->ready.len - start) / frame_size(s); n--;) {
        if (s->gain < level)
            s->gain = s->gain + s->gain_step < level ? s->gain + s->gain_step : level;
        else if (s->gain > level)
            s->gain = s->gain - s->gain_step > level ? s->gain - s->gain_step : level;
        for (unsigned c = 0; c < s->c.channels; c++, p++) *p = (int16_t)((float)*p * s->gain);
    }
    if (s->gain == level) s->gain_step = 0;
}

/* The phone's clock and the sound chip's are never quite equal. One sample more or less per packet keeps
 * the latency where it should be, and can't be heard. */
static void adjust(cp_sound *s, size_t start) {
    size_t size = frame_size(s), waiting = s->queue.count + cp_queue_gap(&s->queue);
    double ahead = ms_of(s, (double)(waiting * s->packet_frames + s->ready.len / size) + (double)device_delay(s));
    s->ahead_ms += (ahead - s->ahead_ms) * 0.02;
    double half = ms_of(s, (double)s->packet_frames) / 2; /* sound comes a whole packet at a time */
    double off = s->ahead_ms - s->c.latency_ms - half;
    if (s->ready.len - start < 2 * size || snd_pcm_state(s->pcm) != SND_PCM_STATE_RUNNING) return;
    if (off > half + 8) {
        s->ready.len -= size;
    } else if (off < -half - 8) {
        uint8_t *to = cp_buf_grow(&s->ready, size);
        memcpy(to, to - size, size);
    }
}

static void play_packets(cp_sound *s) {
    size_t size = frame_size(s);
    for (;;) {
        if (!device_feed(s)) {
            s->playing = false; /* wait again until there is enough */
            s->start_at = cp_now() + s->c.latency_ms / 2;
            s->late_starts++;
            return;
        }
        if (s->ready.len >= size) return; /* the device is full */
        size_t start = s->ready.len, gap = cp_queue_gap(&s->queue);
        if (!s->queue.count) return;
        if (gap && (cp_now() < s->start_at || ms_of(s, (double)device_delay(s)) > RESERVE_MS)) return; /* it may still come */
        cp_rtp_packet p;
        cp_queue_take(&s->queue, &p);
        if (gap) { /* silence in place of what was lost */
            size_t frames = gap * s->packet_frames, most = s->c.rate / 2;
            if (frames > most) frames = most;
            memset(cp_buf_grow(&s->ready, frames * size), 0, frames * size);
            s->lost += (unsigned)gap;
        }
        size_t from = s->ready.len;
        if (cp_decode(&s->decoder, p.data.data, p.data.len, &s->ready))
            s->packet_frames = (s->ready.len - from) / size;
        else
            memset(cp_buf_grow(&s->ready, s->packet_frames * size), 0, s->packet_frames * size);
        cp_buf_free(&p.data);
        adjust(s, start);
        fade(s, start);
    }
}

/* --- The network --- */

static void received(cp_sound *s, const uint8_t *data, size_t len, bool again, uint64_t came) {
    cp_rtp_packet p;
    if (!cp_rtp_open(&s->rtp, data, len, again, &p)) return;
    if (!s->playing && !s->queue.count && !s->ready.len) {
        s->start_at = came + s->c.latency_ms;
        s->ahead_ms = s->c.latency_ms;
        cp_queue_free(&s->queue); /* its place in the numbers: a pause isn't a loss */
        pthread_mutex_lock(&s->lock);
        s->heard = true;
        s->first = p.sample;
        s->first_at = came;
        pthread_mutex_unlock(&s->lock);
    }
    cp_queue_put(&s->queue, &p);
}

static void ask_again(cp_sound *s) {
    cp_rtp_run runs[CP_RTP_RUNS];
    if (!s->c.resend_port) return;
    size_t n = cp_rtp_missing(&s->rtp, cp_now(), runs);
    for (size_t i = 0; i < n; i++) {
        uint8_t ask[CP_RTP_ASK_LEN];
        cp_rtp_ask(ask, runs[i]);
        sendto(s->control, ask, sizeof(ask), 0, (struct sockaddr *)&s->phone, sizeof(s->phone));
    }
}

/* Also says when the packet came: opening the device can take longer than the first packets need. */
static ssize_t receive(int fd, uint8_t *data, size_t room, uint64_t *came) {
    union {
        struct cmsghdr align;
        char room[CMSG_SPACE(sizeof(struct timeval))];
    } extra;
    struct iovec v = {data, room};
    struct msghdr m = {.msg_iov = &v, .msg_iovlen = 1, .msg_control = &extra, .msg_controllen = sizeof(extra)};
    ssize_t n = recvmsg(fd, &m, 0);
    *came = cp_now();
    for (struct cmsghdr *c = n > 0 ? CMSG_FIRSTHDR(&m) : NULL; c; c = CMSG_NXTHDR(&m, c)) {
        struct timeval at, now;
        if (c->cmsg_level != SOL_SOCKET || c->cmsg_type != SCM_TIMESTAMP) continue;
        memcpy(&at, CMSG_DATA(c), sizeof(at));
        gettimeofday(&now, NULL);
        int64_t ago = ((int64_t)now.tv_sec - at.tv_sec) * 1000 + (now.tv_usec - at.tv_usec) / 1000;
        if (ago > 0 && ago < 1000) *came -= (uint64_t)ago; /* else the clock was set in between */
    }
    return n;
}

static void read_packets(cp_sound *s) {
    uint8_t data[4096];
    uint64_t came;
    ssize_t n;
    while ((n = receive(s->data, data, sizeof(data), &came)) > 0) received(s, data, (size_t)n, false, came);
    while ((n = recv(s->control, data, sizeof(data), 0)) > 0) {
        size_t len = (size_t)n;
        const uint8_t *packet = cp_rtp_answer(data, &len);
        if (packet) received(s, packet, len, true, cp_now());
    }
}

static void *run(void *arg) {
    cp_sound *s = arg;
    device_open(s);
    for (;;) {
        struct pollfd p[3] = {{s->stop, POLLIN, 0}, {s->data, POLLIN, 0}, {s->control, POLLIN, 0}};
        bool busy = s->playing || s->queue.count || s->rtp.missing_count;
        int left = STEP_MS;
        if (s->queue.count || s->playing) { /* start in time */
            uint64_t now = cp_now();
            if (s->start_at > now && s->start_at < now + STEP_MS) left = (int)(s->start_at - now);
        }
        poll(p, 3, busy ? left : -1);
        if (p[0].revents) break;
        read_packets(s);
        ask_again(s);
        if (!s->playing && s->queue.count && cp_now() + device_ms(s) >= s->start_at) s->playing = true;
        if (!s->pcm) { /* nothing to hear it with, but the session goes on */
            cp_queue_free(&s->queue);
            s->playing = false;
        }
        if (!s->playing) continue;
        play_packets(s);
        if (s->playing && cp_now() >= s->start_at && snd_pcm_state(s->pcm) == SND_PCM_STATE_PREPARED) snd_pcm_start(s->pcm);
        if (!s->queue.count && !s->ready.len && !device_delay(s)) { /* the phone paused */
            snd_pcm_prepare(s->pcm);
            s->playing = false;
        }
    }
    if (s->pcm) snd_pcm_close(s->pcm);
    return NULL;
}

/* --- For the main thread --- */

cp_sound *cp_sound_open(const cp_iface *f, const uint8_t key[32], const cp_sound_config *c, uint16_t *data_port, uint16_t *control_port) {
    cp_sound *s = cp_alloc(sizeof(*s));
    s->c = *c;
    if (s->c.latency_ms < MIN_LATENCY_MS) s->c.latency_ms = MIN_LATENCY_MS;
    snprintf(s->device, sizeof(s->device), "%s", c->device);
    s->gain = s->level = 1;
    s->packet_frames = c->rate / 50;
    s->phone = (struct sockaddr_in6){.sin6_family = AF_INET6, .sin6_port = htons(c->resend_port), .sin6_addr = c->phone, .sin6_scope_id = f->index};
    cp_rtp_init(&s->rtp, key);
    pthread_mutex_init(&s->lock, NULL);
    s->data = cp_udp(f);
    s->control = cp_udp(f);
    s->stop = eventfd(0, EFD_CLOEXEC);
    if (s->data >= 0 && s->control >= 0 && s->stop >= 0 && cp_decoder_open(&s->decoder, c->codec, c->rate, c->channels)) {
        int room = 256 << 10, on = 1;
        setsockopt(s->data, SOL_SOCKET, SO_TIMESTAMP, &on, sizeof(on));
        setsockopt(s->data, SOL_SOCKET, SO_RCVBUF, &room, sizeof(room));
        *data_port = cp_local_port(s->data);
        *control_port = cp_local_port(s->control);
        if (pthread_create(&s->thread, NULL, run, s) == 0) return s;
    }
    fprintf(stderr, "[cp] can't open a sound stream\n");
    s->thread = 0;
    cp_sound_close(s);
    return NULL;
}

bool cp_sound_position(cp_sound *s, uint32_t *sample) {
    pthread_mutex_lock(&s->lock);
    bool heard = s->heard;
    if (heard) {
        uint64_t since = cp_now() - s->first_at, lag = s->c.latency_ms;
        *sample = s->first + (uint32_t)((since > lag ? since - lag : 0) * s->c.rate / 1000);
    }
    pthread_mutex_unlock(&s->lock);
    return heard;
}

void cp_sound_volume(cp_sound *s, float level, unsigned ms) {
    pthread_mutex_lock(&s->lock);
    s->level = level;
    s->level_ms = ms;
    pthread_mutex_unlock(&s->lock);
}

void cp_sound_close(cp_sound *s) {
    if (!s) return;
    if (s->thread) {
        uint64_t one = 1;
        if (write(s->stop, &one, sizeof(one)) < 0) perror("[cp] sound");
        pthread_join(s->thread, NULL);
        printf("[cp] sound on %s ended: %u packets lost, ran empty %u times\n", s->device, s->lost, s->late_starts);
    }
    if (s->data >= 0) close(s->data);
    if (s->control >= 0) close(s->control);
    if (s->stop >= 0) close(s->stop);
    cp_queue_free(&s->queue);
    cp_buf_free(&s->ready);
    cp_decoder_close(&s->decoder);
    pthread_mutex_destroy(&s->lock);
    explicit_bzero(&s->rtp, sizeof(s->rtp));
    free(s);
}
