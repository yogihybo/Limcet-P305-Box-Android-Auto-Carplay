/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#include "iap2_session.h"

#include "iap2_msg.h"

#include <stdio.h>
#include <string.h>

/* The messages we may send and want to receive. The phone checks these against what we do. */
static const uint16_t SENT[] = {0xa101, 0x5703, 0x5000, 0x5002, 0x5003, 0x5200, 0x5203, 0xfffb,
                                0xae00, 0xae02, 0x4157, 0x4159, 0x4154, 0x4156, 0x4301};
static const uint16_t RECEIVED[] = {0xea00, 0xea01, 0xa100, 0xa102, 0x4e0d, 0x4e0e, 0x5702, 0x5001, 0x5201,
                                    0x5202, 0x5204, 0xfffa, 0xfffc, 0xae01, 0x4158, 0x4155, 0x4e0b, 0x4300};

static void put_ids(cp_buf *b, uint16_t id, const uint16_t *ids, size_t count) {
    size_t mark = iap2_group_begin(b, id);
    for (size_t i = 0; i < count; i++) cp_buf_be(b, ids[i], 2);
    iap2_group_end(b, mark);
}

static size_t begin_part(cp_buf *b, uint16_t id, uint16_t number, const char *name) {
    size_t mark = iap2_group_begin(b, id);
    iap2_put_u16(b, 0, number);
    iap2_put_text(b, 1, name);
    return mark;
}

void iap2_put_identification(cp_buf *b, const iap2_config *c, unsigned without) {
    static const char languages[] = "en\0de"; /* two texts in one parameter */
    static const uint8_t gasoline = 0;
    size_t part, msg = iap2_msg_begin(b, IAP2_IDENTIFICATION);
    iap2_put_text(b, 0, c->name);
    iap2_put_text(b, 1, c->brand); /* model */
    iap2_put_text(b, 2, c->brand); /* manufacturer */
    iap2_put_text(b, 3, "0123456"); /* serial number */
    iap2_put_text(b, 4, "1.0.0"); /* firmware */
    iap2_put_text(b, 5, "1.0"); /* hardware */
    put_ids(b, 6, SENT, sizeof(SENT) / sizeof(SENT[0]));
    put_ids(b, 7, RECEIVED, sizeof(RECEIVED) / sizeof(RECEIVED[0]));
    iap2_put_u8(b, 8, 0); /* gives no power */
    iap2_put_u16(b, 9, 20);

    /* The phone wants to know one app protocol, although we don't use any. */
    part = iap2_group_begin(b, 10);
    iap2_put_u8(b, 0, 1);
    iap2_put_text(b, 1, "dev.f-io.livi");
    iap2_put_u8(b, 2, 4); /* don't look for an app */
    iap2_group_end(b, part);

    iap2_put_text(b, 12, "en");
    iap2_put(b, 13, languages, sizeof(languages));

    part = begin_part(b, 17, 0, "blue"); /* Bluetooth */
    iap2_put_flag(b, 2);
    iap2_put(b, 3, c->bt_mac, 6);
    /* LIVI repeats the name and the flag here, and phones accept it. */
    iap2_put_text(b, 4, "blue");
    iap2_put_flag(b, 5);
    iap2_group_end(b, part);

    if (!(without & IAP2_NO_VEHICLE)) {
        part = begin_part(b, 20, 0, c->name);
        iap2_put(b, 2, &gasoline, 1);
        iap2_put_text(b, 6, c->name);
        iap2_put_text(b, 8, c->name);
        iap2_group_end(b, part);
    }
    if (!(without & IAP2_NO_STATUS)) {
        part = begin_part(b, 21, 0, c->name);
        iap2_put_flag(b, 3); /* range */
        iap2_put_flag(b, 4); /* outside temperature */
        iap2_put_flag(b, 6); /* low range */
        iap2_put_flag(b, 9); /* range on gasoline */
        iap2_group_end(b, part);
    }
    if (!(without & IAP2_NO_LOCATION)) {
        part = begin_part(b, 22, 0, c->name);
        iap2_put_flag(b, 17);
        iap2_put_flag(b, 18);
        iap2_group_end(b, part);
    }

    part = begin_part(b, 24, 1, c->ssid); /* wireless CarPlay */
    iap2_put_flag(b, 2);
    iap2_put_u16(b, 3, 1);
    iap2_put_flag(b, 4); /* supports CarPlay */
    iap2_put_flag(b, 5);
    iap2_group_end(b, part);

    part = begin_part(b, 30, 0, c->name); /* route guidance: how much of each text and list we take */
    for (uint16_t i = 2; i <= 8; i++) iap2_put_u16(b, i, i == 6 || i == 8 ? 50 : 128);
    iap2_group_end(b, part);
    iap2_msg_end(b, msg);
}

static void put_wifi(cp_buf *b, const iap2_config *c) {
    size_t msg = iap2_msg_begin(b, IAP2_WIFI_CONFIG);
    iap2_put_text(b, 1, c->ssid);
    iap2_put_text(b, 2, c->passphrase);
    iap2_put_u8(b, 3, 2); /* WPA2 */
    iap2_put_u8(b, 4, c->channel);
    iap2_msg_end(b, msg);
}

static void put_flags(cp_buf *b, const uint8_t *ids, size_t count) {
    for (size_t i = 0; i < count; i++) iap2_put_flag(b, ids[i]);
}

