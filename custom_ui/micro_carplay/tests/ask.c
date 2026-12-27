/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */

/* Reads one question per line and answers each with one line. reference/src/main.rs does the same with
 * LIVI's code, and compare.py asks both. */
#include "cp_crypto.h"
#include "cp_info.h"
#include "cp_mdns.h"
#include "cp_pair.h"
#include "cp_rtp.h"
#include "cp_rtsp.h"
#include "cp_screen.h"
#include "cp_tlv8.h"
#include "iap2_link.h"
#include "iap2_msg.h"
#include "iap2_session.h"

#include <arpa/inet.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *dir;
static cp_pair_setup setup;
static cp_pair_verify verify;

static cp_buf hex_arg(const char *s) {
    cp_buf b = {0};
    if (*s == '.') s++;
    size_t n = strlen(s) / 2;
    if (!cp_unhex(cp_buf_grow(&b, n), n, s)) {
        fprintf(stderr, "not hexadecimal: %.40s\n", s);
        exit(1);
    }
    return b;
}

/* Freed after each question, so the sanitizer only reports what our code forgets to free. */
static uint8_t *keys[8];
static int key_count;

static const uint8_t *key_arg(const char *s) {
    return keys[key_count++] = hex_arg(s).data;
}

static void show(const void *data, size_t n) {
    for (size_t i = 0; i < n; i++) printf("%02x", ((const uint8_t *)data)[i]);
}

static void show_buf(cp_buf *b) {
    show(b->data, b->len);
    cp_buf_free(b);
}

static const char *field(char **a, int n, const char *name) {
    size_t len = strlen(name);
    for (int i = 0; i < n; i++)
        if (strncmp(a[i], name, len) == 0 && a[i][len] == '=') return a[i] + len + 1;
    exit(1);
}

static void show_video(void *ctx, const uint8_t *data, size_t len) {
    (void)ctx;
    printf("v:");
    show(data, len);
    printf(" ");
}

/* key, then the bytes in pieces */
static void video(char **a, int n) {
    cp_screen s;
    cp_buf key = hex_arg(a[0]);
    cp_screen_init(&s, key.data, show_video, NULL);
    for (int i = 1; i < n; i++) {
        cp_buf piece = hex_arg(a[i]);
        cp_buf_put(&s.in, piece.data, piece.len);
        cp_buf_free(&piece);
        if (cp_screen_run(&s)) continue;
        printf("stop ");
        break;
    }
    cp_screen_free(&s);
    cp_buf_free(&key);
}

/* key, then steps: p:packet, r:packet that was asked for, a:time to ask for lost ones */
static void rtp(char **a, int n) {
    cp_rtp r;
    cp_rtp_run runs[CP_RTP_RUNS];
    cp_buf key = hex_arg(a[0]);
    cp_rtp_init(&r, key.data);
    for (int i = 1; i < n; i++) {
        cp_rtp_packet p;
        if (a[i][0] == 'a') {
            size_t count = cp_rtp_missing(&r, 1 + strtoull(a[i] + 2, NULL, 10), runs);
            for (size_t k = 0; k < count; k++) printf("a:%u+%u ", runs[k].first, runs[k].count);
            continue;
        }
        cp_buf data = hex_arg(a[i] + 2);
        if (cp_rtp_open(&r, data.data, data.len, a[i][0] == 'r', &p)) {
            printf("p:%u:", p.sample);
            show_buf(&p.data);
            printf(" ");
        }
        cp_buf_free(&data);
    }
    cp_buf_free(&key);
}

static const cp_insets *insets_arg(cp_insets *v, const char *s) {
    return sscanf(s, "%d,%d,%d,%d", &v->top, &v->bottom, &v->left, &v->right) == 4 ? v : NULL;
}

