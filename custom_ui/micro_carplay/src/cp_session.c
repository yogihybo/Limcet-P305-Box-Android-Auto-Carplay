/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#include "cp_session.h"

#include "cp_clock.h"
#include "cp_crypto.h"
#include "cp_media.h"
#include "cp_pair.h"
#include "cp_tunnel.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#define SILENT_MS 10000
#define CLOCK_MS 1000
#define MAX_SOUNDS 4
#define MAX_WAITING (1u << 20) /* for the phone to read */
#define TUNNEL_UUID "E9459FD0-BCAD-4C45-820F-1E72447EF2F2"

enum { MAIN_SOUND = 100, ALT_SOUND = 101, MEDIA_SOUND = 102, SCREEN = 110, DATA = 130 };

enum { /* bits of audioFormat */
    AAC_44K = 0x400000,
    AAC_48K = 0x800000,
    OPUS_16K = 0x10000000,
    OPUS_24K = 0x20000000,
    OPUS_48K = 0x40000000,
};

typedef struct {
    uint64_t type; /* 0: this place is free */
    cp_val *id;
    unsigned rate;
    cp_sound *sound;
    cp_mic *mic;
    bool wants_mic; /* once the first sound has come */
    cp_mic_config mic_config;
    uint8_t mic_key[32];
} sound_stream;

struct cp_session {
    const cp_session_config *config;
    struct in6_addr phone;
    uint8_t shared[32];
    char bluetooth[18]; /* the phone's address */
    bool live, visible, wants_menu, night;
    bool sound_taken; /* by the car */

    cp_clock clock;
    int timing, keep_alive;
    uint16_t timing_port; /* the phone's */
    uint64_t ask_at, last_answer, last_word; /* last_answer is 0 until the first one */

    int events_listener, events; /* commands to the phone */
    cp_cipher events_cipher;
    cp_buf events_in, events_plain, events_out;
    unsigned sequence;

    int tunnel_listener, tunnel; /* iAP2 from the phone; ours goes with the commands */
    cp_cipher tunnel_cipher;
    uint8_t tunnel_key[32];
    cp_buf tunnel_in, tunnel_plain;
    iap2_conn iap2;
    int iap2_fd; /* the other end of its socket */
    cp_buf to_iap2;

    cp_video *video;
    sound_stream sounds[MAX_SOUNDS];
};

/* --- Small things --- */

static int64_t steady(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (int64_t)t.tv_sec * 1000000000 + t.tv_nsec;
}

static void drop_fd(int *fd) {
    if (*fd >= 0) close(*fd);
    *fd = -1;
}

/* Numbers come as whole ones, as reals, or not at all. */
static double number(const cp_val *v) {
    if (!v) return 0;
    if (v->kind == CP_INT) return (double)v->n;
    if (v->kind == CP_BOOL) return v->b;
    if (v->kind == CP_STRING) return strtod((const char *)v->bytes.data, NULL);
    return v->kind == CP_REAL && isfinite(v->r) ? v->r : 0;
}

static bool yes(const cp_val *v) {
    return v && (v->kind == CP_STRING ? v->bytes.len > 0 : v->kind == CP_DICT || v->kind == CP_ARRAY || v->kind == CP_DATA || number(v) != 0);
}

static uint64_t whole(const cp_val *dict, const char *key, uint64_t most) {
    double n = number(cp_get(dict, key));
    return n <= 0 ? 0 : n >= (double)most ? most : (uint64_t)n;
}

/* The key of a stream depends on its number, written as text. */
static void stream_key(const cp_session *s, const cp_val *id, bool to_box, uint8_t key[32]) {
    char text[64] = "undefined"; /* that's what LIVI takes for none */
    if (id && id->kind == CP_INT) snprintf(text, sizeof(text), "%llu", (unsigned long long)id->n);
    if (id && id->kind == CP_REAL && fabs(id->r) < 9e18) snprintf(text, sizeof(text), "%lld", (long long)id->r);
    if (id && id->kind == CP_STRING) snprintf(text, sizeof(text), "%s", (const char *)id->bytes.data);
    cp_key_stream(s->shared, text, to_box, key);
}

/* --- Commands to the phone --- */

