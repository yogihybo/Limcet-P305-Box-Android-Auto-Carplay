/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#ifndef CP_CRYPTO_H
#define CP_CRYPTO_H

#include "cp_buf.h"

#define CP_TAG_LEN 16

/* Several pieces hashed as one. End the list with {0}. */
typedef struct {
    const void *data;
    size_t len;
} cp_part;

void cp_random(uint8_t *out, size_t n);
bool cp_same(const void *a, const void *b, size_t n); /* takes the same time for any content */
void cp_wipe(void *p, size_t n);

void cp_sha1(uint8_t out[20], const cp_part *parts);
void cp_sha256(uint8_t out[32], const cp_part *parts);
void cp_sha512(uint8_t out[64], const cp_part *parts);
void cp_hkdf_sha512(uint8_t out[32], const void *key, size_t key_len, const char *salt, const char *info);

void cp_nonce_counter(uint8_t nonce[12], uint64_t counter);
void cp_nonce_label(uint8_t nonce[12], const char *label);

/* ChaCha20-Poly1305. The sealed form is the data followed by the tag. `out` may be `in`. */
void cp_chacha_seal(uint8_t *out, const uint8_t key[32], const uint8_t nonce[12], const void *in, size_t n,
                    const void *aad, size_t aad_len);
/* n is the sealed length. False if it wasn't sealed with this key. */
bool cp_chacha_open(uint8_t *out, const uint8_t key[32], const uint8_t nonce[12], const void *in, size_t n,
                    const void *aad, size_t aad_len);

void cp_aes_ctr(uint8_t *out, const uint8_t key[16], const uint8_t iv[16], const void *in, size_t n);

void cp_x25519_public(uint8_t out[32], const uint8_t secret[32]);
bool cp_x25519_shared(uint8_t out[32], const uint8_t secret[32], const uint8_t peer[32]);
void cp_ed25519_public(uint8_t out[32], const uint8_t secret[32]);
void cp_ed25519_sign(uint8_t out[64], const uint8_t secret[32], const void *data, size_t n);
bool cp_ed25519_verify(const uint8_t *pub, size_t pub_len, const void *data, size_t n, const uint8_t *sig,
                       size_t sig_len);

#endif
