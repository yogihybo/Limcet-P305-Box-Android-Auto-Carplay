/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#include "cp_store.h"

#include "cp_crypto.h"

#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

void cp_hex(char *out, const uint8_t *data, size_t n) {
    for (size_t i = 0; i < n; i++) sprintf(out + 2 * i, "%02x", data[i]);
    out[2 * n] = 0;
}

static int digit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

bool cp_unhex(uint8_t *out, size_t n, const char *hex) {
    if (strlen(hex) != 2 * n) return false;
    for (size_t i = 0; i < n; i++) {
        int hi = digit(hex[2 * i]), lo = digit(hex[2 * i + 1]);
        if (hi < 0 || lo < 0) return false;
        out[i] = (uint8_t)(hi << 4 | lo);
    }
    return true;
}

/* Writes a new file and then renames it, so losing power never leaves half a file. */
static bool replace_file(const char *dir, const char *name, const cp_buf *text) {
    char path[PATH_MAX], temp[PATH_MAX];
    if (snprintf(path, sizeof(path), "%s/%s", dir, name) >= (int)sizeof(path) ||
        snprintf(temp, sizeof(temp), "%s/%s.new", dir, name) >= (int)sizeof(temp))
        return false;
    mkdir(dir, 0700);
    int fd = open(temp, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
    if (fd < 0) return false;
    bool ok = write(fd, text->data, text->len) == (ssize_t)text->len && fsync(fd) == 0;
    ok = close(fd) == 0 && ok && rename(temp, path) == 0;
    int d = open(dir, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (d >= 0) {
        fsync(d);
        close(d);
    }
    return ok;
}

static FILE *open_file(const char *dir, const char *name) {
    char path[PATH_MAX];
    if (snprintf(path, sizeof(path), "%s/%s", dir, name) >= (int)sizeof(path)) return NULL;
    return fopen(path, "re");
}

bool cp_identity_load(cp_identity *id, const char *dir) {
    memset(id, 0, sizeof(*id));
    FILE *f = open_file(dir, "identity");
    if (f) {
        char secret[65], uuid[37];
        bool ok = fscanf(f, "%64s %36s", secret, uuid) == 2 && strlen(uuid) == 36 && cp_unhex(id->secret, 32, secret);
        fclose(f);
        cp_wipe(secret, sizeof(secret));
        if (ok) {
            memcpy(id->id, uuid, sizeof(id->id));
            cp_ed25519_public(id->pub, id->secret);
            return true;
        }
        fputs("[cp] the saved identity isn't valid, making a new one\n", stderr);
    }

    uint8_t u[16];
    char hex[65];
    cp_random(id->secret, 32);
    cp_random(u, sizeof(u));
    cp_ed25519_public(id->pub, id->secret);
    u[6] = (uint8_t)((u[6] & 0x0f) | 0x40); /* the marks of a random UUID */
    u[8] = (uint8_t)((u[8] & 0x3f) | 0x80);
    cp_hex(hex, u, 16);
    snprintf(id->id, sizeof(id->id), "%.8s-%.4s-%.4s-%.4s-%.12s", hex, hex + 8, hex + 12, hex + 16, hex + 20);

    cp_buf text = {0};
    cp_hex(hex, id->secret, 32);
    cp_buf_str(&text, hex);
    cp_buf_str(&text, " ");
    cp_buf_str(&text, id->id);
    cp_buf_str(&text, "\n");
    bool saved = replace_file(dir, "identity", &text);
    cp_wipe(hex, sizeof(hex));
    cp_wipe(text.data, text.len);
    cp_buf_free(&text);
    return saved;
}

/* It becomes a word in a text file. */
static bool usable_id(const char *id) {
    size_t n = strlen(id);
    for (size_t i = 0; i < n; i++)
        if (id[i] <= ' ' || id[i] > '~') return false;
    return n > 0 && n <= CP_PHONE_ID_MAX;
}

bool cp_phone_save(const char *dir, const char *phone_id, const uint8_t key[32]) {
    if (!usable_id(phone_id)) return false;
    cp_buf text = {0};
    char id[CP_PHONE_ID_MAX + 1], hex[65];
    FILE *f = open_file(dir, "phones");
    if (f) {
        while (fscanf(f, "%64s %64s", id, hex) == 2) {
            if (strcmp(id, phone_id) == 0) continue;
            cp_buf_str(&text, id);
            cp_buf_str(&text, " ");
            cp_buf_str(&text, hex);
            cp_buf_str(&text, "\n");
        }
        fclose(f);
    }
    cp_hex(hex, key, 32);
    cp_buf_str(&text, phone_id);
    cp_buf_str(&text, " ");
    cp_buf_str(&text, hex);
    cp_buf_str(&text, "\n");
    bool ok = replace_file(dir, "phones", &text);
    cp_buf_free(&text);
    return ok;
}

bool cp_phone_find(const char *dir, const char *phone_id, uint8_t key[32]) {
    char id[CP_PHONE_ID_MAX + 1], hex[65];
    bool found = false;
    FILE *f = open_file(dir, "phones");
    if (!f) return false;
    while (!found && fscanf(f, "%64s %64s", id, hex) == 2) found = strcmp(id, phone_id) == 0 && cp_unhex(key, 32, hex);
    fclose(f);
    return found;
}

void cp_derived_mac(char out[18], const char *identity_id) {
    uint8_t h[32];
    cp_sha256(h, (cp_part[]){{identity_id, strlen(identity_id)}, {0}});
    h[0] = (uint8_t)((h[0] & 0xfc) | 0x02); /* locally administered, one device */
    snprintf(out, 18, "%02X:%02X:%02X:%02X:%02X:%02X", h[0], h[1], h[2], h[3], h[4], h[5]);
}
