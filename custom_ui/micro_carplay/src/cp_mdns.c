/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#include "cp_mdns.h"

#include "cp_info.h"

#include <arpa/inet.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <unistd.h>

#define PORT 5353
#define GROUP "ff02::fb"
#define CLASS_IN 1
#define TOP_BIT 0x8000 /* in an answer: forget older ones. In a question: answer only me */
enum { TYPE_PTR = 12, TYPE_TXT = 16, TYPE_AAAA = 28, TYPE_SRV = 33, TYPE_ANY = 255 };
#define MAX_NAME 255

/* --- Names --- */

static void label(cp_buf *b, const char *s) {
    size_t n = strlen(s) < 63 ? strlen(s) : 63;
    cp_buf_u8(b, (uint8_t)n);
    cp_buf_put(b, s, n);
}

static void put_kind(cp_buf *b) {
    label(b, "_airplay");
    label(b, "_tcp");
    label(b, "local");
    cp_buf_u8(b, 0);
}

/* Reads a name, which may continue elsewhere in the packet. Returns the place after it, 0 if it's bad. */
static size_t read_name(const uint8_t *p, size_t len, size_t at, uint8_t *out, size_t *out_len) {
    size_t after = 0;
    int jumps = 0;
    *out_len = 0;
    for (;;) {
        if (at >= len) return 0;
        size_t n = p[at];
        if ((n & 0xc0) == 0xc0) {
            if (at + 1 >= len || ++jumps > 8) return 0;
            if (!after) after = at + 2;
            at = (n & 0x3f) << 8 | p[at + 1];
            continue;
        }
        if (n & 0xc0 || at + 1 + n > len || *out_len + 1 + n > MAX_NAME) return 0;
        memcpy(out + *out_len, p + at, 1 + n);
        *out_len += 1 + n;
        at += 1 + n;
        if (!n) return after ? after : at;
    }
}

static bool same(const cp_buf *a, const uint8_t *b, size_t len) {
    if (a->len != len) return false;
    for (size_t i = 0; i < len; i++) {
        uint8_t x = a->data[i], y = b[i];
        if (x >= 'A' && x <= 'Z') x |= 0x20;
        if (y >= 'A' && y <= 'Z') y |= 0x20;
        if (x != y) return false;
    }
    return true;
}

/* --- The answer --- */

static void record(cp_buf *b, const cp_buf *name, uint16_t type, bool shared, const cp_buf *data) {
    cp_buf_put(b, name->data, name->len);
    cp_buf_be(b, type, 2);
    cp_buf_be(b, shared ? CLASS_IN : CLASS_IN | TOP_BIT, 2);
    cp_buf_be(b, shared ? 4500 : 120, 4); /* seconds it stays valid */
    cp_buf_be(b, data->len, 2);
    cp_buf_put(b, data->data, data->len);
}

static void text(cp_buf *b, const char *key, const char *value) {
    size_t n = strlen(key) + 1 + strlen(value);
    if (n > 255) return;
    cp_buf_u8(b, (uint8_t)n);
    cp_buf_str(b, key);
    cp_buf_u8(b, '=');
    cp_buf_str(b, value);
}

void cp_mdns_init(cp_mdns *m, const cp_mdns_service *s) {
    static const uint8_t head[12] = {0, 0, 0x84, 0, 0, 0, 0, 3, 0, 0, 0, 1}; /* three answers and an extra */
    cp_buf srv = {0}, txt = {0}, address = {0};
    char features[32];
    memset(m, 0, sizeof(*m));
    put_kind(&m->kind);
    label(&m->instance, s->name);
    put_kind(&m->instance);
    label(&m->host, s->name);
    label(&m->host, "local");
    cp_buf_u8(&m->host, 0);

    cp_buf_be(&srv, 0, 4);
    cp_buf_be(&srv, s->port, 2);
    cp_buf_put(&srv, m->host.data, m->host.len);
    cp_features_text(features);
    text(&txt, "deviceid", s->device_id);
    text(&txt, "features", features);
    text(&txt, "flags", "0x4");
    text(&txt, "model", s->name);
    text(&txt, "srcvers", s->source_version);
    text(&txt, "protovers", "1.1");
    text(&txt, "pi", s->pairing_id);
    text(&txt, "pk", s->public_key);
    cp_buf_put(&address, &s->address, 16);

    cp_buf_put(&m->records, head, sizeof(head));
    record(&m->records, &m->kind, TYPE_PTR, true, &m->instance);
    record(&m->records, &m->instance, TYPE_SRV, false, &srv);
    record(&m->records, &m->instance, TYPE_TXT, false, &txt);
    record(&m->records, &m->host, TYPE_AAAA, false, &address);
    cp_buf_free(&srv);
    cp_buf_free(&txt);
    cp_buf_free(&address);
}