/* Takes over the command. */
static void send_command(cp_session *s, cp_val *command) {
    cp_buf body = {0}, msg = {0};
    if (s->events >= 0) {
        char head[160];
        cp_plist_encode(&body, command);
        snprintf(head, sizeof(head), "POST /command RTSP/1.0\r\nContent-Type: application/x-apple-binary-plist\r\nContent-Length: %zu\r\nCSeq: %u\r\n\r\n",
                 body.len, ++s->sequence);
        cp_buf_str(&msg, head);
        cp_buf_put(&msg, body.data, body.len);
        cp_cipher_seal(&s->events_cipher, msg.data, msg.len, &s->events_out);
    }
    cp_val_free(command);
    cp_buf_free(&body);
    cp_buf_free(&msg);
}

static cp_val *command(const char *type, cp_val **params) {
    cp_val *c = cp_dict();
    cp_set(c, "type", cp_text(type));
    if (params) *params = cp_set(c, "params", cp_dict());
    return c;
}

static void send_report(cp_session *s, const char *device, const uint8_t *report, size_t len) {
    cp_val *c = command("hidSendReport", NULL);
    cp_set(c, "uuid", cp_text(device));
    cp_set(c, "hidReport", cp_data(report, len));
    send_command(s, c);
}

/* A press and its end. */
static void send_button(cp_session *s, const char *device, uint8_t button) {
    const uint8_t none = 0;
    send_report(s, device, &button, 1);
    send_report(s, device, &none, 1);
}

static void send_knob(cp_session *s, bool select, bool home, bool back, int x, int y, int wheel) {
    uint8_t report[CP_KNOB_REPORT_LEN];
    cp_knob_report(report, select, home, back, x, y, wheel);
    send_report(s, CP_KNOB_UUID, report, sizeof(report));
    cp_knob_report(report, false, false, false, 0, 0, 0);
    send_report(s, CP_KNOB_UUID, report, sizeof(report));
}

static void send_night(cp_session *s) {
    cp_val *params, *c = command("uiAppearanceUpdate", &params);
    cp_set(params, "uuid", cp_text(CP_DISPLAY_UUID));
    cp_set(params, "appearanceMode", cp_int(s->night));
    cp_set(params, "appearanceSetting", cp_int((uint64_t)s->config->info->appearance_setting));
    send_command(s, c);
    c = command("setNightMode", &params);
    cp_set(params, "nightMode", cp_bool(s->night));
    send_command(s, c);
}

static void open_app(cp_session *s, const char *url) {
    cp_val *params, *c = command("requestUI", &params);
    cp_set(params, "url", cp_text(url));
    send_command(s, c);
}

static void ask_picture(cp_session *s) { /* a whole one, which doesn't build on earlier ones */
    cp_val *params, *c = command("forceKeyFrame", &params);
    cp_set(params, "uuid", cp_text(CP_DISPLAY_UUID));
    send_command(s, c);
}

/* The phone's answers to commands, and its own requests, which only need an answer. */
static bool run_events(cp_session *s) {
    int got;
    while ((got = cp_receive(s->events, &s->events_in)) > 0) {}
    if (!cp_cipher_open(&s->events_cipher, &s->events_in, &s->events_plain)) return false;
    cp_request r;
    int found;
    while ((found = cp_request_take(&r, &s->events_plain)) > 0) {
        if (!strncmp(r.method, "RTSP/", 5) || !strncmp(r.method, "HTTP/", 5)) {
            if (strcmp(r.path, "200") != 0) fprintf(stderr, "[cp] the phone answered a command with %.20s\n", r.path);
        } else {
            cp_buf answer = {0};
            cp_response(&answer, &r, 200, NULL, NULL, 0);
            cp_cipher_seal(&s->events_cipher, answer.data, answer.len, &s->events_out);
            cp_buf_free(&answer);
        }
        cp_request_free(&r);
    }
    return found == 0 && got == 0 && cp_flush(s->events, &s->events_out) && s->events_out.len <= MAX_WAITING;
}

static void close_events(cp_session *s) {
    drop_fd(&s->events);
    cp_buf_free(&s->events_in);
    cp_buf_free(&s->events_plain);
    cp_buf_free(&s->events_out);
}

/* The newest connection counts. */
static bool accept_newest(int listener, int *fd) {
    int more, got = -1;
    while ((more = accept4(listener, NULL, NULL, SOCK_CLOEXEC | SOCK_NONBLOCK)) >= 0) {
        drop_fd(&got);
        got = more;
    }
    if (got < 0) return false;
    drop_fd(fd);
    *fd = got;
    return true;
}