static void info(char **a, int n) {
#define NUM(f) atoi(field(a, n, f))
    cp_insets view, safe;
    cp_buf icon = hex_arg(field(a, n, "icon")), out = {0};
    cp_info in = {
        .name = field(a, n, "name"),
        .brand = "LIVI",
        .device_id = "AA:BB:CC:DD:EE:FF",
        .bt_mac = "11:22:33:44:55:66",
        .source_version = "950.7.1",
        .width = NUM("w"),
        .height = NUM("h"),
        .fps = NUM("fps"),
        .width_mm = NUM("wmm"),
        .height_mm = NUM("hmm"),
        .primary_input = NUM("input"),
        .view_area = insets_arg(&view, field(a, n, "view")),
        .safe_area = insets_arg(&safe, field(a, n, "safe")),
        .draw_outside_safe_area = NUM("outside"),
        .sample_rate = NUM("rate"),
        .right_hand_drive = NUM("rhd"),
        .night = NUM("night"),
        .appearance_setting = NUM("setting"),
        .icon_label = "Car",
        .icon_png = icon.len ? icon.data : NULL,
        .icon_len = icon.len,
        .icon_size = 120,
    };
    cp_val *v = cp_info_build(&in);
    cp_plist_encode(&out, v);
    show_buf(&out);
    cp_val_free(v);
    cp_buf_free(&icon);
}

/* --- The Apple chip, pretended --- */

static int chip_major(void *ctx) { return *(int *)ctx; }

static bool chip_certificate(void *ctx, cp_buf *out) {
    (void)ctx;
    for (int i = 0; i < 908; i++) cp_buf_u8(out, (uint8_t)(i % 251));
    return true;
}

static bool chip_sign(void *ctx, const uint8_t *digest, size_t len, cp_buf *out) {
    (void)ctx;
    while (len--) cp_buf_u8(out, digest[len]); /* backwards, so the test can see what was signed */
    return true;
}

static int major = 2;
static const cp_auth_chip chip = {&major, chip_major, chip_certificate, chip_sign};

/* --- iAP2 --- */

static cp_buf heard;

static void deliver(void *ctx, uint8_t session, const uint8_t *data, size_t len) {
    (void)ctx;
    char text[8];
    snprintf(text, sizeof(text), " %d:", session);
    cp_buf_str(&heard, text);
    for (size_t i = 0; i < len; i++) {
        snprintf(text, sizeof(text), "%02x", data[i]);
        cp_buf_str(&heard, text);
    }
}

/* A list of steps: s@time, f@time:hex, t@time, x@time:session:hex, e@time */
static void link_steps(char **a, int n) {
    iap2_link l;
    iap2_link_init(&l, deliver, NULL);
    for (int i = 0; i < n; i++) {
        char *at = strchr(a[i], '@'), *arg = strchr(a[i], ':'), *more = arg ? strchr(arg + 1, ':') : NULL;
        uint64_t now = strtoull(at + 1, NULL, 10);
        cp_buf data = {0};
        if (arg) data = hex_arg((more ? more : arg) + 1);
        switch (a[i][0]) {
        case 's': iap2_link_start(&l, now); break;
        case 'f': iap2_link_feed(&l, data.data, data.len, now); break;
        case 't': iap2_link_tick(&l, now); break;
        case 'x': iap2_link_send(&l, (uint8_t)atoi(arg + 1), data.data, data.len, now); break;
        default: iap2_link_closed(&l);
        }
        cp_buf_free(&data);
        printf("%d %llu ", l.state, (unsigned long long)iap2_link_deadline(&l));
        show(l.out.data, l.out.len);
        cp_buf_clear(&l.out);
        printf("%.*s | ", (int)heard.len, heard.len ? (char *)heard.data : "");
        cp_buf_clear(&heard);
    }
    iap2_link_free(&l);
}

