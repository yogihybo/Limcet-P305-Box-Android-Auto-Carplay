/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#ifndef CP_PAIR_H
#define CP_PAIR_H

#include "cp_srp.h"
#include "cp_store.h"

/* Pairing with an iPhone, our side. Each function takes the body of one request and appends the body
 * of the answer to `out`; a refusal is an answer too. */

/* First pairing, POST /pair-setup, three requests. Saves the phone's key in `dir`. */
typedef struct {
    cp_srp srp;
    bool started;
    bool have_key;
    uint8_t session_key[64];
    bool complete;
} cp_pair_setup;

void cp_pair_setup_handle(cp_pair_setup *s, const cp_identity *id, const char *dir, const uint8_t *body, size_t len,
                          cp_buf *out);

/* Every connection, POST /pair-verify, two requests. */
typedef struct {
    bool started;
    uint8_t our_pub[32];
    uint8_t phone_pub[32];
    uint8_t shared[32];
    uint8_t seal_key[32];
    bool verified;
    char phone_id[CP_PHONE_ID_MAX + 1];
} cp_pair_verify;

void cp_pair_verify_handle(cp_pair_verify *v, const cp_identity *id, const char *dir, const uint8_t *body, size_t len,
                           cp_buf *out);
void cp_pair_verify_with(cp_pair_verify *v, const cp_identity *id, const char *dir, const uint8_t *body, size_t len,
                         const uint8_t secret[32], cp_buf *out); /* for tests */

/* The Apple authentication chip. */
typedef struct {
    void *ctx;
    int (*protocol_major)(void *ctx); /* negative if it fails */
    bool (*certificate)(void *ctx, cp_buf *out);
    bool (*sign)(void *ctx, const uint8_t *digest, size_t len, cp_buf *out);
} cp_auth_chip;

typedef enum { CP_AUTH_OK, CP_AUTH_BAD_REQUEST, CP_AUTH_CHIP_FAILED } cp_auth_result;

/* POST /auth-setup: proves with the chip that Apple approved this box. */
cp_auth_result cp_auth_setup(const cp_auth_chip *chip, const uint8_t *body, size_t len, cp_buf *out);
cp_auth_result cp_auth_setup_with(const cp_auth_chip *chip, const uint8_t *body, size_t len,
                                  const uint8_t secret[32], cp_buf *out); /* for tests */

/* The keys of the session, all made from the secret of pair-verify. "Read" is what we read. */
void cp_keys_control(const uint8_t shared[32], uint8_t read[32], uint8_t write[32]);
void cp_keys_events(const uint8_t shared[32], uint8_t read[32], uint8_t write[32]);
/* A video, sound or data stream; the id is the text of its number. `to_box` is false for the microphone. */
void cp_key_stream(const uint8_t shared[32], const char *id, bool to_box, uint8_t key[32]);

/* The encryption of the control and event connections, once pair-verify is done. */
typedef struct {
    uint8_t read_key[32], write_key[32];
    uint64_t read_count, write_count;
} cp_cipher;

void cp_cipher_init(cp_cipher *c, const uint8_t read[32], const uint8_t write[32]);
/* Moves the whole records at the front of `sealed` to `plain`. False if one is forged. */
bool cp_cipher_open(cp_cipher *c, cp_buf *sealed, cp_buf *plain);
void cp_cipher_seal(cp_cipher *c, const uint8_t *plain, size_t len, cp_buf *out);

#endif