/* --- iAP2 inside the session --- */

static void open_iap2(cp_session *s) {
    int fds[2];
    if (s->iap2_fd >= 0 || socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0, fds) != 0) return;
    iap2_conn_open(&s->iap2, fds[0], s->config->iap2, s->config->chip, true);
    s->iap2_fd = fds[1];
}

static void close_iap2(cp_session *s) {
    if (s->iap2_fd < 0) return;
    iap2_conn_close(&s->iap2);
    drop_fd(&s->iap2_fd);
    cp_buf_free(&s->to_iap2);
}

static void run_tunnel(cp_session *s) {
    int got = 0;
    if (s->tunnel_listener >= 0 && accept_newest(s->tunnel_listener, &s->tunnel)) {
        cp_buf_clear(&s->tunnel_in);
        cp_buf_clear(&s->tunnel_plain);
        cp_cipher_init(&s->tunnel_cipher, s->tunnel_key, s->tunnel_key); /* we only read */
    }
    if (s->tunnel >= 0) {
        while ((got = cp_receive(s->tunnel, &s->tunnel_in)) > 0) {}
        if (!cp_cipher_open(&s->tunnel_cipher, &s->tunnel_in, &s->tunnel_plain) || !cp_tunnel_take(&s->tunnel_plain, &s->to_iap2) || got < 0)
            drop_fd(&s->tunnel);
    }
    if (s->iap2_fd < 0) { /* before RECORD nobody listens */
        cp_buf_clear(&s->to_iap2);
        return;
    }
    bool alive = cp_flush(s->iap2_fd, &s->to_iap2) && iap2_conn_run(&s->iap2);
    cp_buf out = {0};
    while (cp_receive(s->iap2_fd, &out) > 0) {}
    if (out.len) {
        cp_val *params, *c = command("iAPSendMessage", &params);
        cp_set(params, "data", cp_data(out.data, out.len));
        send_command(s, c);
    }
    cp_buf_free(&out);
    if (!alive) close_iap2(s);
}

/* --- Time --- */

static bool run_time(cp_session *s) {
    uint8_t data[256], answer[CP_CLOCK_PACKET];
    struct sockaddr_in6 from;
    socklen_t from_len = sizeof(from);
    uint64_t now = cp_now();
    ssize_t n;
    if (s->timing < 0) return true;
    while ((n = recvfrom(s->timing, data, sizeof(data), 0, (struct sockaddr *)&from, &from_len)) >= 0) {
        if (memcmp(&from.sin6_addr, &s->phone, 16) == 0 && n >= CP_CLOCK_PACKET) {
            s->last_answer = now;
            if (cp_clock_heard(&s->clock, steady(), data, (size_t)n, answer))
                sendto(s->timing, answer, sizeof(answer), 0, (struct sockaddr *)&from, from_len);
        }
        from_len = sizeof(from);
    }
    if (s->timing_port && now >= s->ask_at) {
        struct sockaddr_in6 to = {.sin6_family = AF_INET6, .sin6_port = htons(s->timing_port), .sin6_addr = s->phone, .sin6_scope_id = s->config->iface->index};
        cp_clock_ask(&s->clock, steady(), answer);
        sendto(s->timing, answer, sizeof(answer), 0, (struct sockaddr *)&to, sizeof(to));
        s->ask_at = now + CLOCK_MS;
    }
    if (s->keep_alive >= 0)
        while (recv(s->keep_alive, data, sizeof(data), 0) >= 0) s->last_word = now;
    uint64_t last = s->last_word > s->last_answer ? s->last_word : s->last_answer;
    if (!s->last_answer || now - last <= SILENT_MS) return true;
    fprintf(stderr, "[cp] nothing from the phone for %d s, the session ends\n", SILENT_MS / 1000);
    return false;
}

/* --- Streams --- */

static void close_sound(sound_stream *a) {
    cp_mic_close(a->mic);
    cp_sound_close(a->sound);
    cp_val_free(a->id);
    cp_wipe(a, sizeof(*a));
}

