/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#include "cp_chip.h"

#include "cp_net.h"

#include <openssl/evp.h>
#include <openssl/pkcs7.h>
#include <openssl/rsa.h>
#include <openssl/x509.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

enum {
    REG_MAJOR = 0x02,
    REG_ERROR = 0x05,
    REG_CONTROL = 0x10, /* and status */
    REG_SIGNATURE_LEN = 0x11,
    REG_SIGNATURE = 0x12,
    REG_CHALLENGE_LEN = 0x20,
    REG_CHALLENGE = 0x21,
    REG_CERTIFICATE_LEN = 0x30,
    REG_CERTIFICATE = 0x31,
};
#define START 0x01
#define DONE 0x10
#define ANSWER_MS 2000
#define SIGN_MS 3000
#define MAX_CHALLENGE 128
#define MAX_SIGNATURE 256
#define MAX_CERTIFICATE 4096

/* The register number and the data are separate transfers, each tried again until the chip accepts it. */
static bool transfer(cp_chip *c, bool reading, uint8_t *data, size_t len) {
    uint64_t end = cp_now() + ANSWER_MS;
    while (!(reading ? cp_i2c_read(c->fd, data, len) : cp_i2c_write(c->fd, data, len))) {
        if (cp_now() >= end) {
            fprintf(stderr, "[cp] Apple chip: no answer\n");
            return false;
        }
        usleep(500);
    }
    return true;
}

static bool read_reg(cp_chip *c, uint8_t reg, uint8_t *data, size_t len) {
    return transfer(c, false, &reg, 1) && transfer(c, true, data, len);
}

static bool write_reg(cp_chip *c, uint8_t reg, const uint8_t *data, size_t len) {
    uint8_t all[1 + MAX_CHALLENGE] = {reg};
    memcpy(all + 1, data, len);
    return transfer(c, false, all, 1 + len);
}

/* A register that holds the length of the next one. */
static bool read_long(cp_chip *c, uint8_t len_reg, uint8_t reg, size_t max, cp_buf *out) {
    uint8_t n[2];
    if (!read_reg(c, len_reg, n, 2)) return false;
    size_t len = cp_be16(n);
    if (!len || len > max) {
        fprintf(stderr, "[cp] Apple chip: senseless length %zu in register 0x%02x\n", len, len_reg);
        return false;
    }
    return read_reg(c, reg, cp_buf_grow(out, len), len);
}

bool cp_chip_open(cp_chip *c) {
    uint8_t major;
    memset(c, 0, sizeof(*c));
    c->fd = cp_i2c_open();
    if (c->fd < 0) return false;
    if (read_reg(c, REG_MAJOR, &major, 1) && (major == 2 || major == 3)) {
        c->major = major;
        return true;
    }
    cp_chip_close(c);
    return false;
}

void cp_chip_close(cp_chip *c) {
    if (c->fd >= 0) cp_i2c_close(c->fd);
    c->fd = -1;
    cp_buf_free(&c->certificate);
}

static int major(void *ctx) { return ((cp_chip *)ctx)->major; }

static bool certificate(void *ctx, cp_buf *out) {
    cp_chip *c = ctx;
    if (!c->certificate.len && !read_long(c, REG_CERTIFICATE_LEN, REG_CERTIFICATE, MAX_CERTIFICATE, &c->certificate)) {
        cp_buf_clear(&c->certificate);
        return false;
    }
    cp_buf_put(out, c->certificate.data, c->certificate.len);
    return true;
}

static bool sign(void *ctx, const uint8_t *digest, size_t len, cp_buf *out) {
    cp_chip *c = ctx;
    uint8_t n[2] = {0, (uint8_t)len}, start = START, status = 0, error = 0;
    if (!len || len > MAX_CHALLENGE) return false;
    if (!write_reg(c, REG_CHALLENGE_LEN, n, 2) || !write_reg(c, REG_CHALLENGE, digest, len) ||
        !write_reg(c, REG_CONTROL, &start, 1))
        return false;
    uint64_t end = cp_now() + SIGN_MS;
    do {
        usleep(10000);
        if (!read_reg(c, REG_CONTROL, &status, 1)) return false;
        if (status == DONE) return read_long(c, REG_SIGNATURE_LEN, REG_SIGNATURE, MAX_SIGNATURE, out);
    } while (cp_now() < end);
    read_reg(c, REG_ERROR, &error, 1);
    fprintf(stderr, "[cp] Apple chip: signing failed, status 0x%02x, error 0x%02x\n", status, error);
    return false;
}

cp_auth_chip cp_chip_auth(cp_chip *c) { return (cp_auth_chip){c, major, certificate, sign}; }

bool cp_chip_verify(const cp_buf *cert, const uint8_t *digest, size_t len, const cp_buf *signature) {
    const uint8_t *p = cert->data;
    PKCS7 *box = d2i_PKCS7(NULL, &p, (long)cert->len);
    bool ok = false;
    if (box && PKCS7_type_is_signed(box)) {
        STACK_OF(X509) *all = box->d.sign->cert;
        for (int i = 0; !ok && i < sk_X509_num(all); i++) {
            EVP_PKEY *key = X509_get0_pubkey(sk_X509_value(all, i));
            if (!key || EVP_PKEY_get_base_id(key) != EVP_PKEY_RSA) continue;
            EVP_PKEY_CTX *ctx = EVP_PKEY_CTX_new(key, NULL);
            ok = ctx && EVP_PKEY_verify_init(ctx) == 1 && EVP_PKEY_CTX_set_rsa_padding(ctx, RSA_PKCS1_PADDING) == 1 &&
                 EVP_PKEY_CTX_set_signature_md(ctx, EVP_sha1()) == 1 &&
                 EVP_PKEY_verify(ctx, signature->data, signature->len, digest, len) == 1;
            EVP_PKEY_CTX_free(ctx);
        }
    }
    PKCS7_free(box);
    return ok;
}
