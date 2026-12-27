/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#ifndef IAP2_CONN_H
#define IAP2_CONN_H

#include "iap2_link.h"
#include "iap2_session.h"

/* The iAP2 link to a phone and what is said over it, on a connected socket: Bluetooth, or `inside` a
 * CarPlay session, where it goes on when the phone drops Bluetooth. */
typedef struct {
    int fd;
    iap2_link link;
    iap2_session session;
    cp_buf in; /* of the control session */
    iap2_step told; /* the last step that was logged */
    uint64_t now;
} iap2_conn;

void iap2_conn_open(iap2_conn *c, int fd, const iap2_config *config, const cp_auth_chip *chip, bool inside);
void iap2_conn_close(iap2_conn *c);
/* Reads what has come, does what is due, and sends. False if the connection is over. */
bool iap2_conn_run(iap2_conn *c);

#endif