/* Anything unknown is taken for CD sound. */
static void pcm_format(uint64_t format, cp_sound_config *c) {
    static const struct {
        uint32_t bit;
        unsigned rate, channels;
    } all[] = {{0x4, 8000, 1},      {0x8, 8000, 2},      {0x10, 16000, 1},   {0x20, 16000, 2},  {0x40, 24000, 1},
               {0x80, 24000, 2},    {0x100, 32000, 1},   {0x200, 32000, 2},  {0x400, 44100, 1}, {0x800, 44100, 2},
               {0x4000, 48000, 1}, {0x8000, 48000, 2}};
    c->codec = CP_PCM;
    c->rate = 44100;
    c->channels = 2;
    for (size_t i = 0; i < sizeof(all) / sizeof(all[0]); i++) {
        if (format != all[i].bit) continue;
        c->rate = all[i].rate;
        c->channels = all[i].channels;
        return;
    }
}

static cp_val *setup_sound(cp_session *s, const cp_val *stream, uint64_t type) {
    const cp_val *id = cp_get(stream, "streamConnectionID");
    uint64_t format = whole(stream, "audioFormat", UINT32_MAX), latency = whole(stream, "audioLatencyMs", 5000);
    const char *use = cp_get_text(stream, "audioType", cp_get(stream, "audioType") ? "" : "media");
    uint8_t key[32];
    uint16_t data_port, control_port;
    cp_sound_config c = {.latency_ms = latency ? (unsigned)latency : 1000, .phone = s->phone};
    if (format & (OPUS_16K | OPUS_24K | OPUS_48K)) {
        c.codec = CP_OPUS;
        c.rate = 48000; /* Opus gives any rate we want, and this is the mixer's */
        c.channels = 1;
    } else if (format & (AAC_44K | AAC_48K)) {
        c.codec = CP_AAC;
        c.rate = format & AAC_48K ? 48000 : 44100;
        c.channels = 2;
    } else {
        pcm_format(format, &c);
    }
    /* The outputs Android Auto uses: music, speech, and the rest. */
    c.device = type == MEDIA_SOUND || !strcmp(use, "media") ? "plug:softvol2"
               : !strcmp(use, "telephony") || !strcmp(use, "speechRecognition") ? "plug:softvol1" : "plug:softvol4";
    if (type == MEDIA_SOUND) c.resend_port = (uint16_t)whole(stream, "controlPort", UINT16_MAX);

    sound_stream *a = NULL;
    for (size_t i = 0; i < MAX_SOUNDS; i++) /* the same type again replaces the old one */
        if (s->sounds[i].type == type) close_sound(&s->sounds[i]);
    for (size_t i = 0; i < MAX_SOUNDS && !a; i++)
        if (!s->sounds[i].type) a = &s->sounds[i];
    if (!a) return NULL;
    stream_key(s, id, true, key);
    a->sound = cp_sound_open(s->config->iface, key, &c, &data_port, &control_port);
    cp_wipe(key, sizeof(key));
    if (!a->sound) return NULL;
    a->type = type;
    a->rate = c.rate;
    a->id = id ? cp_copy(id) : cp_int(0);
    cp_buf_free(&a->id->key);

    uint16_t mic_port = (uint16_t)whole(stream, "dataPort", UINT16_MAX);
    if (type == MAIN_SOUND && mic_port) {
        unsigned rate = c.codec != CP_OPUS ? c.rate : format & OPUS_48K ? 48000 : format & OPUS_24K ? 24000 : 16000;
        unsigned samples = (unsigned)whole(stream, "framesPerPacket", rate / 10);
        a->mic_config = (cp_mic_config){
            .codec = c.codec == CP_OPUS ? CP_OPUS : CP_PCM,
            .type = (uint8_t)type,
            .rate = rate,
            .channels = c.channels,
            .bitrate = rate <= 24000 ? 48000 : rate <= 32000 ? 64000 : 96000,
            .packet_ms = samples ? (samples * 1000 + rate / 2) / rate : 20,
            .phone = s->phone,
            .port = mic_port,
        };
        if (!a->mic_config.packet_ms) a->mic_config.packet_ms = 1;
        a->wants_mic = true;
        stream_key(s, id, false, a->mic_key);
    }
    printf("[cp] sound stream %u: %s, %u Hz, %u channels, for %.20s, %u ms later, asks again on port %u\n", (unsigned)type,
           c.codec == CP_AAC ? "AAC" : c.codec == CP_OPUS ? "Opus" : "PCM", c.rate, c.channels, use, c.latency_ms, c.resend_port);
    if (a->wants_mic)
        printf("[cp] with the microphone: %u Hz, %u channels, %u ms, %u bit/s to port %u\n", a->mic_config.rate, a->mic_config.channels,
               a->mic_config.packet_ms, a->mic_config.bitrate, mic_port);
    cp_val *answer = cp_dict();
    cp_set(answer, "type", cp_int(type));
    cp_set(answer, "dataPort", cp_int(data_port));
    cp_set(answer, "controlPort", cp_int(control_port));
    cp_set(answer, "streamConnectionID", cp_copy(a->id));
    return answer;
}