void cp_mdns_free(cp_mdns *m) {
    cp_buf_free(&m->kind);
    cp_buf_free(&m->instance);
    cp_buf_free(&m->host);
    cp_buf_free(&m->records);
}

bool cp_mdns_asked(const cp_mdns *m, const uint8_t *p, size_t len, bool *unicast) {
    uint8_t name[MAX_NAME];
    size_t n, at = 12;
    bool asked = false;
    *unicast = false;
    if (len < 12 || p[2] & 0x80) return false; /* somebody else's answer */
    for (unsigned count = cp_be16(p + 4); count; count--) {
        at = read_name(p, len, at, name, &n);
        if (!at || at + 4 > len) return false;
        uint16_t type = cp_be16(p + at), class = cp_be16(p + at + 2);
        at += 4;
        if ((class & ~TOP_BIT) != CLASS_IN) continue;
        bool any = type == TYPE_ANY;
        if (((any || type == TYPE_PTR) && same(&m->kind, name, n)) ||
            ((any || type == TYPE_SRV || type == TYPE_TXT) && same(&m->instance, name, n)) ||
            ((any || type == TYPE_AAAA) && same(&m->host, name, n))) {
            asked = true;
            if (class & TOP_BIT) *unicast = true;
        }
    }
    return asked;
}

void cp_mdns_question(cp_buf *b) {
    static const uint8_t head[12] = {0, 0, 0, 0, 0, 1};
    cp_buf_put(b, head, sizeof(head));
    put_kind(b);
    cp_buf_be(b, TYPE_PTR, 2);
    cp_buf_be(b, CLASS_IN, 2);
}

/* --- The network --- */

int cp_mdns_socket(const cp_iface *f) {
    struct sockaddr_in6 any = {.sin6_family = AF_INET6, .sin6_port = htons(PORT)};
    struct ipv6_mreq join = {.ipv6mr_interface = f->index};
    int one = 1, hops = 255;
    int fd = socket(AF_INET6, SOCK_DGRAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
    inet_pton(AF_INET6, GROUP, &join.ipv6mr_multiaddr);
    if (fd >= 0 && setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one)) == 0 &&
        setsockopt(fd, IPPROTO_IPV6, IPV6_V6ONLY, &one, sizeof(one)) == 0 &&
        setsockopt(fd, SOL_SOCKET, SO_BINDTODEVICE, f->name, (socklen_t)strlen(f->name)) == 0 &&
        bind(fd, (struct sockaddr *)&any, sizeof(any)) == 0 &&
        setsockopt(fd, IPPROTO_IPV6, IPV6_JOIN_GROUP, &join, sizeof(join)) == 0 &&
        setsockopt(fd, IPPROTO_IPV6, IPV6_MULTICAST_HOPS, &hops, sizeof(hops)) == 0)
        return fd;
    perror("[cp] announcing CarPlay on the network");
    if (fd >= 0) close(fd);
    return -1;
}

bool cp_mdns_send(int fd, const cp_iface *f, const cp_buf *packet, const struct sockaddr_in6 *to) {
    struct sockaddr_in6 all = {.sin6_family = AF_INET6, .sin6_port = htons(PORT), .sin6_scope_id = f->index};
    inet_pton(AF_INET6, GROUP, &all.sin6_addr);
    if (!to) to = &all;
    return sendto(fd, packet->data, packet->len, 0, (const struct sockaddr *)to, sizeof(*to)) == (ssize_t)packet->len;
}

void cp_mdns_serve(const cp_mdns *m, int fd, const cp_iface *f) {
    uint8_t packet[1500];
    struct sockaddr_in6 from;
    socklen_t size = sizeof(from);
    ssize_t n;
    bool unicast;
    while ((n = recvfrom(fd, packet, sizeof(packet), 0, (struct sockaddr *)&from, &size)) >= 0) {
        if (cp_mdns_asked(m, packet, (size_t)n, &unicast)) cp_mdns_send(fd, f, &m->records, unicast ? &from : NULL);
        size = sizeof(from);
    }
}
