/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#include "cp_net.h"

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <net/if.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

uint64_t cp_now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000 + (uint64_t)t.tv_nsec / 1000000 + 1;
}

int cp_ipv6_switch(const char *name, bool on) {
    char path[80];
    snprintf(path, sizeof(path), "/proc/sys/net/ipv6/conf/%s/disable_ipv6", name);
    FILE *f = fopen(path, "r+");
    if (!f) return -1;
    int was = fgetc(f);
    if (was != (on ? '0' : '1')) {
        rewind(f);
        fputs(on ? "0\n" : "1\n", f);
    }
    if (fclose(f) != 0) return -1;
    return was == '0';
}

static bool read_mac(cp_iface *f) {
    struct ifreq r = {0};
    int fd = socket(AF_INET6, SOCK_DGRAM | SOCK_CLOEXEC, 0);
    if (fd < 0) return false;
    memcpy(r.ifr_name, f->name, sizeof(r.ifr_name));
    bool ok = ioctl(fd, SIOCGIFHWADDR, &r) == 0;
    close(fd);
    const uint8_t *m = (const uint8_t *)r.ifr_hwaddr.sa_data;
    snprintf(f->mac, sizeof(f->mac), "%02X:%02X:%02X:%02X:%02X:%02X", m[0], m[1], m[2], m[3], m[4], m[5]);
    return ok;
}

bool cp_iface_find(cp_iface *f, const char *name) {
    enum { LINK_SCOPE = 0x20, NOT_USABLE = 0x40 | 0x08 }; /* still being checked, or taken by another */
    char hex[33], who[17];
    unsigned index, prefix, scope, flags;
    bool found = false;
    memset(f, 0, sizeof(*f));
    snprintf(f->name, sizeof(f->name), "%s", name);
    FILE *in = fopen("/proc/net/if_inet6", "r");
    if (!in) return false;
    while (!found && fscanf(in, "%32s %x %x %x %x %16s", hex, &index, &prefix, &scope, &flags, who) == 6) {
        if (strcmp(who, name) != 0 || scope != LINK_SCOPE || flags & NOT_USABLE) continue;
        for (int i = 0; i < 16; i++) {
            char byte[3] = {hex[2 * i], hex[2 * i + 1], 0};
            f->address.s6_addr[i] = (uint8_t)strtoul(byte, NULL, 16);
        }
        f->index = index;
        found = true;
    }
    fclose(in);
    return found && inet_ntop(AF_INET6, &f->address, f->address_text, sizeof(f->address_text)) && read_mac(f);
}

int cp_listen(const cp_iface *f, uint16_t port) {
    struct sockaddr_in6 a = {.sin6_family = AF_INET6, .sin6_port = htons(port), .sin6_addr = f->address, .sin6_scope_id = f->index};
    int one = 1, fd = socket(AF_INET6, SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
    if (fd >= 0 && setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one)) == 0 &&
        bind(fd, (struct sockaddr *)&a, sizeof(a)) == 0 && listen(fd, 4) == 0)
        return fd;
    perror("[cp] listening for CarPlay");
    if (fd >= 0) close(fd);
    return -1;
}

int cp_udp(const cp_iface *f) {
    struct sockaddr_in6 a = {.sin6_family = AF_INET6, .sin6_addr = f->address, .sin6_scope_id = f->index};
    int fd = socket(AF_INET6, SOCK_DGRAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
    if (fd >= 0 && bind(fd, (struct sockaddr *)&a, sizeof(a)) == 0) return fd;
    perror("[cp] a socket for CarPlay");
    if (fd >= 0) close(fd);
    return -1;
}

uint16_t cp_local_port(int fd) {
    struct sockaddr_in6 a;
    socklen_t len = sizeof(a);
    return getsockname(fd, (struct sockaddr *)&a, &len) == 0 ? ntohs(a.sin6_port) : 0;
}

bool cp_nonblocking(int fd) {
    int flags = fcntl(fd, F_GETFL);
    return flags >= 0 && fcntl(fd, F_SETFL, flags | O_NONBLOCK) == 0;
}

bool cp_flush(int fd, cp_buf *out) {
    size_t sent = 0;
    bool ok = true;
    while (sent < out->len) {
        ssize_t n = send(fd, out->data + sent, out->len - sent, MSG_NOSIGNAL);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) {
            ok = n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK);
            break;
        }
        sent += (size_t)n;
    }
    cp_buf_drop(out, sent);
    return ok;
}

int cp_receive(int fd, cp_buf *in) {
    uint8_t data[4096];
    ssize_t n;
    do n = recv(fd, data, sizeof(data), 0);
    while (n < 0 && errno == EINTR);
    if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) return 0;
    if (n <= 0) return -1;
    cp_buf_put(in, data, (size_t)n);
    return 1;
}

static void setting(char *out, size_t size, const char *line, const char *name) {
    size_t n = strlen(name);
    if (strncmp(line, name, n) == 0 && line[n] == '=') snprintf(out, size, "%s", line + n + 1);
}

bool cp_wifi_read(cp_wifi *w, const char *path) {
    char line[256], channel[8] = "";
    memset(w, 0, sizeof(*w));
    FILE *in = fopen(path, "r");
    if (!in) return false;
    while (fgets(line, sizeof(line), in)) {
        line[strcspn(line, "\r\n")] = 0;
        setting(w->ssid, sizeof(w->ssid), line, "ssid");
        setting(w->passphrase, sizeof(w->passphrase), line, "wpa_passphrase");
        setting(channel, sizeof(channel), line, "channel");
    }
    fclose(in);
    w->channel = (uint8_t)atoi(channel);
    return w->ssid[0] && w->passphrase[0] && w->channel;
}