static cp_val *setup_screen(cp_session *s, const cp_val *stream) {
    uint8_t key[32];
    uint16_t port;
    cp_video_close(s->video);
    stream_key(s, cp_get(stream, "streamConnectionID"), true, key);
    s->video = cp_video_open(s->config->iface, key, s->visible, &port);
    cp_wipe(key, sizeof(key));
    if (!s->video) return NULL;
    cp_val *answer = cp_dict();
    cp_set(answer, "type", cp_int(SCREEN));
    cp_set(answer, "dataPort", cp_int(port));
    return answer;
}

static cp_val *setup_tunnel(cp_session *s, const cp_val *stream) {
    drop_fd(&s->tunnel);
    drop_fd(&s->tunnel_listener);
    stream_key(s, cp_get(stream, "seed"), true, s->tunnel_key);
    s->tunnel_listener = cp_listen(s->config->iface, 0);
    if (s->tunnel_listener < 0) return NULL;
    cp_val *answer = cp_dict();
    cp_set(answer, "type", cp_int(DATA));
    cp_set(answer, "streamID", cp_int(1));
    cp_set(answer, "dataPort", cp_int(cp_local_port(s->tunnel_listener)));
    return answer;
}

static int setup_streams(cp_session *s, const cp_val *streams, cp_buf *body) {
    cp_val *answer = cp_dict(), *list = cp_set(answer, "streams", cp_array());
    bool ok = true;
    for (size_t i = 0; ok && i < streams->count; i++) {
        const cp_val *stream = streams->items[i];
        uint64_t type = whole(stream, "type", UINT32_MAX);
        cp_val *one;
        if (type == SCREEN)
            one = setup_screen(s, stream);
        else if (type == MAIN_SOUND || type == ALT_SOUND || type == MEDIA_SOUND)
            one = setup_sound(s, stream, type);
        else if (type == DATA && !strcasecmp(cp_get_text(stream, "clientTypeUUID", ""), TUNNEL_UUID))
            one = setup_tunnel(s, stream);
        else {
            printf("[cp] no use for a stream of type %u\n", (unsigned)type);
            continue;
        }
        ok = one != NULL;
        if (one) cp_add(list, one);
    }
    if (ok) cp_plist_encode(body, answer);
    cp_val_free(answer);
    return ok ? 200 : 500;
}

static void stop_streams(cp_session *s) {
    cp_video_close(s->video);
    s->video = NULL;
    for (size_t i = 0; i < MAX_SOUNDS; i++)
        if (s->sounds[i].type) close_sound(&s->sounds[i]);
}

/* Everything but what the phone said about itself. */
static void stop_session(cp_session *s) {
    stop_streams(s);
    close_iap2(s);
    close_events(s);
    drop_fd(&s->events_listener);
    drop_fd(&s->tunnel);
    drop_fd(&s->tunnel_listener);
    drop_fd(&s->timing);
    drop_fd(&s->keep_alive);
    s->last_answer = 0;
    s->live = s->sound_taken = false;
}

/* --- The phone's requests --- */

