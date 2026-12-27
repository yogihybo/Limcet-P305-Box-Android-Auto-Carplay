/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#ifndef IAP2_SESSION_H
#define IAP2_SESSION_H

#include "cp_pair.h"

/* What is said over the iAP2 link to get wireless CarPlay going: who we are, proof from the Apple
 * chip, the Wi-Fi details, and the address where our CarPlay service listens. */

enum { /* parts of the identification the phone may refuse; it is then sent again without them */
    IAP2_NO_VEHICLE = 1,
    IAP2_NO_STATUS = 2,
    IAP2_NO_LOCATION = 4,
};

typedef struct {
    const char *name;
    const char *brand;
    uint8_t bt_mac[6];
    const char *ssid;
    const char *passphrase;
    uint8_t channel;
    const char *address; /* our IPv6 link-local address on the Wi-Fi network, NULL until there is one */
    uint16_t port;
    const char *device_id;
    const char *public_key; /* hexadecimal */
    const char *source_version;
} iap2_config;

typedef enum { IAP2_IDENTIFYING, IAP2_AUTHENTICATING, IAP2_READY, IAP2_FAILED } iap2_step;

typedef struct {
    iap2_step step;
    const char *why; /* it failed */
    unsigned without;
    bool started; /* the phone was told to start CarPlay */
    bool start_wanted; /* it asked before we had an address */
    const iap2_config *config;
    const cp_auth_chip *chip;
} iap2_session;

void iap2_session_init(iap2_session *s, const iap2_config *config, const cp_auth_chip *chip);
/* Takes one message from the phone and appends the answers, whole messages, to `out`. */
void iap2_session_handle(iap2_session *s, const cp_buf *msg, cp_buf *out);
/* Call when the address becomes known, if start_wanted. */
void iap2_session_start(iap2_session *s, cp_buf *out);

void iap2_put_identification(cp_buf *out, const iap2_config *c, unsigned without);

#endif
