/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#include "cp_crypto.h"

#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/hmac.h>
#include <openssl/rand.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* These calls only fail when memory runs out or the library is broken. */
static void must(int ok, const char *what) {
    if (ok <= 0) {
        fprintf(stderr, "[cp] OpenSSL failed: %s\n", what);
        abort();
    }
}

void cp_random(uint8_t *out, size_t n) { must(RAND_bytes(out, (int)n), "random"); }

bool cp_same(const void *a, const void *b, size_t n) { return CRYPTO_memcmp(a, b, n) == 0; }

void cp_wipe(void *p, size_t n) { OPENSSL_cleanse(p, n); }

static void hash(const EVP_MD *md, uint8_t *out, const cp_part *parts) {
    EVP_MD_CTX *ctx = EVP_MD_CTX_new();
    must(ctx && EVP_DigestInit_ex(ctx, md, NULL), "hash");
    for (; parts->data; parts++) must(EVP_DigestUpdate(ctx, parts->data, parts->len), "hash");
    must(EVP_DigestFinal_ex(ctx, out, NULL), "hash");
    EVP_MD_CTX_free(ctx);
}

void cp_sha1(uint8_t out[20], const cp_part *parts) { hash(EVP_sha1(), out, parts); }
void cp_sha256(uint8_t out[32], const cp_part *parts) { hash(EVP_sha256(), out, parts); }
void cp_sha512(uint8_t out[64], const cp_part *parts) { hash(EVP_sha512(), out, parts); }

void cp_hkdf_sha512(uint8_t out[32], const void *key, size_t key_len, const char *salt, const char *info) {
    /* RFC 5869. 32 bytes are less than one block, so one round is enough. */
    uint8_t prk[64], okm[64], block[128];
    size_t n = strlen(info);
    if (n >= sizeof(block)) must(0, "hkdf info too long");
    must(HMAC(EVP_sha512(), salt, (int)strlen(salt), key, key_len, prk, NULL) != NULL, "hkdf");
    memcpy(block, info, n);
    block[n] = 1;
    must(HMAC(EVP_sha512(), prk, sizeof(prk), block, n + 1, okm, NULL) != NULL, "hkdf");
    memcpy(out, okm, 32);
    cp_wipe(prk, sizeof(prk));
    cp_wipe(okm, sizeof(okm));
}

void cp_nonce_counter(uint8_t nonce[12], uint64_t counter) {
    memset(nonce, 0, 4);
    for (int i = 0; i < 8; i++) nonce[4 + i] = (uint8_t)(counter >> (8 * i));
}

void cp_nonce_label(uint8_t nonce[12], const char *label) {
    memset(nonce, 0, 12);
    memcpy(nonce + 4, label, strnlen(label, 8));
}

void cp_chacha_seal(uint8_t *out, const uint8_t key[32], const uint8_t nonce[12], const void *in, size_t n,
                    const void *aad, size_t aad_len) {
    EVP_CIPHER_CTX *c = EVP_CIPHER_CTX_new();
    int len;
    must(c && EVP_EncryptInit_ex(c, EVP_chacha20_poly1305(), NULL, key, nonce), "seal");
    if (aad_len) must(EVP_EncryptUpdate(c, NULL, &len, aad, (int)aad_len), "seal");
    if (n) must(EVP_EncryptUpdate(c, out, &len, in, (int)n), "seal");
    must(EVP_EncryptFinal_ex(c, out + n, &len), "seal");
    must(EVP_CIPHER_CTX_ctrl(c, EVP_CTRL_AEAD_GET_TAG, CP_TAG_LEN, out + n), "seal");
    EVP_CIPHER_CTX_free(c);
}

