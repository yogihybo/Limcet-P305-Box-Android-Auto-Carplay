/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#ifndef CP_BLUETOOTH_H
#define CP_BLUETOOTH_H

#include "cp_buf.h"

/* Offers CarPlay to phones over Bluetooth. BlueZ does the work: we tell it about our services over
 * D-Bus, and it hands us a socket when a phone connects. Pairing is custom_ui's business. */
typedef struct DBusConnection DBusConnection;

typedef struct {
    DBusConnection *bus;
    char address[18]; /* the adapter's, "AA:BB:CC:DD:EE:FF" */
    void (*connected)(void *ctx, int fd, const char *phone);
    void *ctx;
} cp_bluetooth;

bool cp_bluetooth_open(cp_bluetooth *b, void (*connected)(void *, int, const char *), void *ctx);
bool cp_bluetooth_offer(cp_bluetooth *b);  /* registers the services */
bool cp_bluetooth_offered(cp_bluetooth *b); /* asks BlueZ whether the adapter shows them */
int cp_bluetooth_fd(cp_bluetooth *b);
bool cp_bluetooth_run(cp_bluetooth *b); /* false if the bus is gone */
/* Drops the connection to a phone, "AA:BB:CC:DD:EE:FF". Doesn't wait for it. */
void cp_bluetooth_disconnect(cp_bluetooth *b, const char *phone);
void cp_bluetooth_close(cp_bluetooth *b); /* BlueZ then forgets the services */

#endif
