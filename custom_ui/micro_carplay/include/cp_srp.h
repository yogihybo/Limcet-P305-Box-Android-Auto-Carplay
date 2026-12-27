/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#ifndef CP_SRP_H
#define CP_SRP_H

#include "cp_crypto.h"

/* The password proof of a first pairing: SRP-6a with the 3072-bit group and SHA-512. */
#define CP_SRP_LEN 384

typedef struct {
    uint8_t salt[16];
    uint8_t pub[CP_SRP_LEN];
    uint8_t secret[32];
    char user[16];
    char password[16];
} cp_srp;

void cp_srp_start(cp_srp *s, const char *user, const char *password);
void cp_srp_start_with(cp_srp *s, const char *user, const char *password, const uint8_t salt[16],
                       const uint8_t secret[32]); /* for tests */
/* Checks the phone's proof and gives the session key and our proof. */
bool cp_srp_verify(const cp_srp *s, const uint8_t *phone_pub, size_t phone_pub_len, const uint8_t *proof,
                   size_t proof_len, uint8_t session_key[64], uint8_t our_proof[64]);

#endif
