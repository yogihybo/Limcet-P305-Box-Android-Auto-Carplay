/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#ifndef CP_MDNS_H
#define CP_MDNS_H

#include "cp_buf.h"
#include "cp_net.h"

/* Announces our CarPlay service on the Wi-Fi network (multicast DNS, "Bonjour"), like Avahi would. */
typedef struct {
    cp_buf kind, instance, host; /* names as they are sent */
    cp_buf records;              /* the whole answer: always the same one */
} cp_mdns;

typedef struct {
    const char *name;
    uint16_t port;
    const char *device_id;
    const char *source_version;
    const char *pairing_id;
    const char *public_key; /* hexadecimal */
    struct in6_addr address;
} cp_mdns_service;

void cp_mdns_init(cp_mdns *m, const cp_mdns_service *s);
void cp_mdns_free(cp_mdns *m);
/* Whether a packet asks for our service. `unicast`: the answer goes to the sender only. */
bool cp_mdns_asked(const cp_mdns *m, const uint8_t *packet, size_t len, bool *unicast);

int cp_mdns_socket(const cp_iface *f); /* negative if it fails */
bool cp_mdns_send(int fd, const cp_iface *f, const cp_buf *packet, const struct sockaddr_in6 *to); /* to NULL: everybody */
void cp_mdns_serve(const cp_mdns *m, int fd, const cp_iface *f); /* answers what has come */
void cp_mdns_question(cp_buf *out); /* asks for every CarPlay service, for the self-test */

#endif
