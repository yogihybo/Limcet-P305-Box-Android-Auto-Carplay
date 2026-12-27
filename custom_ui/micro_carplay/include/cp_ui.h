/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#ifndef CP_UI_H
#define CP_UI_H

#include "cp_buf.h"

#include <poll.h>

/* The socket custom_ui talks to. The same lines as Android Auto's program understands:
 * STATUS, SHOW, HIDE, FOCUS, RESUME, NATIVE, NIGHT 0|1, AUDIOFOCUS 0|1 and EQ get one line back,
 * KEY n, ROTARY n and TOUCH x y DOWN|MOVE|UP get none. */
#define CP_UI_CLIENTS 16 /* custom_ui keeps about ten: the screens, touch, knob, buttons ... */

typedef struct {
    int listener;
    char path[108];
    struct {
        int fd; /* 0: this place is free */
        cp_buf in;
    } clients[CP_UI_CLIENTS];
    const char *(*command)(const char *line); /* returns the answer or NULL */
} cp_ui;

bool cp_ui_open(cp_ui *u, const char *path, const char *(*command)(const char *));
size_t cp_ui_poll(const cp_ui *u, struct pollfd p[CP_UI_CLIENTS + 1]);
void cp_ui_run(cp_ui *u);
void cp_ui_close(cp_ui *u);

#endif
