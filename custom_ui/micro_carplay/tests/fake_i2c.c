/* SPDX-License-Identifier: GPL-3.0-or-later */

/* Stands in for src/cp_i2c.c: a pretended Apple chip, with a key made up on the spot. Like the real one
 * it refuses most transfers at first, takes a while to sign, and keeps the chosen register between them.
 * FAKE_CHIP in the environment breaks it: "silent", "stuck" (never done signing), "liar" (wrong key). */
#include "cp_chip.h"

#include <openssl/evp.h>
#include <openssl/pkcs7.h>
#include <openssl/rsa.h>
#include <openssl/x509.h>
#include <stdlib.h>
#include <string.h>

static EVP_PKEY *key;
static cp_buf certificate, signature;
static uint8_t chosen, status, challenge[128];
static size_t challenge_len;
static int busy;

static bool broken(const char *how) {
    const char *s = getenv("FAKE_CHIP");
    return s && !strcmp(s, how);
}

static bool refused(void) {
    static unsigned n;
    return broken("silent") || ++n % 3 != 0;
}

int cp_i2c_open(void) {
    key = EVP_RSA_gen(1024);
    X509 *x = X509_new();
    ASN1_INTEGER_set(X509_get_serialNumber(x), 1);
    X509_gmtime_adj(X509_getm_notBefore(x), 0);
    X509_gmtime_adj(X509_getm_notAfter(x), 3600);
    X509_set_pubkey(x, key);
    X509_sign(x, key, EVP_sha256());
    PKCS7 *box = PKCS7_new();
    PKCS7_set_type(box, NID_pkcs7_signed);
    PKCS7_content_new(box, NID_pkcs7_data);
    PKCS7_add_certificate(box, x);
    int n = i2d_PKCS7(box, NULL);
    uint8_t *p = cp_buf_grow(&certificate, (size_t)n);
    i2d_PKCS7(box, &p);
    PKCS7_free(box);
    X509_free(x);
    if (broken("liar")) {
        EVP_PKEY_free(key);
        key = EVP_RSA_gen(1024);
    }
    return 100;
}

void cp_i2c_close(int fd) {
    (void)fd;
    EVP_PKEY_free(key);
    cp_buf_free(&certificate);
    cp_buf_free(&signature);
}

static void sign(void) {
    size_t n = 128;
    EVP_PKEY_CTX *ctx = EVP_PKEY_CTX_new(key, NULL);
    cp_buf_clear(&signature);
    EVP_PKEY_sign_init(ctx);
    EVP_PKEY_CTX_set_rsa_padding(ctx, RSA_PKCS1_PADDING);
    EVP_PKEY_CTX_set_signature_md(ctx, EVP_sha1());
    if (EVP_PKEY_sign(ctx, cp_buf_grow(&signature, n), &n, challenge, challenge_len) != 1) abort();
    EVP_PKEY_CTX_free(ctx);
}

bool cp_i2c_write(int fd, const uint8_t *data, size_t len) {
    (void)fd;
    if (refused()) return false;
    chosen = data[0];
    if (chosen == 0x20 && len == 3) challenge_len = cp_be16(data + 1);
    if (chosen == 0x21 && len > 1) {
        if (len - 1 != challenge_len) abort();
        memcpy(challenge, data + 1, len - 1);
    }
    if (chosen == 0x10 && len == 2 && data[1] == 1) {
        sign();
        status = 0;
        busy = 5;
    }
    return true;
}

static bool give(uint8_t *out, size_t len, const uint8_t *from, size_t have) {
    if (len != have) abort(); /* asked for more or less than there is */
    memcpy(out, from, len);
    return true;
}

bool cp_i2c_read(int fd, uint8_t *data, size_t len) {
    (void)fd;
    uint8_t n[2];
    if (refused()) return false;
    const cp_buf *b = chosen < 0x20 ? &signature : &certificate;
    n[0] = (uint8_t)(b->len >> 8);
    n[1] = (uint8_t)b->len;
    switch (chosen) {
    case 0x02: return give(data, len, (const uint8_t *)"\2", 1);
    case 0x05: return give(data, len, (const uint8_t *)"\7", 1);
    case 0x10:
        if (busy && !broken("stuck") && !--busy) status = 0x10;
        return give(data, len, &status, 1);
    case 0x11: case 0x30: return give(data, len, n, 2);
    case 0x12: case 0x31: return give(data, len, b->data, b->len);
    default: abort();
    }
}
