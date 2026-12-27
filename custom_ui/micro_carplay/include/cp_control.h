/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#ifndef CP_CONTROL_H
#define CP_CONTROL_H

#include "cp_info.h"
#include "cp_pair.h"
#include "cp_rtsp.h"

/* The control connection: the phone connects to us over Wi-Fi and sends requests. No input or output
 * here: feed what came, send what is in `out`. Pairing is handled here, the session by `session`. */
typedef struct {
    const cp_identity *id;
    const char *dir; /* where paired phones are kept */
    const cp_auth_chip *chip;
    const cp_info *info;
    /* A request once the connection is encrypted. Returns the status, and leaves the answer's property
     * list in `body` if there is one. */
    int (*session)(void *ctx, const cp_request *r, const uint8_t shared[32], cp_buf *body);
} cp_control_config;

typedef struct {
    const cp_control_config *config;
    cp_pair_setup setup;
    cp_pair_verify verify;
    bool encrypted; /* since pair-verify */
    cp_cipher cipher;
    cp_buf in, plain, out;
    void *ctx; /* for session() */
} cp_control;

void cp_control_init(cp_control *c, const cp_control_config *config);
void cp_control_free(cp_control *c);
/* Handles what is in `in`. False if the connection has to be closed; send `out` first in any case. */
bool cp_control_handle(cp_control *c);

#endif
