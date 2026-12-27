/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#include "cp_ui.h"

#include "cp_net.h"

#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#define MAX_LINE 200

bool cp_ui_open(cp_ui *u, const char *path, const char *(*command)(const char *)) {
    struct sockaddr_un a = {.sun_family = AF_UNIX};
    memset(u, 0, sizeof(*u));
    u->command = command;
    snprintf(u->path, sizeof(u->path), "%s", path);
    memcpy(a.sun_path, u->path, sizeof(a.sun_path));
    u->listener = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
    unlink(path);
    if (u->listener >= 0 && bind(u->listener, (struct sockaddr *)&a, sizeof(a)) == 0 && listen(u->listener, 4) == 0) return true;
    perror(path);
    return false;
}

size_t cp_ui_poll(const cp_ui *u, struct pollfd p[CP_UI_CLIENTS + 1]) {
    size_t n = 0;
    p[n++] = (struct pollfd){u->listener, POLLIN, 0};
    for (size_t i = 0; i < CP_UI_CLIENTS; i++)
        if (u->clients[i].fd) p[n++] = (struct pollfd){u->clients[i].fd, POLLIN, 0};
    return n;
}

static void drop(cp_ui *u, size_t i) {
    close(u->clients[i].fd);
    u->clients[i].fd = 0;
    cp_buf_free(&u->clients[i].in);
}

static bool run_client(cp_ui *u, size_t i) {
    cp_buf *in = &u->clients[i].in;
    int got;
    while ((got = cp_receive(u->clients[i].fd, in)) > 0) {}
    uint8_t *end;
    while (in->len && (end = memchr(in->data, '\n', in->len))) {
        size_t len = (size_t)(end - in->data);
        *end = 0;
        const char *answer = u->command((const char *)in->data);
        cp_buf_drop(in, len + 1);
        if (answer && send(u->clients[i].fd, answer, strlen(answer), MSG_NOSIGNAL) < 0) return false;
    }
    return got == 0 && in->len <= MAX_LINE;
}

void cp_ui_run(cp_ui *u) {
    int fd;
    while ((fd = accept4(u->listener, NULL, NULL, SOCK_CLOEXEC | SOCK_NONBLOCK)) >= 0) {
        size_t i = 0;
        while (i < CP_UI_CLIENTS && u->clients[i].fd) i++;
        if (i == CP_UI_CLIENTS) drop(u, i = 0); /* a client that forgot to close */
        u->clients[i].fd = fd;
    }
    for (size_t i = 0; i < CP_UI_CLIENTS; i++)
        if (u->clients[i].fd && !run_client(u, i)) drop(u, i);
}

void cp_ui_close(cp_ui *u) {
    for (size_t i = 0; i < CP_UI_CLIENTS; i++)
        if (u->clients[i].fd) drop(u, i);
    if (u->listener > 0) {
        close(u->listener);
        unlink(u->path);
    }
    u->listener = 0;
}