static int setup_session(cp_session *s, const cp_val *ask, cp_buf *body) {
    const char *address = cp_get_text(ask, "deviceID", "");
    struct timespec t;
    stop_session(s);
    if (strlen(address) < sizeof(s->bluetooth)) strcpy(s->bluetooth, address);
    s->timing = cp_udp(s->config->iface);
    s->events_listener = cp_listen(s->config->iface, 0);
    bool keep_alive = yes(cp_get(ask, "keepAliveLowPower"));
    if (keep_alive) s->keep_alive = cp_udp(s->config->iface);
    if (s->timing < 0 || s->events_listener < 0 || (keep_alive && s->keep_alive < 0)) {
        stop_session(s);
        return 500;
    }
    clock_gettime(CLOCK_REALTIME, &t);
    cp_clock_init(&s->clock, steady(), (int64_t)t.tv_sec * 1000000000 + t.tv_nsec);
    s->timing_port = (uint16_t)whole(ask, "timingPort", UINT16_MAX);
    s->ask_at = 0;

    cp_val *answer = cp_dict();
    cp_set(answer, "timingPort", cp_int(cp_local_port(s->timing)));
    cp_set(answer, "eventPort", cp_int(cp_local_port(s->events_listener)));
    if (keep_alive) cp_set(answer, "keepAlivePort", cp_int(cp_local_port(s->keep_alive)));
    cp_val *features = cp_set(answer, "enabledFeatures", cp_array());
    cp_add(features, cp_text("iAPChannel"));
    cp_add(features, cp_text("viewAreas"));
    cp_plist_encode(body, answer);
    cp_val_free(answer);
    return 200;
}

static int teardown(cp_session *s, const cp_val *ask) {
    const cp_val *streams = cp_get(ask, "streams");
    if (!streams || streams->kind != CP_ARRAY || !streams->count) {
        printf("[cp] the phone ends the session\n");
        stop_session(s);
        return 200;
    }
    for (size_t i = 0; i < streams->count; i++) {
        uint64_t type = whole(streams->items[i], "type", UINT32_MAX);
        if (type == SCREEN) {
            cp_video_close(s->video);
            s->video = NULL;
        }
        for (size_t k = 0; type && k < MAX_SOUNDS; k++)
            if (s->sounds[k].type == type) close_sound(&s->sounds[k]);
    }
    return 200;
}

static void duck(cp_session *s, double decibel, double ms) { /* music gets quieter while something is said */
    double level = pow(10, decibel / 20);
    level = level < 0 ? 0 : level > 1 ? 1 : level;
    ms = ms < 0 ? 0 : ms > 10000 ? 10000 : ms;
    for (size_t i = 0; i < MAX_SOUNDS; i++)
        if (s->sounds[i].type == MEDIA_SOUND) cp_sound_volume(s->sounds[i].sound, (float)level, (unsigned)ms);
}

static int phone_command(cp_session *s, const cp_val *ask) {
    const char *type = cp_get_text(ask, "type", "");
    const cp_val *params = cp_get(ask, "params"), *data;
    double ms = number(cp_get(params, "durationMs"));
    if (!strcmp(type, "requestUI")) {
        printf("[cp] the phone asks for our menu\n");
        s->wants_menu = true;
        cp_session_show(s, false);
    } else if (!strcmp(type, "disableBluetooth")) {
        const char *phone = cp_get_text(params, "deviceID", s->bluetooth);
        printf("[cp] the phone leaves Bluetooth\n");
        s->config->disconnect_bluetooth(phone);
    } else if (!strcmp(type, "duckAudio")) {
        duck(s, number(cp_get(params, "volume")), ms);
    } else if (!strcmp(type, "unduckAudio")) {
        duck(s, 0, ms);
    } else if (!strcmp(type, "iAPSendMessage")) {
        data = cp_get(params, "data");
        if (data && data->kind == CP_DATA && s->iap2_fd >= 0) cp_buf_put(&s->to_iap2, data->bytes.data, data->bytes.len);
    } else if (*type) {
        printf("[cp] the phone says %.40s\n", type);
    }
    return 200;
}

static int feedback(cp_session *s, cp_buf *body) {
    cp_val *answer = cp_dict(), *list = cp_set(answer, "streams", cp_array());
    for (size_t i = 0; i < MAX_SOUNDS; i++) {
        const sound_stream *a = &s->sounds[i];
        uint32_t sample;
        if (!a->type) continue;
        cp_val *one = cp_add(list, cp_dict());
        cp_set(one, "type", cp_int(a->type));
        cp_set(one, "sampleRate", cp_int(a->rate));
        if (!cp_sound_position(a->sound, &sample)) continue;
        int64_t now = steady();
        cp_set(one, "streamConnectionID", cp_copy(a->id));
        cp_set(one, "timestamp", cp_int(cp_clock_ntp(&s->clock, now)));
        cp_set(one, "timestampRawNs", cp_int((uint64_t)now));
        cp_set(one, "sampleTime", cp_int(sample));
    }
    if (list->count) cp_plist_encode(body, answer);
    cp_val_free(answer);
    return 200;
}

