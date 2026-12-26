// SPDX-License-Identifier: GPL-3.0-or-later
/* Runs apple-chip's reading code against a simulated chip on a PC. */
#define TEST
#include "apple-chip.c"

static uint8_t regs[256], reg;
static int naps, dead, selected;   /* refusals before each transfer */
static int left;

static int refuse(void) {
    if (dead || left-- > 0) { errno = EREMOTEIO; return 1; }
    left = naps;
    return 0;
}
ssize_t bus_write(int fd, const void *p, size_t n) {
    (void)fd;
    if (n != 1) { printf("FAILED: wrote %zu bytes, so it changed a register\n", n); _exit(1); }
    if (refuse()) return -1;
    reg = *(const uint8_t *)p;
    selected = 1;
    return 1;
}
ssize_t bus_read(int fd, void *p, size_t n) {
    (void)fd;
    if (!selected) { printf("FAILED: read without choosing a register\n"); _exit(1); }
    if (refuse()) return -1;
    memcpy(p, regs + reg, n);
    selected = 0;
    return (ssize_t)n;
}

int main(void) {
    static const uint8_t v2[] = {0x05, 0x01, 0x02, 0x00, 0x00, 0x00, 0x02, 0x00};
    int ok = 1;
    memcpy(regs, v2, sizeof v2);
    regs[0x30] = 0x03; regs[0x31] = 0xa5;
    naps = 0;  left = naps; ok &= check_chip(0) == 1;       /* awake */
    naps = 20; left = naps; ok &= check_chip(0) == 1;       /* asleep before every transfer */
    dead = 1; ok &= check_chip(0) == 0;                     /* not there */
    dead = 0; naps = 0; left = 0;
    memset(regs, 0xff, sizeof regs); ok &= check_chip(0) == 0;   /* nobody driving the bus */
    printf("apple-chip test: %s\n", ok ? "ok" : "FAILED");
    return !ok;
}