bool cp_chacha_open(uint8_t *out, const uint8_t key[32], const uint8_t nonce[12], const void *in, size_t n,
                    const void *aad, size_t aad_len) {
    if (n < CP_TAG_LEN) return false;
    n -= CP_TAG_LEN;
    uint8_t tag[CP_TAG_LEN], none[1];
    memcpy(tag, (const uint8_t *)in + n, sizeof(tag));
    EVP_CIPHER_CTX *c = EVP_CIPHER_CTX_new();
    int len;
    must(c && EVP_DecryptInit_ex(c, EVP_chacha20_poly1305(), NULL, key, nonce), "open");
    must(EVP_CIPHER_CTX_ctrl(c, EVP_CTRL_AEAD_SET_TAG, CP_TAG_LEN, tag), "open");
    if (aad_len) must(EVP_DecryptUpdate(c, NULL, &len, aad, (int)aad_len), "open");
    if (n) must(EVP_DecryptUpdate(c, out, &len, in, (int)n), "open");
    bool ok = EVP_DecryptFinal_ex(c, none, &len) > 0;
    EVP_CIPHER_CTX_free(c);
    return ok;
}

void cp_aes_ctr(uint8_t *out, const uint8_t key[16], const uint8_t iv[16], const void *in, size_t n) {
    EVP_CIPHER_CTX *c = EVP_CIPHER_CTX_new();
    int len;
    must(c && EVP_EncryptInit_ex(c, EVP_aes_128_ctr(), NULL, key, iv), "aes");
    if (n) must(EVP_EncryptUpdate(c, out, &len, in, (int)n), "aes");
    EVP_CIPHER_CTX_free(c);
}

static void raw_public(int type, uint8_t out[32], const uint8_t secret[32]) {
    EVP_PKEY *k = EVP_PKEY_new_raw_private_key(type, NULL, secret, 32);
    size_t n = 32;
    must(k && EVP_PKEY_get_raw_public_key(k, out, &n), "public key");
    EVP_PKEY_free(k);
}

void cp_x25519_public(uint8_t out[32], const uint8_t secret[32]) { raw_public(EVP_PKEY_X25519, out, secret); }
void cp_ed25519_public(uint8_t out[32], const uint8_t secret[32]) { raw_public(EVP_PKEY_ED25519, out, secret); }

bool cp_x25519_shared(uint8_t out[32], const uint8_t secret[32], const uint8_t peer[32]) {
    EVP_PKEY *k = EVP_PKEY_new_raw_private_key(EVP_PKEY_X25519, NULL, secret, 32);
    EVP_PKEY *p = EVP_PKEY_new_raw_public_key(EVP_PKEY_X25519, NULL, peer, 32);
    must(k && p, "x25519");
    EVP_PKEY_CTX *ctx = EVP_PKEY_CTX_new(k, NULL);
    must(ctx && EVP_PKEY_derive_init(ctx), "x25519");
    size_t n = 32;
    /* OpenSSL refuses a peer key that gives an all-zero secret. */
    bool ok = EVP_PKEY_derive_set_peer(ctx, p) > 0 && EVP_PKEY_derive(ctx, out, &n) > 0 && n == 32;
    EVP_PKEY_CTX_free(ctx);
    EVP_PKEY_free(p);
    EVP_PKEY_free(k);
    return ok;
}

void cp_ed25519_sign(uint8_t out[64], const uint8_t secret[32], const void *data, size_t n) {
    EVP_PKEY *k = EVP_PKEY_new_raw_private_key(EVP_PKEY_ED25519, NULL, secret, 32);
    EVP_MD_CTX *ctx = EVP_MD_CTX_new();
    size_t len = 64;
    must(k && ctx && EVP_DigestSignInit(ctx, NULL, NULL, NULL, k), "sign");
    must(EVP_DigestSign(ctx, out, &len, data, n), "sign");
    EVP_MD_CTX_free(ctx);
    EVP_PKEY_free(k);
}

bool cp_ed25519_verify(const uint8_t *pub, size_t pub_len, const void *data, size_t n, const uint8_t *sig,
                       size_t sig_len) {
    if (pub_len != 32 || sig_len != 64) return false;
    EVP_PKEY *k = EVP_PKEY_new_raw_public_key(EVP_PKEY_ED25519, NULL, pub, 32);
    if (!k) return false;
    EVP_MD_CTX *ctx = EVP_MD_CTX_new();
    must(ctx && EVP_DigestVerifyInit(ctx, NULL, NULL, NULL, k), "verify");
    bool ok = EVP_DigestVerify(ctx, sig, sig_len, data, n) == 1;
    EVP_MD_CTX_free(ctx);
    EVP_PKEY_free(k);
    return ok;
}