static bool path_ends(const cp_request *r, const char *end) {
    size_t n = strlen(r->path), m = strlen(end);
    return n >= m && strcasecmp(r->path + n - m, end) == 0;
}

int cp_session_request(cp_session *s, const cp_request *r, cp_buf *body) {
    bool post = !strcmp(r->method, "POST");
    int status = 200;
    s->last_word = cp_now();
    if (post && path_ends(r, "/feedback")) return feedback(s, body);
    cp_val *ask = r->body.len ? cp_plist_decode(r->body.data, r->body.len) : NULL;
    if (!strcmp(r->method, "SETUP")) {
        const cp_val *streams = cp_get(ask, "streams");
        status = !ask ? 400 : streams && streams->kind == CP_ARRAY ? setup_streams(s, streams, body) : setup_session(s, ask, body);
    } else if (!strcmp(r->method, "RECORD")) {
        printf("[cp] CarPlay runs\n");
        s->live = true;
        send_night(s);
        open_iap2(s);
    } else if (!strcmp(r->method, "TEARDOWN")) {
        status = teardown(s, ask);
    } else if (post && path_ends(r, "/command")) {
        status = phone_command(s, ask);
    }
    cp_val_free(ask);
    return status;
}

/* --- The main loop's side --- */

cp_session *cp_session_open(const cp_session_config *config, const struct in6_addr *phone, const uint8_t shared[32]) {
    cp_session *s = cp_alloc(sizeof(*s));
    s->config = config;
    s->phone = *phone;
    memcpy(s->shared, shared, 32);
    s->visible = true;
    s->night = config->info->night;
    s->timing = s->keep_alive = s->events_listener = s->events = s->tunnel_listener = s->tunnel = s->iap2_fd = -1;
    return s;
}

void cp_session_close(cp_session *s) {
    if (!s) return;
    stop_session(s);
    cp_buf_free(&s->tunnel_in);
    cp_buf_free(&s->tunnel_plain);
    cp_buf_free(&s->to_iap2);
    cp_wipe(s, sizeof(*s));
    free(s);
}

size_t cp_session_poll(const cp_session *s, struct pollfd p[CP_SESSION_FDS]) {
    const struct {
        int fd;
        bool write;
    } all[] = {{s->timing, false},          {s->keep_alive, false}, {s->events_listener, false}, {s->events, s->events_out.len > 0},
               {s->tunnel_listener, false}, {s->tunnel, false},     {s->iap2_fd, s->to_iap2.len > 0}};
    size_t n = 0;
    for (size_t i = 0; i < sizeof(all) / sizeof(all[0]); i++)
        if (all[i].fd >= 0) p[n++] = (struct pollfd){all[i].fd, (short)(all[i].write ? POLLIN | POLLOUT : POLLIN), 0};
    return n;
}

uint64_t cp_session_deadline(const cp_session *s) {
    uint64_t next = cp_now() + CLOCK_MS, iap2 = s->iap2_fd >= 0 ? iap2_link_deadline(&s->iap2.link) : 0;
    if (s->timing >= 0 && s->timing_port && s->ask_at < next) next = s->ask_at;
    if (iap2 && iap2 < next) next = iap2;
    for (size_t i = 0; i < MAX_SOUNDS; i++) /* its first sound isn't announced to this thread */
        if (s->sounds[i].wants_mic && next > cp_now() + 20) next = cp_now() + 20;
    return next;
}

bool cp_session_run(cp_session *s) {
    uint32_t sample;
    if (!run_time(s)) return false;
    if (s->events_listener >= 0 && accept_newest(s->events_listener, &s->events)) {
        uint8_t read[32], write[32];
        cp_keys_events(s->shared, read, write);
        cp_cipher_init(&s->events_cipher, read, write);
        cp_wipe(read, 32);
        cp_wipe(write, 32);
        cp_buf_clear(&s->events_in);
        cp_buf_clear(&s->events_plain);
        cp_buf_clear(&s->events_out);
        s->sequence = 0;
        if (s->live) send_night(s); /* it came after RECORD */
    }
    run_tunnel(s);
    for (size_t i = 0; i < MAX_SOUNDS; i++) {
        sound_stream *a = &s->sounds[i];
        if (!a->wants_mic || !cp_sound_position(a->sound, &sample)) continue;
        a->wants_mic = false;
        a->mic = cp_mic_open(s->config->iface, a->mic_key, &a->mic_config);
        cp_wipe(a->mic_key, 32);
    }
    if (s->video && cp_video_wants_keyframe(s->video)) ask_picture(s);
    if (s->events >= 0 && !run_events(s)) {
        printf("[cp] the phone closed the connection for commands\n");
        close_events(s);
    }
    return true;
}