static void session(char **a, int n) {
    static const iap2_config config = {
        .name = "Limcet Auto",
        .brand = "LIVI",
        .bt_mac = {0xaa, 0xbb, 0xcc, 0x11, 0x22, 0x33},
        .ssid = "Limcet Auto",
        .passphrase = "a passphrase",
        .channel = 36,
        .address = "fe80::1234:5678",
        .port = 7000,
        .device_id = "AA:BB:CC:DD:EE:FF",
        .public_key = "00ff00ff00ff00ff00ff00ff00ff00ff00ff00ff00ff00ff00ff00ff00ff00ff",
        .source_version = "950.7.1",
    };
    iap2_session s;
    cp_buf in = {0}, msg = {0}, out = {0};
    iap2_session_init(&s, &config, &chip);
    for (int i = 0; i < n; i++) {
        cp_buf b = hex_arg(a[i]);
        cp_buf_put(&in, b.data, b.len);
        cp_buf_free(&b);
    }
    while (iap2_msg_take(&in, &msg)) iap2_session_handle(&s, &msg, &out);
    printf("%s ", s.step == IAP2_FAILED ? "failed" : "ok");
    show_buf(&out);
    cp_buf_free(&in);
    cp_buf_free(&msg);
}

static void mdns(char **a) {
    cp_mdns m;
    cp_mdns_service s = {.name = "LIVI", .port = (uint16_t)atoi(a[1]), .device_id = a[2], .source_version = a[3], .pairing_id = a[4], .public_key = a[5]};
    cp_buf question = hex_arg(a[7]);
    bool unicast;
    inet_pton(AF_INET6, a[6], &s.address);
    cp_mdns_init(&m, &s);
    if (cp_mdns_asked(&m, question.data, question.len, &unicast))
        printf("asked %d ", unicast);
    else
        printf("no ");
    show(m.records.data, m.records.len);
    cp_mdns_free(&m);
    cp_buf_free(&question);
}

/* --- The questions --- */

static void header(const cp_request *r, const char *name) {
    char v[256];
    if (cp_request_header(r, name, v, sizeof(v))) {
        show(v, strlen(v));
        printf(" ");
    } else {
        printf("- ");
    }
}

