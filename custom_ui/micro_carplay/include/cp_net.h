/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#ifndef CP_NET_H
#define CP_NET_H

#include "cp_buf.h"

#include <netinet/in.h>

uint64_t cp_now(void); /* milliseconds since the start */

typedef struct {
    char name[16];
    unsigned index;
    char mac[18]; /* "AA:BB:CC:DD:EE:FF" */
    struct in6_addr address;
    char address_text[INET6_ADDRSTRLEN];
} cp_iface;

/* Switches IPv6 on or off for an interface. Returns how it was: 1 on, 0 off, -1 if there is no such one. */
int cp_ipv6_switch(const char *name, bool on);
/* CarPlay over Wi-Fi uses only link-local IPv6 addresses. The kernel makes one once the access point is
 * up; false while there is none that can be used. */
bool cp_iface_find(cp_iface *f, const char *name);
int cp_listen(const cp_iface *f, uint16_t port); /* negative if it fails. Port 0 takes a free one */
int cp_udp(const cp_iface *f); /* on a free port */
uint16_t cp_local_port(int fd); /* 0 if it fails */
bool cp_nonblocking(int fd);
/* Sends what it can from the front of `out`. False if the connection is broken. */
bool cp_flush(int fd, cp_buf *out);
/* Appends what has come. 1: got something, 0: nothing there, -1: closed. */
int cp_receive(int fd, cp_buf *in);

/* What the access point says about itself: hostapd's settings, with this box's own password. */
typedef struct {
    char ssid[33];
    char passphrase[64];
    uint8_t channel;
} cp_wifi;
bool cp_wifi_read(cp_wifi *w, const char *path);

#endif
