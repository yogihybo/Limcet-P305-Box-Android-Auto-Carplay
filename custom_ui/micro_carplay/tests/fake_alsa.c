/* SPDX-License-Identifier: GPL-3.0-or-later */

/* Stands in for ALSA: a sound card that plays into files, as fast as a real one, and a microphone that
 * hears a tone. What is played goes to $FAKE_SOUND/NAME.raw, and what happens to NAME.log.
 * $FAKE_SOUND_PPM makes its clock run too fast by that many millionths. */
#include <alsa/asoundlib.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

struct _snd_pcm {
    FILE *data, *log;
    snd_pcm_state_t state;
    int capture, block;
    unsigned rate, channels;
    long buffer, threshold, written, start_written, tone;
    double start;
};

static double now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + (double)t.tv_nsec / 1e9;
}

static void say(snd_pcm_t *p, const char *what) {
    fprintf(p->log, "%.4f %s %ld\n", now(), what, p->written);
    fflush(p->log);
}

int snd_pcm_open(snd_pcm_t **out, const char *name, snd_pcm_stream_t stream, int mode) {
    const char *dir = getenv("FAKE_SOUND"), *colon = strrchr(name, ':');
    char path[300];
    if (!dir) return -ENOENT;
    snd_pcm_t *p = calloc(1, sizeof(*p));
    if (!p) return -ENOMEM;
    p->capture = stream == SND_PCM_STREAM_CAPTURE;
    p->block = mode != SND_PCM_NONBLOCK;
    p->state = SND_PCM_STATE_OPEN;
    snprintf(path, sizeof(path), "%s/%s.raw", dir, p->capture ? "microphone" : colon ? colon + 1 : name);
    p->data = fopen(path, "ab");
    strcpy(path + strlen(path) - 3, "log");
    p->log = fopen(path, "a");
    if (!p->data || !p->log) abort();
    say(p, "open");
    *out = p;
    return 0;
}

int snd_pcm_set_params(snd_pcm_t *p, snd_pcm_format_t format, snd_pcm_access_t access, unsigned channels, unsigned rate, int resample, unsigned latency) {
    if (format != SND_PCM_FORMAT_S16_LE || access != SND_PCM_ACCESS_RW_INTERLEAVED || !resample || rate < 8000 || rate > 48000) return -EINVAL;
    p->rate = rate;
    p->channels = channels;
    p->buffer = (long)((double)latency * rate / 1e6);
    p->threshold = p->buffer;
    p->state = SND_PCM_STATE_PREPARED;
    fprintf(p->log, "%.4f format %u %u\n", now(), rate, channels);
    return 0;
}

static long waiting(snd_pcm_t *p) {
    const char *ppm = getenv("FAKE_SOUND_PPM");
    if (p->state != SND_PCM_STATE_RUNNING) return p->written - p->start_written;
    long played = (long)((now() - p->start) * p->rate * (1 + (ppm ? atof(ppm) : 0) / 1e6));
    long n = p->written - p->start_written - played;
    if (n <= 0) {
        p->state = SND_PCM_STATE_XRUN;
        say(p, "empty");
        return 0;
    }
    return n;
}

int snd_pcm_start(snd_pcm_t *p) {
    if (p->state != SND_PCM_STATE_PREPARED || p->written == p->start_written) return -EBADFD;
    p->state = SND_PCM_STATE_RUNNING;
    p->start = now();
    say(p, "start");
    return 0;
}

snd_pcm_sframes_t snd_pcm_writei(snd_pcm_t *p, const void *data, snd_pcm_uframes_t n) {
    long room = p->buffer - waiting(p);
    if (p->state == SND_PCM_STATE_XRUN) return -EPIPE;
    if (room <= 0) return -EAGAIN;
    if ((long)n > room) n = (snd_pcm_uframes_t)room;
    fwrite(data, 2 * p->channels, n, p->data);
    fflush(p->data);
    p->written += (long)n;
    if (p->state == SND_PCM_STATE_PREPARED && p->written - p->start_written >= p->threshold) snd_pcm_start(p);
    return (snd_pcm_sframes_t)n;
}

size_t snd_pcm_sw_params_sizeof(void) { return sizeof(long); }
int snd_pcm_sw_params_current(snd_pcm_t *p, snd_pcm_sw_params_t *w) { return memcpy(w, &p->threshold, sizeof(long)), 0; }
int snd_pcm_sw_params_get_boundary(const snd_pcm_sw_params_t *w, snd_pcm_uframes_t *n) { return (void)w, *n = 1ul << 30, 0; }
int snd_pcm_sw_params_set_start_threshold(snd_pcm_t *p, snd_pcm_sw_params_t *w, snd_pcm_uframes_t n) {
    (void)p;
    memcpy(w, &n, sizeof(n));
    return 0;
}
int snd_pcm_sw_params(snd_pcm_t *p, snd_pcm_sw_params_t *w) { return memcpy(&p->threshold, w, sizeof(long)), 0; }

int snd_pcm_delay(snd_pcm_t *p, snd_pcm_sframes_t *n) {
    *n = waiting(p);
    return p->state == SND_PCM_STATE_XRUN ? -EPIPE : 0;
}

snd_pcm_state_t snd_pcm_state(snd_pcm_t *p) {
    waiting(p);
    return p->state;
}

int snd_pcm_prepare(snd_pcm_t *p) {
    p->state = SND_PCM_STATE_PREPARED;
    p->start_written = p->written;
    return 0;
}

snd_pcm_sframes_t snd_pcm_readi(snd_pcm_t *p, void *data, snd_pcm_uframes_t n) {
    int16_t *out = data;
    if (!p->start) p->start = now();
    for (snd_pcm_uframes_t i = 0; i < n; i++, p->tone++)
        for (unsigned c = 0; c < p->channels; c++) *out++ = (int16_t)(8000 * sin(2 * M_PI * 1000 * (double)p->tone / p->rate));
    double due = p->start + (double)p->tone / p->rate - now();
    if (due > 0) usleep((useconds_t)(due * 1e6));
    return (snd_pcm_sframes_t)n;
}

int snd_pcm_recover(snd_pcm_t *p, int error, int silent) {
    (void)p;
    (void)silent;
    return error;
}

int snd_pcm_close(snd_pcm_t *p) {
    say(p, "close");
    fclose(p->data);
    fclose(p->log);
    free(p);
    return 0;
}

const char *snd_strerror(int e) { return strerror(e < 0 ? -e : e); }
