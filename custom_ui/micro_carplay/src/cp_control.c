/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#include "cp_control.h"

#include <openssl/crypto.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

#define PAIRING "application/pairing+tlv8"
#define BINARY "application/octet-stream"
#define PLIST "application/x-apple-binary-plist"

void cp_control_init(cp_control *c, const cp_control_config *config) {
    memset(c, 0, sizeof(*c));
    c->config = config;
}

void cp_control_free(cp_control *c) {
    cp_buf_free(&c->in);
    cp_buf_free(&c->plain);
    cp_buf_free(&c->out);
    OPENSSL_cleanse(c, sizeof(*c)); /* it held keys */
}

static bool ends_with(const char *s, const char *end) {
    size_t n = strlen(s), m = strlen(end);
    return n >= m && strcasecmp(s + n - m, end) == 0;
}

static int answer(cp_control *c, const cp_request *r, const char **type, cp_buf *body) {
    const cp_control_config *k = c->config;
    bool options = strcmp(r->method, "OPTIONS") == 0;
    bool pairing = ends_with(r->path, "/info") || ends_with(r->path, "/pair-setup") ||
                   ends_with(r->path, "/pair-verify") || ends_with(r->path, "/auth-setup");
    if (!c->encrypted && !options && !pairing) return 470;
    if (options) return 200;
    bool session = !strcmp(r->method, "SETUP") || !strcmp(r->method, "RECORD") || !strcmp(r->method, "TEARDOWN");
    if (session) {
        *type = PLIST;
        return k->session ? k->session(c->ctx, r, c->verify.shared, body) : 500;
    }
    if (ends_with(r->path, "/pair-setup")) {
        *type = PAIRING;
        cp_pair_setup_handle(&c->setup, k->id, k->dir, r->body.data, r->body.len, body);
        return 200;
    }
    if (ends_with(r->path, "/pair-verify")) {
        *type = PAIRING;
        cp_pair_verify_handle(&c->verify, k->id, k->dir, r->body.data, r->body.len, body);
        return 200;
    }
    if (ends_with(r->path, "/auth-setup")) {
        *type = BINARY;
        cp_auth_result result = cp_auth_setup(k->chip, r->body.data, r->body.len, body);
        return result == CP_AUTH_OK ? 200 : result == CP_AUTH_BAD_REQUEST ? 400 : 500;
    }
    if (ends_with(r->path, "/info")) {
        cp_val *info = cp_info_build(k->info);
        *type = PLIST;
        cp_plist_encode(body, info);
        cp_val_free(info);
        return 200;
    }
    *type = PLIST;
    return k->session ? k->session(c->ctx, r, c->verify.shared, body) : 500;
}

static void handle(cp_control *c, const cp_request *r) {
    const char *type = NULL;
    cp_buf body = {0}, response = {0};
    int status = answer(c, r, &type, &body);
    if (status != 200 || !ends_with(r->path, "/feedback")) /* that one comes every second or two */
        fprintf(stderr, "[cp] phone: %.15s %.100s (%zu bytes): %d\n", r->method, r->path, r->body.len, status);
    if (status != 200) cp_buf_clear(&body);
    cp_response(&response, r, status, body.len ? type : NULL, body.data, body.len);
    if (c->encrypted) {
        cp_cipher_seal(&c->cipher, response.data, response.len, &c->out);
    } else {
        cp_buf_put(&c->out, response.data, response.len);
        if (c->verify.verified) { /* its answer was the last one in the clear */
            uint8_t read[32], write[32];
            cp_keys_control(c->verify.shared, read, write);
            cp_cipher_init(&c->cipher, read, write);
            c->encrypted = true;
        }
    }
    cp_buf_free(&body);
    cp_buf_free(&response);
}

bool cp_control_handle(cp_control *c) {
    for (;;) {
        cp_request r;
        if (c->encrypted && !cp_cipher_open(&c->cipher, &c->in, &c->plain)) {
            fprintf(stderr, "[cp] phone: a message that can't be decrypted\n");
            return false;
        }
        int got = cp_request_take(&r, c->encrypted ? &c->plain : &c->in);
        if (got < 0) fprintf(stderr, "[cp] phone: a message that isn't valid\n");
        if (got <= 0) return got == 0;
        handle(c, &r);
        cp_request_free(&r);
    }
}
