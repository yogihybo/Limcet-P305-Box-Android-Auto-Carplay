/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#ifndef CP_CHIP_H
#define CP_CHIP_H

#include "cp_pair.h"

/* The Apple authentication chip on the board. It proves to a phone that Apple approved this box: it
 * holds a certificate, and signs what the phone asks for. The key can't be read. */
typedef struct {
    int fd;
    int major; /* of its protocol. 2 signs SHA-1 digests, 3 SHA-256 */
    cp_buf certificate;
} cp_chip;

bool cp_chip_open(cp_chip *c);
void cp_chip_close(cp_chip *c);
cp_auth_chip cp_chip_auth(cp_chip *c);
/* True if the signature of the digest was made by the owner of the certificate. For the self-test. */
bool cp_chip_verify(const cp_buf *certificate, const uint8_t *digest, size_t len, const cp_buf *signature);

/* The I2C bus, in cp_i2c.c. The tests bring a pretended chip instead. Each call is one transfer, false
 * if it was refused, which the chip does whenever it is asleep or busy. */
int cp_i2c_open(void); /* negative if it fails */
bool cp_i2c_write(int fd, const uint8_t *data, size_t len);
bool cp_i2c_read(int fd, uint8_t *data, size_t len);
void cp_i2c_close(int fd);

#endif
