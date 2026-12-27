/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#include "cp_rtsp.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#define MAX_HEAD (64u << 10)
#define MAX_BODY (16u << 20)

/* One word of the request line, up to the next space. */
static bool word(char *out, size_t size, const char **p, const char *end) {
    const char *stop = memchr(*p, ' ', (size_t)(end - *p));
    if (!stop) stop = end;
    size_t n = (size_t)(stop - *p);
    if (n >= size) return false;
    memcpy(out, *p, n);
    out[n] = 0;
    *p = stop < end ? stop + 1 : end;
    return true;
}

/* A header's value, not ended by a 0. NULL if it isn't there. */
static const char *find_header(const cp_request *r, const char *name, size_t *len) {
    const char *p = (const char *)r->head.data, *all = p + r->head.len, *value = NULL;
    size_t want = strlen(name);
    while ((p = memmem(p, (size_t)(all - p), "\r\n", 2)) != NULL) { /* the last of two equal names counts */
        p += 2;
        const char *end = memmem(p, (size_t)(all - p), "\r\n", 2);
        if (!end) end = all;
        const char *colon = memchr(p, ':', (size_t)(end - p));
        if (!colon) continue;
        const char *a = p, *b = colon;
        while (a < b && isspace((unsigned char)*a)) a++;
        while (b > a && isspace((unsigned char)b[-1])) b--;
        if ((size_t)(b - a) != want || strncasecmp(a, name, want) != 0) continue;
        a = colon + 1;
        b = end;
        while (a < b && isspace((unsigned char)*a)) a++;
        while (b > a && isspace((unsigned char)b[-1])) b--;
        value = a;
        *len = (size_t)(b - a);
    }
    return value;
}

bool cp_request_header(const cp_request *r, const char *name, char *value, size_t size) {
    size_t len;
    const char *v = find_header(r, name, &len);
    if (!v || len >= size) return false;
    memcpy(value, v, len);
    value[len] = 0;
    return true;
}

void cp_request_free(cp_request *r) {
    cp_buf_free(&r->head);
    cp_buf_free(&r->body);
    memset(r, 0, sizeof(*r));
}

int cp_request_take(cp_request *r, cp_buf *in) {
    const uint8_t *stop = in->len ? memmem(in->data, in->len, "\r\n\r\n", 4) : NULL;
    if (!stop) return in->len > MAX_HEAD ? -1 : 0;
    size_t head_len = (size_t)(stop - in->data);
    if (head_len > MAX_HEAD) return -1;

    memset(r, 0, sizeof(*r));
    cp_buf_put(&r->head, in->data, head_len);
    cp_buf_u8(&r->head, 0);
    r->head.len--;
    for (size_t i = 0; i < head_len; i++) r->head.data[i] &= 0x7f;
    const char *p = (const char *)r->head.data, *end = memmem(p, head_len, "\r\n", 2);
    if (!end) end = p + head_len;
    bool ok = word(r->method, sizeof(r->method), &p, end) && word(r->path, sizeof(r->path), &p, end);
    if (p >= end)
        snprintf(r->protocol, sizeof(r->protocol), "RTSP/1.0");
    else
        ok = ok && word(r->protocol, sizeof(r->protocol), &p, end);

    /* A length that is no number is refused: taken for 0, the body would count as the next request. */
    size_t n = 0, digits = 0;
    const char *length = find_header(r, "content-length", &digits);
    if (length && (!digits || !isdigit((unsigned char)*length))) ok = false;
    for (; digits && isdigit((unsigned char)*length) && n <= MAX_BODY; length++, digits--) n = 10 * n + (size_t)(*length - '0');
    if (!ok || n > MAX_BODY) {
        cp_request_free(r);
        return -1;
    }
    if (in->len - head_len - 4 < n) {
        cp_request_free(r);
        return 0;
    }
    cp_buf_put(&r->body, in->data + head_len + 4, n);
    cp_buf_drop(in, head_len + 4 + n);
    return 1;
}

static const char *status_text(int status) {
    switch (status) {
    case 400: return "Bad Request";
    case 404: return "Not Found";
    case 470: return "Connection Authorization Required";
    case 500: return "Internal Server Error";
    default: return "OK";
    }
}

void cp_response(cp_buf *out, const cp_request *r, int status, const char *type, const void *body, size_t len) {
    char line[128], cseq[64];
    if (!status) status = 200;
    snprintf(line, sizeof(line), "%s %d %s\r\n", r->protocol, status, status_text(status));
    cp_buf_str(out, line);
    if (type) {
        snprintf(line, sizeof(line), "Content-Type: %s\r\n", type);
        cp_buf_str(out, line);
    }
    if (cp_request_header(r, "cseq", cseq, sizeof(cseq))) {
        snprintf(line, sizeof(line), "CSeq: %s\r\n", cseq);
        cp_buf_str(out, line);
    }
    snprintf(line, sizeof(line), "Content-Length: %zu\r\n\r\n", len);
    cp_buf_str(out, line);
    if (len) cp_buf_put(out, body, len);
}