bool cp_session_live(const cp_session *s) { return s->live; }

/* --- From the user --- */

void cp_session_show(cp_session *s, bool visible) {
    s->visible = visible;
    if (visible) s->wants_menu = false;
    if (s->video) cp_video_show(s->video, visible);
}

bool cp_session_wants_menu(const cp_session *s) { return s->wants_menu; }

void cp_session_touch(cp_session *s, int x, int y, bool down) {
    uint8_t report[CP_TOUCH_REPORT_LEN];
    cp_touch_report(report, &(cp_touch){x, y, down}, 1);
    send_report(s, CP_TOUCH_UUID, report, sizeof(report));
}

void cp_session_turn(cp_session *s, int steps) { send_knob(s, false, false, false, 0, 0, steps); }

static void siri(cp_session *s) {
    enum { PRESSED = 2, RELEASED = 3 };
    for (uint64_t action = PRESSED; action <= RELEASED; action++) {
        cp_val *params, *c = command("requestSiri", &params);
        cp_set(params, "siriAction", cp_int(action));
        send_command(s, c);
    }
}

static void play(cp_session *s, uint8_t button) {
    if (s->sound_taken)
        cp_session_take_sound(s, false); /* the phone then goes on by itself */
    else
        send_button(s, CP_MEDIA_UUID, button);
}

void cp_session_key(cp_session *s, unsigned key) {
    switch (key) {
    case 3: send_knob(s, false, true, false, 0, 0, 0); break;     /* home */
    case 4: send_knob(s, false, false, true, 0, 0, 0); break;     /* back */
    case 23: send_knob(s, true, false, false, 0, 0, 0); break;    /* the knob is pressed */
    case 19: send_knob(s, false, false, false, 0, -1, 0); break;  /* up */
    case 20: send_knob(s, false, false, false, 0, 1, 0); break;   /* down */
    case 21: send_knob(s, false, false, false, -1, 0, 0); break;  /* left */
    case 22: send_knob(s, false, false, false, 1, 0, 0); break;   /* right */
    case 5: send_button(s, CP_PHONE_UUID, CP_PHONE_HOOK); break;  /* answer */
    case 6: send_button(s, CP_PHONE_UUID, CP_PHONE_DROP); break;  /* hang up */
    case 85: play(s, CP_MEDIA_PLAY_PAUSE); break;
    case 87: send_button(s, CP_MEDIA_UUID, CP_MEDIA_NEXT); break;
    case 88: send_button(s, CP_MEDIA_UUID, CP_MEDIA_PREV); break;
    case 126: play(s, CP_MEDIA_PLAY); break;
    case 127: send_button(s, CP_MEDIA_UUID, CP_MEDIA_PAUSE); break;
    case 84: case 219: case 231: siri(s); break;                  /* search, assistant, voice */
    case 65538: open_app(s, "maps:"); break;                      /* navigation */
    case 280: cp_session_turn(s, -1); break;
    case 281: cp_session_turn(s, 1); break;
    default: printf("[cp] nothing to do for key %u\n", key);
    }
}

void cp_session_night(cp_session *s, bool night) {
    if (night == s->night) return;
    s->night = night;
    if (s->live) send_night(s);
}

void cp_session_take_sound(cp_session *s, bool take) {
    enum { SOUND = 2, TAKE = 1, UNTAKE = 2, USER_WANTS = 500, ANYTIME = 100 };
    cp_val *params, *c = command("changeModes", &params);
    s->sound_taken = take;
    cp_val *r = cp_add(cp_set(params, "resources", cp_array()), cp_dict());
    cp_set(r, "resourceID", cp_int(SOUND));
    cp_set(r, "transferType", cp_int(take ? TAKE : UNTAKE));
    if (take) {
        cp_set(r, "transferPriority", cp_int(USER_WANTS));
        cp_set(r, "takeConstraint", cp_int(ANYTIME));
        cp_set(r, "borrowConstraint", cp_int(ANYTIME));
        cp_set(r, "unborrowConstraint", cp_int(ANYTIME));
    }
    send_command(s, c);
}
