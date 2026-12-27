/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#include "iap2_conn.h"

#include "cp_net.h"
#include "iap2_msg.h"

#include <stdio.h>
#include <string.h>
#include <unistd.h>

/* A file the phone offers, such as a song's picture. We take it and throw it away. */
static void file(iap2_conn *c, const uint8_t *data, size_t len) {
    enum { OFFER = 4, ONLY = 0xc0, LAST = 0x40, START = 1, SUCCESS = 5 };
    if (len < 2) return;
    uint8_t answer[2] = {data[0], data[1] == OFFER ? START : SUCCESS};
    if (data[1] == OFFER || data[1] == ONLY || data[1] == LAST) iap2_link_send(&c->link, IAP2_FILE_SESSION, answer, 2, c->now);
}

static void deliver(void *ctx, uint8_t session, const uint8_t *data, size_t len) {
    iap2_conn *c = ctx;
    if (session == IAP2_CONTROL_SESSION)
        cp_buf_put(&c->in, data, len);
    else
        file(c, data, len);
}

void iap2_conn_open(iap2_conn *c, int fd, const iap2_config *config, const cp_auth_chip *chip, bool inside) {
    memset(c, 0, sizeof(*c));
    c->fd = fd;
    cp_nonblocking(fd);
    iap2_link_init(&c->link, deliver, c);
    iap2_session_init(&c->session, config, chip);
    c->link.ours.control_version = 2;
    if (inside)
        iap2_link_start_inside(&c->link, cp_now());
    else
        iap2_link_start(&c->link, cp_now());
}

void iap2_conn_close(iap2_conn *c) {
    if (c->fd >= 0) close(c->fd);
    iap2_link_free(&c->link);
    cp_buf_free(&c->in);
    c->fd = -1;
}

bool iap2_conn_run(iap2_conn *c) {
    static const char *const steps[] = {"identifying", "the phone accepted who we are", "the phone accepted the Apple chip"};
    cp_buf raw = {0}, msg = {0}, out = {0};
    int got;
    c->now = cp_now();
    while ((got = cp_receive(c->fd, &raw)) > 0) {
        iap2_link_feed(&c->link, raw.data, raw.len, c->now);
        cp_buf_clear(&raw);
    }
    if (got < 0) iap2_link_closed(&c->link);
    while (iap2_msg_take(&c->in, &msg)) {
        bool started = c->session.started;
        iap2_session_handle(&c->session, &msg, &out);
        if (c->session.step != c->told && c->session.step != IAP2_FAILED) printf("[cp] iAP2: %s\n", steps[c->session.step]);
        c->told = c->session.step;
        if (c->session.started && !started) printf("[cp] iAP2: told the phone to start CarPlay\n");
        /* One message at a time: the link doesn't join them. */
        cp_buf one = {0};
        while (iap2_msg_take(&out, &one)) iap2_link_send(&c->link, IAP2_CONTROL_SESSION, one.data, one.len, c->now);
        cp_buf_free(&one);
    }
    c->now = cp_now(); /* the Apple chip takes its time */
    iap2_link_tick(&c->link, c->now);
    bool alive = cp_flush(c->fd, &c->link.out) && c->link.state != IAP2_DEAD && c->session.step != IAP2_FAILED;
    if (c->link.why_dead) printf("[cp] iAP2: %s\n", c->link.why_dead);
    cp_buf_free(&raw);
    cp_buf_free(&msg);
    cp_buf_free(&out);
    return alive;
}
