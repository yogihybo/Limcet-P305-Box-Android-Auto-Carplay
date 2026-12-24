#include "aap_wifi_password.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/random.h>
#include <sys/stat.h>
#include <unistd.h>

#ifndef AAP_WIFI_PASSWORD_DIRS /* the tests use their own */
#define AAP_WIFI_PASSWORD_DIRS "/data", "/tmp"
#endif

static const char *const kDirs[] = {AAP_WIFI_PASSWORD_DIRS};
#define DIR_COUNT (sizeof(kDirs) / sizeof(kDirs[0]))

/* 32 characters, so 5 random bits each with no bias. No 0/o or 1/l, which look alike. */
static const char kAlphabet[] = "abcdefghijkmnpqrstuvwxyz23456789";
#define NEW_LENGTH 12 /* 60 bits */

_Static_assert(sizeof(kAlphabet) - 1 == 32, "the alphabet must have 32 characters");

static bool load(const char *dir, char out[AAP_WIFI_PASSWORD_MAX]) {
    char path[128], buf[128];
    snprintf(path, sizeof(path), "%s/wifi_password", dir);
    FILE *f = fopen(path, "r");
    if (!f) return false;
    size_t n = fread(buf, 1, sizeof(buf), f);
    fclose(f);
    if (n > 0 && buf[n - 1] == '\n') n--;

    /* A damaged file must not stop the access point: treat it as missing. */
    if (n < 8 || n >= AAP_WIFI_PASSWORD_MAX) return false;
    for (size_t i = 0; i < n; i++) {
        if (buf[i] < '!' || buf[i] > '~') return false;
    }
    memcpy(out, buf, n);
    out[n] = '\0';
    return true;
}

static bool generate(char out[AAP_WIFI_PASSWORD_MAX]) {
    unsigned char raw[NEW_LENGTH];
    size_t got = 0;
    /* getrandom() waits until the kernel's generator is ready; /dev/urandom doesn't. */
    while (got < sizeof(raw)) {
        ssize_t n = getrandom(raw + got, sizeof(raw) - got, 0);
        if (n > 0) got += (size_t)n;
        else if (n < 0 && errno != EINTR) return false;
    }
    for (size_t i = 0; i < NEW_LENGTH; i++) out[i] = kAlphabet[raw[i] & 31];
    out[NEW_LENGTH] = '\0';
    return true;
}

/* Written in full under another name first, so a power cut can't leave half a password.
 * Without `replace`, a good password saved meanwhile by another process is kept. */
static bool save(const char *dir, const char *password, bool replace) {
    char path[128], tmp[128], existing[AAP_WIFI_PASSWORD_MAX];
    snprintf(path, sizeof(path), "%s/wifi_password", dir);
    snprintf(tmp, sizeof(tmp), "%s/wifi_password.XXXXXX", dir);

    int fd = mkstemp(tmp); /* readable by root only */
    if (fd < 0) return false;
    size_t len = strlen(password);
    bool ok = write(fd, password, len) == (ssize_t)len && write(fd, "\n", 1) == 1 && fsync(fd) == 0;
    if (close(fd) != 0) ok = false;

    if (ok && !replace) {
        if (link(tmp, path) == 0) {
            unlink(tmp);
            return true;
        }
        if (errno == EEXIST && load(dir, existing)) {
            unlink(tmp);
            return true; /* the caller reads back whichever one is in place */
        }
    }
    if (ok) ok = rename(tmp, path) == 0;
    if (!ok) unlink(tmp);
    return ok;
}

static bool create(char out[AAP_WIFI_PASSWORD_MAX], bool replace) {
    char fresh[AAP_WIFI_PASSWORD_MAX];
    if (!generate(fresh)) return false;
    for (size_t i = 0; i < DIR_COUNT; i++) {
        if (save(kDirs[i], fresh, replace) && load(kDirs[i], out)) return true;
    }
    return false;
}

bool aap_wifi_password_get(char out[AAP_WIFI_PASSWORD_MAX]) {
    for (size_t i = 0; i < DIR_COUNT; i++) {
        if (load(kDirs[i], out)) return true;
    }
    return create(out, false);
}

bool aap_wifi_password_renew(char out[AAP_WIFI_PASSWORD_MAX]) {
    return create(out, true);
}
