/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#include "cp_bluetooth.h"
#include "cp_chip.h"
#include "cp_control.h"
#include "cp_crypto.h"
#include "cp_mdns.h"
#include "cp_net.h"
#include "cp_session.h"
#include "cp_ui.h"
#include "iap2_conn.h"

#include <errno.h>
#include <fcntl.h>
#include <linux/fb.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

#define NAME "Limcet Auto"
#define BRAND "Limcet"
#define SOURCE_VERSION "950.7.1"
#define PORT 7000
#define NETWORK_WAIT_MS 20000
#define NETWORK_CHECK_MS 5000
#define MAX_CONTROLS 4

static struct {
    const char *iface_name, *wifi_file, *dir, *socket;
    const char *mark; /* a file that is there while a phone runs CarPlay; custom_ui looks for it */
    cp_iface iface;
    cp_wifi wifi;
    cp_identity id;
    char public_key[65];
    cp_chip chip;
    cp_auth_chip auth;
    cp_info info;
    iap2_config iap2;
    cp_control_config control;
    cp_mdns mdns;
    cp_bluetooth bluetooth;

    iap2_conn phone; /* one at a time */
    bool have_phone;
    struct control {
        int fd; /* 0: this place is free */
        cp_control c;
        cp_session *session; /* NULL until the phone sets one up. Only one of them has it */
    } controls[MAX_CONTROLS];
    cp_session_config session_config;
    cp_ui ui;
    bool hidden, marked;
} box = {.iface_name = "wlan0", .wifi_file = "/tmp/hostapd-custom_ui.conf", .dir = "/data/carplay", .socket = "/tmp/carplay-sidecar.sock",
         .mark = "/tmp/carplay", .marked = true /* perhaps: we may have crashed */};

static volatile sig_atomic_t stopped;
static void stop(int sig) {
    (void)sig;
    stopped = 1;
}

/* --- Preparing --- */

static bool find_network(void) {
    uint64_t end = cp_now() + NETWORK_WAIT_MS;
    while (!cp_iface_find(&box.iface, box.iface_name)) {
        if (stopped || cp_now() >= end) return false;
        usleep(200000);
    }
    return true;
}

static void screen_size(int *width, int *height) {
    struct fb_var_screeninfo v;
    int fd = open("/dev/fb0", O_RDONLY | O_CLOEXEC);
    *width = 800;
    *height = 480;
    if (fd < 0) return;
    if (ioctl(fd, FBIOGET_VSCREENINFO, &v) == 0 && v.xres && v.yres) {
        *width = (int)v.xres;
        *height = (int)v.yres;
    }
    close(fd);
}

static bool load_identity(void) {
    if (mkdir(box.dir, 0700) != 0 && errno != EEXIST) {
        perror(box.dir);
        return false;
    }
    if (!cp_identity_load(&box.id, box.dir)) return false;
    cp_hex(box.public_key, box.id.pub, 32);
    return true;
}

static int session_request(void *ctx, const cp_request *r, const uint8_t shared[32], cp_buf *body);
static void disconnect_bluetooth(const char *phone);

/* Needs the network, the chip, the identity and the Bluetooth address. */
static void describe(void) {
    box.info = (cp_info){
        .name = NAME,
        .brand = BRAND,
        .device_id = box.iface.mac,
        .bt_mac = box.bluetooth.address,
        .source_version = SOURCE_VERSION,
        .fps = 30,
        .primary_input = CP_INPUT_TOUCH,
        .sample_rate = 48000,
        .icon_label = NAME,
    };
    screen_size(&box.info.width, &box.info.height);
    box.iap2 = (iap2_config){
        .name = NAME,
        .brand = BRAND,
        .ssid = box.wifi.ssid,
        .passphrase = box.wifi.passphrase,
        .channel = box.wifi.channel,
        .address = box.iface.address_text,
        .port = PORT,
        .device_id = box.iface.mac,
        .public_key = box.public_key,
        .source_version = SOURCE_VERSION,
    };
    unsigned m[6] = {0};
    sscanf(box.bluetooth.address, "%x:%x:%x:%x:%x:%x", &m[0], &m[1], &m[2], &m[3], &m[4], &m[5]);
    for (int i = 0; i < 6; i++) box.iap2.bt_mac[i] = (uint8_t)m[i];
    box.control = (cp_control_config){&box.id, box.dir, &box.auth, &box.info, session_request};
    box.session_config = (cp_session_config){&box.iface, &box.info, &box.iap2, &box.auth, disconnect_bluetooth};
    cp_mdns_free(&box.mdns);
    cp_mdns_init(&box.mdns, &(cp_mdns_service){
                                .name = BRAND,
                                .port = PORT,
                                .device_id = box.iface.mac,
                                .source_version = SOURCE_VERSION,
                                .pairing_id = box.id.id,
                                .public_key = box.public_key,
                                .address = box.iface.address,
                            });
}

