/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#include "cp_media.h"

#include "../../micro_aap/include/aap_video.h"
#include "cp_screen.h"

#include <poll.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/eventfd.h>
#include <sys/socket.h>
#include <unistd.h>

#define PIECE 65536

struct cp_video {
    pthread_t thread;
    int listener, wake;
    atomic_bool stop, visible, keyframe;
    uint8_t key[32];
    /* The thread's own. The decoder is the program Android Auto uses too. */
    aap_video_sink_t *decoder;
    bool open, shown;
    unsigned pictures;
    uint64_t retry_at;
};

static void show(cp_video *v) {
    bool visible = atomic_load(&v->visible);
    if (visible == v->shown) return;
    aap_video_sink_set_visible(v->decoder, visible);
    v->shown = visible;
}

static void decode(void *ctx, const uint8_t *data, size_t len) {
    cp_video *v = ctx;
    if (v->open && aap_video_sink_failed(v->decoder)) {
        fprintf(stderr, "[cp] the video decoder failed, starting it again\n");
        v->open = false;
        atomic_store(&v->keyframe, true);
    }
    if (!v->open && cp_now() >= v->retry_at) {
        v->open = aap_video_sink_open(v->decoder);
        v->retry_at = cp_now() + 5000;
    }
    if (!v->open) return;
    show(v);
    if (aap_video_sink_decode(v->decoder, data, len) && !v->pictures++) printf("[cp] the first picture is on the screen\n");
}

/* Reads from the phone until it leaves, the data is no use, or we have to stop. */
static void receive(cp_video *v, int fd) {
    cp_screen s;
    cp_screen_init(&s, v->key, decode, v);
    while (!atomic_load(&v->stop)) {
        struct pollfd p[2] = {{fd, POLLIN, 0}, {v->wake, POLLIN, 0}};
        if (poll(p, 2, -1) < 0) continue;
        if (p[1].revents) {
            uint64_t n;
            if (read(v->wake, &n, sizeof(n)) > 0) show(v);
        }
        if (!p[0].revents) continue;
        uint8_t *at = cp_buf_grow(&s.in, PIECE);
        ssize_t n = recv(fd, at, PIECE, 0);
        s.in.len -= (size_t)(PIECE - (n > 0 ? n : 0));
        if (n <= 0 || !cp_screen_run(&s)) break;
    }
    cp_screen_free(&s);
}

static void *run(void *arg) {
    cp_video *v = arg;
    while (!atomic_load(&v->stop)) {
        struct pollfd p[2] = {{v->listener, POLLIN, 0}, {v->wake, POLLIN, 0}};
        if (poll(p, 2, -1) < 0) continue;
        if (p[1].revents) {
            uint64_t n;
            if (read(v->wake, &n, sizeof(n)) > 0) show(v);
        }
        if (!p[0].revents) continue;
        int fd = accept4(v->listener, NULL, NULL, SOCK_CLOEXEC);
        if (fd < 0) continue;
        printf("[cp] video starts\n");
        receive(v, fd);
        close(fd);
        aap_video_sink_close(v->decoder);
        v->open = false;
    }
    return NULL;
}

cp_video *cp_video_open(const cp_iface *f, const uint8_t key[32], bool visible, uint16_t *port) {
    cp_video *v = cp_alloc(sizeof(*v));
    memcpy(v->key, key, 32);
    atomic_init(&v->visible, visible);
    v->shown = true; /* what a new decoder does */
    v->decoder = aap_video_sink_create();
    v->listener = cp_listen(f, 0);
    v->wake = eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
    *port = v->listener < 0 ? 0 : cp_local_port(v->listener);
    if (v->decoder && *port && v->wake >= 0 && pthread_create(&v->thread, NULL, run, v) == 0) return v;
    if (v->listener >= 0) close(v->listener);
    if (v->wake >= 0) close(v->wake);
    aap_video_sink_destroy(v->decoder);
    free(v);
    return NULL;
}

static void wake(cp_video *v) {
    uint64_t one = 1;
    if (write(v->wake, &one, sizeof(one)) < 0) perror("[cp] video");
}

void cp_video_show(cp_video *v, bool visible) {
    atomic_store(&v->visible, visible);
    wake(v);
}

bool cp_video_wants_keyframe(cp_video *v) { return atomic_exchange(&v->keyframe, false); }

void cp_video_close(cp_video *v) {
    if (!v) return;
    atomic_store(&v->stop, true);
    wake(v);
    pthread_join(v->thread, NULL);
    printf("[cp] video ended after %u pictures\n", v->pictures);
    aap_video_sink_destroy(v->decoder);
    close(v->listener);
    close(v->wake);
    explicit_bzero(v->key, sizeof(v->key));
    free(v);
}