static bool answer(char **a, int n) {
    const char *q = a[0];
    cp_buf out = {0}, x = {0}, y = {0};
    uint8_t h[64], h2[64];
    if (!strcmp(q, "tlv_enc")) {
        for (int i = 1; i < n; i++) {
            x = hex_arg(strchr(a[i], ':') + 1);
            cp_tlv8_put(&out, (uint8_t)atoi(a[i]), x.data, x.len);
            cp_buf_free(&x);
        }
    } else if (!strcmp(q, "tlv_dec")) {
        x = hex_arg(a[1]);
        for (int t = 0; t < 256; t++) {
            if (!cp_tlv8_get(&y, x.data, x.len, (uint8_t)t)) continue;
            printf("%d:", t);
            show(y.data, y.len);
            printf(" ");
        }
    } else if (!strcmp(q, "plist")) {
        x = hex_arg(a[1]);
        cp_val *v = cp_plist_decode(x.data, x.len);
        if (v) {
            cp_val *copy = cp_copy(v);
            cp_plist_encode(&out, copy);
            cp_val_free(copy);
        } else {
            printf("refused");
        }
        cp_val_free(v);
    } else if (!strcmp(q, "hkdf")) {
        x = hex_arg(a[1]);
        cp_hkdf_sha512(h, x.data, x.len, a[2], a[3]);
        show(h, 32);
    } else if (!strcmp(q, "sha")) {
        x = hex_arg(a[1]);
        cp_part parts[] = {{x.data, x.len}, {0}};
        cp_sha1(h, parts);
        show(h, 20);
        cp_sha256(h, parts);
        printf(" ");
        show(h, 32);
        cp_sha512(h, parts);
        printf(" ");
        show(h, 64);
    } else if (!strcmp(q, "seal")) {
        x = hex_arg(a[3]);
        y = hex_arg(a[4]);
        cp_chacha_seal(cp_buf_grow(&out, x.len + CP_TAG_LEN), key_arg(a[1]), key_arg(a[2]), x.data, x.len, y.data, y.len);
    } else if (!strcmp(q, "open")) {
        x = hex_arg(a[3]);
        y = hex_arg(a[4]);
        cp_buf_grow(&out, x.len);
        if (cp_chacha_open(out.data, key_arg(a[1]), key_arg(a[2]), x.data, x.len, y.data, y.len)) {
            out.len -= CP_TAG_LEN;
        } else {
            out.len = 0;
            printf("refused");
        }
    } else if (!strcmp(q, "ctr")) {
        x = hex_arg(a[3]);
        cp_aes_ctr(cp_buf_grow(&out, x.len), key_arg(a[1]), key_arg(a[2]), x.data, x.len);
    } else if (!strcmp(q, "sign")) {
        x = hex_arg(a[2]);
        cp_ed25519_public(h, key_arg(a[1]));
        cp_ed25519_sign(h2, key_arg(a[1]), x.data, x.len);
        show(h, 32);
        printf(" ");
        show(h2, 64);
    } else if (!strcmp(q, "check")) {
        cp_buf sig = hex_arg(a[3]);
        x = hex_arg(a[1]);
        y = hex_arg(a[2]);
        printf("%s", cp_ed25519_verify(x.data, x.len, y.data, y.len, sig.data, sig.len) ? "true" : "false");
        cp_buf_free(&sig);
    } else if (!strcmp(q, "nonce")) {
        cp_nonce_counter(h, strtoull(a[1], NULL, 10));
        cp_nonce_label(h2, a[2]);
        show(h, 12);
        printf(" ");
        show(h2, 12);
    } else if (!strcmp(q, "keys")) {
        uint8_t k[6][32];
        const uint8_t *shared = key_arg(a[1]);
        cp_keys_control(shared, k[0], k[1]);
        cp_keys_events(shared, k[2], k[3]);
        cp_key_stream(shared, a[2], true, k[4]);
        cp_key_stream(shared, a[2], false, k[5]);
        for (int i = 0; i < 6; i++) {
            show(k[i], 32);
            printf(" ");
        }
    } else if (!strcmp(q, "srp")) {
        cp_srp s;
        cp_srp_start_with(&s, "Pair-Setup", "3939", key_arg(a[1]), key_arg(a[2]));
        show(s.pub, CP_SRP_LEN);
        x = hex_arg(a[3]);
        y = hex_arg(a[4]);
        if (cp_srp_verify(&s, x.data, x.len, y.data, y.len, h, h2)) {
            printf(" ");
            show(h, 64);
            printf(" ");
            show(h2, 64);
        } else {
            printf(" refused");
        }
    } else if (!strcmp(q, "seals") || !strcmp(q, "opens")) {
        cp_cipher c;
        cp_buf plain = {0};
        cp_cipher_init(&c, key_arg(a[1]), key_arg(a[2]));
        for (int i = 3; i < n; i++) {
            x = hex_arg(a[i]);
            if (q[0] == 's') {
                cp_cipher_seal(&c, x.data, x.len, &out);
                show_buf(&out);
                printf(" ");
            } else {
                cp_buf_put(&y, x.data, x.len);
                bool ok = cp_cipher_open(&c, &y, &plain);
                printf("%s ", ok ? "ok" : "refused");
                show(plain.data, plain.len);
                printf(" ");
                if (!ok) break;
            }
            cp_buf_free(&x);
        }
        cp_buf_free(&plain);
    } else if (!strcmp(q, "rtsp")) {
        cp_request r;
        int got;
        char *text = NULL; /* a refusal is about the whole input */
        size_t size;
        FILE *real = stdout, *mem = open_memstream(&text, &size);
        cp_buf body = hex_arg(a[3]);
        x = hex_arg(a[1]);
        stdout = mem;
        while ((got = cp_request_take(&r, &x)) == 1) {
            show(r.method, strlen(r.method));
            printf(" ");
            show(r.path, strlen(r.path));
            printf(" ");
            show(r.protocol, strlen(r.protocol));
            printf(" ");
            header(&r, "cseq");
            header(&r, "x-test");
            show(r.body.data, r.body.len);
            printf(" ");
            cp_response(&y, &r, atoi(a[2]), "text/x", body.data, body.len);
            show_buf(&y);
            printf(" ");
            cp_request_free(&r);
        }
        show(x.data, x.len);
        fclose(mem);
        stdout = real;
        printf("%s", got < 0 ? "refused" : text);
        free(text);
        cp_buf_free(&body);
    } else if (!strcmp(q, "touch")) {
        cp_touch t[4];
        for (int i = 1; i < n; i += 3) t[i / 3] = (cp_touch){atoi(a[i]), atoi(a[i + 1]), atoi(a[i + 2]) != 0};
        cp_touch_report(h, t, (size_t)n / 3);
        show(h, CP_TOUCH_REPORT_LEN);
    } else if (!strcmp(q, "knob")) {
        cp_knob_report(h, atoi(a[1]), atoi(a[2]), atoi(a[3]), atoi(a[4]), atoi(a[5]), atoi(a[6]));
        show(h, CP_KNOB_REPORT_LEN);
    } else if (!strcmp(q, "mac")) {
        char mac[18];
        cp_derived_mac(mac, a[1]);
        printf("%s", mac);
    } else if (!strcmp(q, "info")) {
        info(a + 1, n - 1);
    } else if (!strcmp(q, "mdns")) {
        mdns(a);
    } else if (!strcmp(q, "link")) {
        link_steps(a + 1, n - 1);
    } else if (!strcmp(q, "video")) {
        video(a + 1, n - 1);
    } else if (!strcmp(q, "rtp")) {
        rtp(a + 1, n - 1);
    } else if (!strcmp(q, "session")) {
        session(a + 1, n - 1);
    } else if (!strcmp(q, "pair_reset")) {
        memset(&setup, 0, sizeof(setup));
        memset(&verify, 0, sizeof(verify));
    } else if (!strcmp(q, "pair_setup") || !strcmp(q, "pair_verify")) {
        cp_identity id = {.id = "11111111-2222-4333-8444-555555555555"};
        memcpy(id.secret, key_arg(a[1]), 32);
        cp_ed25519_public(id.pub, id.secret);
        x = hex_arg(a[2]);
        if (q[5] == 's')
            cp_pair_setup_handle(&setup, &id, dir, x.data, x.len, &out);
        else
            cp_pair_verify_handle(&verify, &id, dir, x.data, x.len, &out);
    } else if (!strcmp(q, "auth_setup")) { /* the rest is asked of our code only */
        major = atoi(a[1]);
        x = hex_arg(a[2]);
        printf("%d ", cp_auth_setup(&chip, x.data, x.len, &out));
    } else if (!strcmp(q, "identity")) {
        cp_identity id;
        bool saved = cp_identity_load(&id, dir);
        printf("%d %s ", saved, id.id);
        show(id.pub, 32);
    } else if (!strcmp(q, "phone_save")) {
        printf("%d", cp_phone_save(dir, a[1], key_arg(a[2])));
    } else if (!strcmp(q, "phone_find")) {
        if (cp_phone_find(dir, a[1], h)) show(h, 32);
    } else if (!strcmp(q, "features")) {
        char text[32];
        cp_features_text(text);
        printf("%s", text);
    } else {
        return false;
    }
    show_buf(&out);
    cp_buf_free(&x);
    cp_buf_free(&y);
    return true;
}

int main(int argc, char **argv) {
    if (argc != 2) return 1;
    dir = argv[1];
    char *line = NULL;
    size_t cap = 0;
    ssize_t len;
    while ((len = getline(&line, &cap, stdin)) > 0) {
        if (line[len - 1] == '\n') line[len - 1] = 0;
        int n = 0, room = 16;
        char **a = malloc((size_t)room * sizeof(*a));
        for (char *p = strtok(line, " "); p; p = strtok(NULL, " ")) {
            if (n + 1 >= room) a = realloc(a, (size_t)(room *= 2) * sizeof(*a));
            a[n++] = p;
        }
        printf("= ");
        if (!answer(a, n)) {
            fprintf(stderr, "unknown question %s\n", a[0]);
            return 1;
        }
        printf("\n");
        fflush(stdout);
        while (key_count) free(keys[--key_count]);
        free(a);
    }
    free(line);
    cp_buf_free(&heard);
    return 0;
}
