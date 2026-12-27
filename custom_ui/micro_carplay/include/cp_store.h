/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#ifndef CP_STORE_H
#define CP_STORE_H

#include "cp_buf.h"

/* What has to survive a restart: our own long-term key, and the keys of the phones we paired with.
 * Both files hold secrets and are readable only by root. */
typedef struct {
    uint8_t secret[32];
    uint8_t pub[32];
    char id[37]; /* a random UUID */
} cp_identity;

/* Reads the identity from `dir`, or makes one. False if a new one couldn't be saved. */
bool cp_identity_load(cp_identity *id, const char *dir);

#define CP_PHONE_ID_MAX 64
bool cp_phone_save(const char *dir, const char *phone_id, const uint8_t key[32]);
bool cp_phone_find(const char *dir, const char *phone_id, uint8_t key[32]);

void cp_hex(char *out, const uint8_t *data, size_t n); /* writes 2n characters and a zero */
bool cp_unhex(uint8_t *out, size_t n, const char *hex); /* exactly 2n characters */

/* "02:xx:...", made from the identity, for a box whose own address isn't known. */
void cp_derived_mac(char out[18], const char *identity_id);

#endif
