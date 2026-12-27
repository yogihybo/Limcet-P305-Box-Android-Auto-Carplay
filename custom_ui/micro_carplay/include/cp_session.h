/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#ifndef CP_SESSION_H
#define CP_SESSION_H

#include "cp_info.h"
#include "cp_net.h"
#include "cp_rtsp.h"
#include "iap2_conn.h"

#include <poll.h>

/* A CarPlay session, from the phone's first SETUP until it leaves: opens the video and sound streams it
 * asks for, keeps the clocks together, and sends touches, buttons and commands. Lives in the main
 * thread, and never waits. */
typedef struct {
    const cp_iface *iface;
    const cp_info *info;
    const iap2_config *iap2;
    const cp_auth_chip *chip;
    void (*disconnect_bluetooth)(const char *phone); /* the phone asks for it once Wi-Fi carries everything */
} cp_session_config;

typedef struct cp_session cp_session;

cp_session *cp_session_open(const cp_session_config *config, const struct in6_addr *phone, const uint8_t shared[32]);
void cp_session_close(cp_session *s);

/* Handles SETUP, RECORD, TEARDOWN and what is posted to /command and /feedback. Returns the status. */
int cp_session_request(cp_session *s, const cp_request *r, cp_buf *body);

/* What to wait for. Returns how many of `p` it used. */
#define CP_SESSION_FDS 8
size_t cp_session_poll(const cp_session *s, struct pollfd p[CP_SESSION_FDS]);
uint64_t cp_session_deadline(const cp_session *s);
/* Does what is due. False if the phone went silent: close the connection then. */
bool cp_session_run(cp_session *s);

bool cp_session_live(const cp_session *s); /* since RECORD */

/* --- From the user --- */

void cp_session_show(cp_session *s, bool visible);
bool cp_session_wants_menu(const cp_session *s); /* the user pressed our icon in CarPlay; until shown again */
void cp_session_touch(cp_session *s, int x, int y, bool down);
void cp_session_key(cp_session *s, unsigned android_key); /* as Android Auto numbers them */
void cp_session_turn(cp_session *s, int steps);
void cp_session_night(cp_session *s, bool night);
void cp_session_take_sound(cp_session *s, bool take); /* the car wants it: the phone pauses its music */

#endif