/* --- Connections --- */

static void phone_connected(void *ctx, int fd, const char *phone) {
    (void)ctx;
    (void)phone; /* its address stays out of the log */
    if (box.have_phone) iap2_conn_close(&box.phone); /* a phone that comes back without saying goodbye */
    printf("[cp] a phone connected over Bluetooth\n");
    iap2_conn_open(&box.phone, fd, &box.iap2, &box.auth, false);
    box.have_phone = true;
}

static void run_phone(void) {
    if (!box.have_phone || iap2_conn_run(&box.phone)) return;
    iap2_conn_close(&box.phone);
    box.have_phone = false;
    printf("[cp] the phone's Bluetooth connection ended\n");
}

static void disconnect_bluetooth(const char *phone) { cp_bluetooth_disconnect(&box.bluetooth, phone); }

static cp_session *session(void) {
    for (int i = 0; i < MAX_CONTROLS; i++)
        if (box.controls[i].session) return box.controls[i].session;
    return NULL;
}

/* Tells custom_ui whether a phone runs CarPlay. */
static void mark(void) {
    cp_session *s = session();
    bool live = s && cp_session_live(s);
    if (live == box.marked) return;
    box.marked = live;
    if (!live) {
        unlink(box.mark);
        return;
    }
    int fd = open(box.mark, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    if (fd < 0 || write(fd, "1\n", 2) != 2) perror(box.mark);
    if (fd >= 0) close(fd);
}

static int session_request(void *ctx, const cp_request *r, const uint8_t shared[32], cp_buf *body) {
    struct control *k = ctx;
    if (!k->session && strcmp(r->method, "SETUP") != 0) return 200; /* nothing to do it with */
    if (!k->session) {
        struct sockaddr_in6 phone;
        socklen_t len = sizeof(phone);
        if (getpeername(k->fd, (struct sockaddr *)&phone, &len) != 0) return 500;
        for (int i = 0; i < MAX_CONTROLS; i++) { /* the phone came back on a new connection */
            cp_session_close(box.controls[i].session);
            box.controls[i].session = NULL;
        }
        k->session = cp_session_open(&box.session_config, &phone.sin6_addr, shared);
        cp_session_show(k->session, !box.hidden);
    }
    return cp_session_request(k->session, r, body);
}

static const char *ui_command(const char *line) {
    static char status[64];
    cp_session *s = session();
    char action[8];
    int x, y;
    if (sscanf(line, "TOUCH %d %d %7s", &x, &y, action) == 3) {
        if (s) cp_session_touch(s, x, y, strcmp(action, "UP") != 0);
        return NULL;
    }
    if (sscanf(line, "KEY %d", &x) == 1) {
        if (s) cp_session_key(s, (unsigned)x);
        return NULL;
    }
    if (sscanf(line, "ROTARY %d", &x) == 1) {
        if (s) cp_session_turn(s, x);
        return NULL;
    }
    if (!strcmp(line, "STATUS")) {
        bool live = s && cp_session_live(s), busy = s || box.have_phone;
        snprintf(status, sizeof(status), "STATE %s\n", live ? "Connected CarPlay" : busy ? "Connecting CarPlay" : "Idle Waiting for phone");
        return status;
    }
    if (!strcmp(line, "FOCUS")) return s && cp_session_wants_menu(s) ? "NATIVE\n" : "PROJECTED\n";
    if (!strcmp(line, "SHOW") || !strcmp(line, "RESUME") || !strcmp(line, "HIDE") || !strcmp(line, "NATIVE")) {
        box.hidden = !strcmp(line, "HIDE") || !strcmp(line, "NATIVE");
        if (s) cp_session_show(s, !box.hidden);
    } else if (sscanf(line, "NIGHT %d", &x) == 1) {
        box.info.night = x == 1;
        if (s) cp_session_night(s, box.info.night);
    } else if (sscanf(line, "AUDIOFOCUS %d", &x) == 1) {
        if (s) cp_session_take_sound(s, x != 1);
    }
    return "OK\n";
}

static void accept_control(int listener) {
    int fd = accept4(listener, NULL, NULL, SOCK_CLOEXEC | SOCK_NONBLOCK);
    if (fd < 0) return;
    for (int i = 0; i < MAX_CONTROLS; i++) {
        if (box.controls[i].fd) continue;
        box.controls[i].fd = fd;
        cp_control_init(&box.controls[i].c, &box.control);
        box.controls[i].c.ctx = &box.controls[i];
        printf("[cp] the phone connected over Wi-Fi\n");
        return;
    }
    close(fd);
}

static void close_control(struct control *k) {
    if (!k->fd) return;
    cp_session_close(k->session);
    k->session = NULL;
    close(k->fd);
    k->fd = 0;
    cp_control_free(&k->c);
}

static void run_control(struct control *k) {
    int got;
    while ((got = cp_receive(k->fd, &k->c.in)) > 0) {}
    bool alive = cp_control_handle(&k->c);
    if (cp_flush(k->fd, &k->c.out) && alive && got == 0 && (!k->session || cp_session_run(k->session))) return;
    close_control(k);
    printf("[cp] the phone's Wi-Fi connection ended\n");
}

/* Until told to stop, or something we depend on is gone: returns the exit code. */
static int run(int listener, int mdns) {
    uint64_t announce = cp_now(), check = announce + NETWORK_CHECK_MS;
    int announced = 0;
    while (!stopped) {
        struct pollfd p[4 + MAX_CONTROLS + CP_SESSION_FDS + CP_UI_CLIENTS + 1];
        nfds_t n = 0;
        p[n++] = (struct pollfd){cp_bluetooth_fd(&box.bluetooth), POLLIN, 0};
        p[n++] = (struct pollfd){listener, POLLIN, 0};
        p[n++] = (struct pollfd){mdns, POLLIN, 0};
        if (box.have_phone)
            p[n++] = (struct pollfd){box.phone.fd, (short)(box.phone.link.out.len ? POLLIN | POLLOUT : POLLIN), 0};
        for (int i = 0; i < MAX_CONTROLS; i++)
            if (box.controls[i].fd)
                p[n++] = (struct pollfd){box.controls[i].fd, (short)(box.controls[i].c.out.len ? POLLIN | POLLOUT : POLLIN), 0};

        cp_session *s = session();
        if (s) n += cp_session_poll(s, p + n);
        n += cp_ui_poll(&box.ui, p + n);

        uint64_t now = cp_now(), next = check;
        if (s && cp_session_deadline(s) < next) next = cp_session_deadline(s);
        if (announced < 3 && announce < next) next = announce;
        uint64_t due = box.have_phone ? iap2_link_deadline(&box.phone.link) : 0;
        if (due && due < next) next = due;
        if (poll(p, n, next > now ? (int)(next - now) : 0) < 0 && errno != EINTR) return 1;

        now = cp_now();
        if (announced < 3 && announce <= now) { /* three times, a second apart */
            cp_mdns_send(mdns, &box.iface, &box.mdns.records, NULL);
            announced++;
            announce = now + 1000;
        }
        if (p[2].revents) cp_mdns_serve(&box.mdns, mdns, &box.iface);
        if (p[1].revents) accept_control(listener);
        for (int i = 0; i < MAX_CONTROLS; i++)
            if (box.controls[i].fd) run_control(&box.controls[i]);
        run_phone();
        mark(); /* before custom_ui gets an answer */
        cp_ui_run(&box.ui);
        mark();
        if (!cp_bluetooth_run(&box.bluetooth)) {
            fprintf(stderr, "[cp] Bluetooth is gone\n");
            return 1;
        }
        if (check <= now) {
            cp_iface f;
            check = now + NETWORK_CHECK_MS;
            if (!cp_iface_find(&f, box.iface_name) || memcmp(&f.address, &box.iface.address, 16) != 0) {
                fprintf(stderr, "[cp] the Wi-Fi network is gone\n");
                return 1;
            }
        }
    }
    return 0;
}

static int serve(void) {
    int listener = -1, mdns = -1, code = 1;
    cp_ipv6_switch(box.iface_name, true);
    if (!find_network())
        fprintf(stderr, "[cp] no IPv6 address on %s: is the access point running?\n", box.iface_name);
    else if (!cp_wifi_read(&box.wifi, box.wifi_file))
        fprintf(stderr, "[cp] no usable Wi-Fi settings in %s\n", box.wifi_file);
    else if (!load_identity())
        fprintf(stderr, "[cp] can't keep our identity in %s\n", box.dir);
    else if (!cp_chip_open(&box.chip))
        fprintf(stderr, "[cp] the Apple chip doesn't answer\n");
    else if (cp_bluetooth_open(&box.bluetooth, phone_connected, NULL)) {
        box.auth = cp_chip_auth(&box.chip);
        describe();
        listener = cp_listen(&box.iface, PORT);
        mdns = cp_mdns_socket(&box.iface);
        if (listener >= 0 && mdns >= 0 && cp_ui_open(&box.ui, box.socket, ui_command) && cp_bluetooth_offer(&box.bluetooth)) {
            printf("[cp] ready: CarPlay is offered over Bluetooth and Wi-Fi\n");
            code = run(listener, mdns);
        }
    }
    if (box.have_phone) iap2_conn_close(&box.phone);
    for (int i = 0; i < MAX_CONTROLS; i++) close_control(&box.controls[i]);
    mark();
    cp_ui_close(&box.ui);
    cp_bluetooth_close(&box.bluetooth);
    if (listener >= 0) close(listener);
    if (mdns >= 0) close(mdns);
    return code;
}

/* --- The self-test: everything that can be checked without an iPhone --- */

static bool report(const char *what, bool ok) {
    printf("  %-52s %s\n", what, ok ? "ok" : "FAILED");
    return ok;
}

static bool check_chip(void) {
    uint8_t digest[20];
    cp_buf certificate = {0}, signature = {0};
    if (!report("the Apple chip answers", cp_chip_open(&box.chip))) return false;
    box.auth = cp_chip_auth(&box.chip);
    cp_random(digest, sizeof(digest));
    printf("  its protocol is version %d\n", box.chip.major);
    bool ok = report("it gives its certificate", box.auth.certificate(box.auth.ctx, &certificate));
    uint64_t start = cp_now();
    ok = report("it signs", box.auth.sign(box.auth.ctx, digest, sizeof(digest), &signature)) && ok;
    printf("  that took %u ms: certificate %zu bytes, signature %zu bytes\n", (unsigned)(cp_now() - start), certificate.len,
           signature.len);
    ok = ok && report("the signature belongs to the certificate",
                      cp_chip_verify(&certificate, digest, sizeof(digest), &signature));
    cp_buf_free(&certificate);
    cp_buf_free(&signature);
    return ok;
}

static bool wait_readable(int fd) {
    struct pollfd p = {fd, POLLIN, 0};
    return poll(&p, 1, 1000) == 1;
}

/* Asks the network for CarPlay services, answers, and looks for that answer. */
static bool check_announcement(void) {
    int us = cp_mdns_socket(&box.iface), asker = cp_mdns_socket(&box.iface);
    cp_buf question = {0};
    bool found = false;
    cp_mdns_question(&question);
    if (us >= 0 && asker >= 0 && cp_mdns_send(asker, &box.iface, &question, NULL) && wait_readable(us)) {
        cp_mdns_serve(&box.mdns, us, &box.iface);
        while (!found && wait_readable(asker)) {
            uint8_t data[1500];
            ssize_t n = recv(asker, data, sizeof(data), 0);
            found = n == (ssize_t)box.mdns.records.len && memcmp(data, box.mdns.records.data, (size_t)n) == 0;
        }
    }
    if (us >= 0) close(us);
    if (asker >= 0) close(asker);
    cp_buf_free(&question);
    return found;
}

/* Connects to ourselves, and asks what a phone asks first. */
static bool check_connection(void) {
    static const char ask[] = "GET /info RTSP/1.0\r\nCSeq: 1\r\n\r\n";
    struct sockaddr_in6 to = {.sin6_family = AF_INET6, .sin6_port = htons(PORT), .sin6_addr = box.iface.address, .sin6_scope_id = box.iface.index};
    int listener = cp_listen(&box.iface, PORT), fd = socket(AF_INET6, SOCK_STREAM | SOCK_CLOEXEC, 0);
    cp_buf answer = {0};
    bool ok = false;
    if (listener >= 0 && fd >= 0 && connect(fd, (struct sockaddr *)&to, sizeof(to)) == 0 &&
        send(fd, ask, sizeof(ask) - 1, MSG_NOSIGNAL) == sizeof(ask) - 1 && wait_readable(listener)) {
        accept_control(listener);
        if (box.controls[0].fd && wait_readable(box.controls[0].fd)) {
            run_control(&box.controls[0]);
            ok = wait_readable(fd) && cp_receive(fd, &answer) > 0 && answer.len > 15 &&
                 memcmp(answer.data, "RTSP/1.0 200 OK", 15) == 0;
        }
    }
    close_control(&box.controls[0]);
    if (listener >= 0) close(listener);
    if (fd >= 0) close(fd);
    cp_buf_free(&answer);
    return ok;
}

static int check(void) {
    printf("CarPlay self-test\n");
    bool ok = check_chip();
    ok = report("our identity is kept", load_identity()) && ok;
    bool bluetooth = report("Bluetooth answers", cp_bluetooth_open(&box.bluetooth, phone_connected, NULL));
    ok = ok && bluetooth;
    if (bluetooth) {
        /* For a moment only. A phone that connects now is turned away when we leave. */
        ok = report("BlueZ takes our CarPlay services", cp_bluetooth_offer(&box.bluetooth)) && ok;
        ok = report("the adapter shows them to phones", cp_bluetooth_offered(&box.bluetooth)) && ok;
    }
    ok = report("the access point's settings can be read", cp_wifi_read(&box.wifi, box.wifi_file)) && ok;
    int was = cp_ipv6_switch(box.iface_name, true);
    bool network = report("Wi-Fi gets an IPv6 address", was >= 0 && find_network());
    ok = ok && network;
    if (network) {
        describe();
        ok = report("CarPlay is found on the network", check_announcement()) && ok;
        ok = report("a connection over IPv6 gets an answer", check_connection()) && ok;
    }
    cp_bluetooth_close(&box.bluetooth);
    if (was == 0) cp_ipv6_switch(box.iface_name, false); /* leave it as it was */
    printf("carplay-check: %s\n", ok ? "PASSED" : "FAILED");
    return !ok;
}

int main(int argc, char **argv) {
    bool self_test = false;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--check")) {
            self_test = true;
        } else if (!strcmp(argv[i], "--interface") && i + 1 < argc) {
            box.iface_name = argv[++i];
        } else if (!strcmp(argv[i], "--wifi") && i + 1 < argc) {
            box.wifi_file = argv[++i];
        } else if (!strcmp(argv[i], "--data") && i + 1 < argc) {
            box.dir = argv[++i];
        } else if (!strcmp(argv[i], "--socket") && i + 1 < argc) {
            box.socket = argv[++i];
        } else if (!strcmp(argv[i], "--mark") && i + 1 < argc) {
            box.mark = argv[++i];
        } else {
            fprintf(stderr, "Use: carplay-sidecar [--check] [--interface wlan0] [--wifi HOSTAPD_SETTINGS] [--data FOLDER] [--socket PATH] [--mark PATH]\n"
                            "  --check  a self-test that needs no phone, then stop\n");
            return 2;
        }
    }
    struct sigaction s = {.sa_handler = stop};
    sigaction(SIGINT, &s, NULL);
    sigaction(SIGTERM, &s, NULL);
    signal(SIGPIPE, SIG_IGN);
    setvbuf(stdout, NULL, _IOLBF, 0);
    box.chip.fd = -1;
    int code = self_test ? check() : serve();
    cp_chip_close(&box.chip);
    cp_mdns_free(&box.mdns);
    return code;
}
