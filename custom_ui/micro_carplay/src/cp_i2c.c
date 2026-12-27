/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#include "cp_chip.h"

#include <fcntl.h>
#include <linux/i2c-dev.h>
#include <stdio.h>
#include <sys/ioctl.h>
#include <unistd.h>

#define BUS "/dev/i2c-0"
#define ADDRESS 0x11

int cp_i2c_open(void) {
    int fd = open(BUS, O_RDWR | O_CLOEXEC);
    if (fd >= 0 && ioctl(fd, I2C_SLAVE, ADDRESS) == 0) return fd;
    perror("[cp] " BUS);
    if (fd >= 0) close(fd);
    return -1;
}

bool cp_i2c_write(int fd, const uint8_t *data, size_t len) { return write(fd, data, len) == (ssize_t)len; }
bool cp_i2c_read(int fd, uint8_t *data, size_t len) { return read(fd, data, len) == (ssize_t)len; }
void cp_i2c_close(int fd) { close(fd); }
