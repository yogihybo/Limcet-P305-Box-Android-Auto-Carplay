// SPDX-License-Identifier: GPL-3.0-or-later
/* Asks the Apple authentication chip for its version, to see whether it answers. CarPlay needs it.
 *
 * It reads a few identification registers and never starts a signature or prints the certificate.
 * The factory's own test program (MFITest) does it the same way: write the register number, stop, then
 * read, trying again while the chip wakes up. A repeated start fails on this chip in an OpenP2000 test. */
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>
#include <linux/i2c-dev.h>

#define BUS "/dev/i2c-0"        /* 0xe4300000 */
#define RESET_GPIO "95"         /* the factory kernel holds it high */

#ifndef TEST
static ssize_t bus_write(int fd, const void *p, size_t n) { return write(fd, p, n); }
static ssize_t bus_read(int fd, void *p, size_t n) { return read(fd, p, n); }
#else
ssize_t bus_write(int fd, const void *p, size_t n);
ssize_t bus_read(int fd, void *p, size_t n);
#endif

static long now_ms(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000L + t.tv_nsec / 1000000;
}

/* Returns the number of refused tries, or -1 if it never answered within half a second. */
static int read_register(int fd, uint8_t reg, uint8_t *data, size_t size) {
    int refused = 0;
    for (int step = 0; step < 2; step++) {
        long end = now_ms() + 500;
        while (step == 0 ? bus_write(fd, &reg, 1) != 1 : bus_read(fd, data, size) != (ssize_t)size) {
            if (now_ms() >= end) return -1;
            refused++;
            usleep(500);
        }
    }
    return refused;
}

static int check_chip(int fd) {
    static const struct { uint8_t reg, size; const char *name; } fields[] = {
        {0x00, 1, "device version"}, {0x01, 1, "firmware version"}, {0x02, 1, "protocol, major"},
        {0x03, 1, "protocol, minor"}, {0x04, 4, "device ID"}, {0x30, 2, "certificate length"},
    };
    int answered = 0, blank = 1;
    for (size_t i = 0; i < sizeof fields / sizeof *fields; i++) {
        uint8_t d[4] = {0};
        int refused = read_register(fd, fields[i].reg, d, fields[i].size);
        if (refused < 0) {
            printf("  %-19s no answer (%s)\n", fields[i].name, strerror(errno));
            if (!answered) return 0;
            continue;
        }
        answered++;
        printf("  %-19s", fields[i].name);
        for (int b = 0; b < fields[i].size; b++) {
            printf(" %02x", d[b]);
            if (d[b] != 0x00 && d[b] != 0xff) blank = 0;
        }
        printf("   (%d refused first)\n", refused);
    }
    return answered == sizeof fields / sizeof *fields && !blank;
}

#ifndef TEST
static int release_reset(void) {
    int fd = open("/sys/class/gpio/export", O_WRONLY);
    if (fd < 0 || (write(fd, RESET_GPIO, strlen(RESET_GPIO)) < 0 && errno != EBUSY)) return -1;
    close(fd);
    fd = open("/sys/class/gpio/gpio" RESET_GPIO "/direction", O_WRONLY);
    if (fd < 0 || write(fd, "high", 4) != 4) return -1;
    close(fd);
    usleep(100000);
    return 0;
}

int main(int argc, char **argv) {
    int release = argc == 2 && !strcmp(argv[1], "--release-reset");
    if (argc > 1 && !release) {
        fprintf(stderr, "Usage: apple-chip [--release-reset]\n"
                "  --release-reset  first hold its reset pin (GPIO " RESET_GPIO ") high, as the factory software does\n");
        return 2;
    }
    if (release && release_reset() < 0) {
        perror("GPIO " RESET_GPIO);
        return 2;
    }
    int fd = open(BUS, O_RDWR), found = 0;
    if (fd < 0) {
        perror(BUS);
        return 2;
    }
    for (int addr = 0x11; addr >= 0x10 && !found; addr--) {
        printf("Apple chip, bus 0, address 0x%02x:\n", addr);
        if (ioctl(fd, I2C_SLAVE, addr) < 0) perror("  I2C_SLAVE");
        else found = check_chip(fd);
    }
    close(fd);
    printf("apple-chip: %s\n", found ? "ANSWERS" : release ? "NO GOOD ANSWER" : "NO GOOD ANSWER (try --release-reset)");
    return !found;
}
#endif