/* Asks the phone to tell us about these things from now on. Same choice as LIVI. */
static void put_subscriptions(cp_buf *b) {
    static const uint8_t song[] = {1, 4, 6, 12, 26}; /* title, length, album, artist, picture */
    static const uint8_t playing[] = {0, 1, 7, 16};  /* state, position, app name and id */
    static const struct {
        uint16_t msg;
        uint8_t count, ids[6];
    } others[] = {
        {0x5200, 4, {1, 2, 3, 4}},       /* route guidance */
        {0xae00, 3, {4, 5, 6}},          /* the phone's battery */
        {0x4157, 3, {0, 4, 5}},          /* signal strength, network name */
        {0x4154, 6, {0, 1, 2, 3, 4, 11}}, /* calls: number, name, state, direction, id, why it ended */
    };
    size_t msg = iap2_msg_begin(b, 0x5000), part = iap2_group_begin(b, 0);
    put_flags(b, song, sizeof(song));
    iap2_group_end(b, part);
    part = iap2_group_begin(b, 1);
    put_flags(b, playing, sizeof(playing));
    iap2_group_end(b, part);
    iap2_msg_end(b, msg);
    for (size_t i = 0; i < sizeof(others) / sizeof(others[0]); i++) {
        msg = iap2_msg_begin(b, others[i].msg);
        put_flags(b, others[i].ids, others[i].count);
        iap2_msg_end(b, msg);
    }
}

void iap2_session_start(iap2_session *s, cp_buf *b) {
    const iap2_config *c = s->config;
    s->start_wanted = !c->address;
    if (!c->address) return;
    size_t msg = iap2_msg_begin(b, IAP2_CARPLAY_START_SESSION);
    size_t part = iap2_group_begin(b, 1);
    iap2_put_text(b, 0, c->ssid);
    iap2_put_text(b, 1, c->passphrase);
    iap2_put_u8(b, 2, c->channel);
    iap2_put_text(b, 3, c->address);
    iap2_group_end(b, part);
    iap2_put_u32(b, 2, c->port);
    iap2_put_text(b, 3, c->device_id);
    iap2_put_text(b, 4, c->public_key);
    iap2_put_text(b, 5, c->source_version);
    iap2_msg_end(b, msg);
    s->started = true;
}

void iap2_session_init(iap2_session *s, const iap2_config *config, const cp_auth_chip *chip) {
    memset(s, 0, sizeof(*s));
    s->config = config;
    s->chip = chip;
}

static void fail(iap2_session *s, const char *why) {
    s->step = IAP2_FAILED;
    s->why = why;
    fprintf(stderr, "[cp] iAP2: %s\n", why);
}

static void identify(iap2_session *s, const cp_buf *msg, cp_buf *out) {
    static const struct {
        uint16_t param;
        unsigned part;
    } droppable[] = {{20, IAP2_NO_VEHICLE}, {21, IAP2_NO_STATUS}, {22, IAP2_NO_LOCATION}};
    size_t len, n;
    const uint8_t *params = iap2_params_of(msg, &len), *v;
    unsigned drop = 0;
    switch (iap2_msg_id(msg)) {
    case IAP2_START_IDENTIFICATION:
        iap2_put_identification(out, s->config, s->without);
        break;
    case IAP2_IDENTIFICATION_ACCEPTED:
        s->step = IAP2_AUTHENTICATING;
        break;
    case IAP2_IDENTIFICATION_REJECTED:
        for (size_t i = 0; i < 3; i++)
            if (iap2_param(params, len, droppable[i].param, &v, &n)) drop |= droppable[i].part;
        if (!(drop & ~s->without)) {
            fail(s, "the phone refused our identification");
            break;
        }
        s->without |= drop;
        iap2_put_identification(out, s->config, s->without);
        break;
    default:
        fail(s, "unexpected message during identification");
    }
}

static void authenticate(iap2_session *s, const cp_buf *msg, cp_buf *out) {
    size_t len, n, mark;
    const uint8_t *params = iap2_params_of(msg, &len), *challenge;
    cp_buf answer = {0};
    switch (iap2_msg_id(msg)) {
    case IAP2_REQUEST_CERTIFICATE:
        if (!s->chip->certificate(s->chip->ctx, &answer)) {
            fail(s, "the Apple chip gave no certificate");
            break;
        }
        mark = iap2_msg_begin(out, IAP2_CERTIFICATE);
        iap2_put(out, 0, answer.data, answer.len);
        iap2_msg_end(out, mark);
        break;
    case IAP2_REQUEST_CHALLENGE:
        if (!iap2_param(params, len, 0, &challenge, &n)) {
            fail(s, "a challenge without data");
        } else if (!s->chip->sign(s->chip->ctx, challenge, n, &answer)) {
            fail(s, "the Apple chip didn't sign");
        } else {
            mark = iap2_msg_begin(out, IAP2_CHALLENGE_RESPONSE);
            iap2_put(out, 0, answer.data, answer.len);
            iap2_msg_end(out, mark);
        }
        break;
    case IAP2_AUTH_SUCCEEDED:
        s->step = IAP2_READY;
        put_subscriptions(out);
        break;
    case IAP2_AUTH_FAILED:
        fail(s, "the phone refused the Apple chip's proof");
        break;
    default:
        fail(s, "unexpected message during authentication");
    }
    cp_buf_free(&answer);
}

void iap2_session_handle(iap2_session *s, const cp_buf *msg, cp_buf *out) {
    if (s->step == IAP2_IDENTIFYING) {
        identify(s, msg, out);
    } else if (s->step == IAP2_AUTHENTICATING) {
        authenticate(s, msg, out);
    } else if (s->step == IAP2_READY) {
        if (iap2_msg_id(msg) == IAP2_REQUEST_WIFI_CONFIG) put_wifi(out, s->config);
        if (iap2_msg_id(msg) == IAP2_CARPLAY_AVAILABILITY) iap2_session_start(s, out);
    }
}
