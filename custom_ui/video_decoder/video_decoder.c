/* video-decoder: decodes H.264 with the box's video hardware and shows it on /dev/fb4.
 *
 * It takes plain H.264 from its standard input and knows nothing about Android Auto, see
 * video_protocol.h. It is a separate program so that a closed decoder library, if there is one, is
 * never loaded into the Android Auto program, which contains other people's GPL code. See decoder.h
 * for what does the decoding. */
#include "decoder.h"
#include "video_protocol.h"

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

#define ARK_IO_INIT_FB_DISPLAY 0x403c4f27
#define ARK_IO_SET_FB_ADDR     0x40104f2a
#define ARK_IO_GET_FB_ADDR     0x80104f36
#define ARKFB_WAITFORVSYNC     0x4f26
#define ARKFB_SHOW_WINDOW_REAL 0x4f2b
#define ARKFB_HIDE_WINDOW_REAL 0x4f2c

struct ark_disp_update_window {
    uint32_t win_x;
    uint32_t win_y;
    uint32_t win_width;
    uint32_t win_height;
    uint32_t width;
    uint32_t height;
    uint32_t format;
    uint32_t rgb_order;
    uint32_t yuyv_order;
    uint32_t out_x;
    uint32_t out_y;
    uint32_t out_width;
    uint32_t out_height;
    uint32_t interlace_out;
    uint32_t show_tv;
};

struct ark_disp_addr {
    uint32_t y;
    uint32_t cb_cr;
    uint32_t reserved0;
    uint32_t reserved1;
};

static struct {
    int fb;
    bool visible;          /* what the player wants */
    bool configured;
    bool shown;            /* a picture went to the screen since it was last cleared */
    struct picture format; /* the layer is set up for this size */
} screen = {.fb = -1, .visible = true};

static void configure_layer(const struct picture *pic) {
    struct ark_disp_update_window win;
    memset(&win, 0, sizeof(win));
    win.win_x = pic->left;
    win.win_y = pic->top;
    win.win_width = pic->width;
    win.win_height = pic->height;
    win.width = pic->stride;
    win.height = pic->lines;
    win.format = 0x11; /* YUV420 semi-planar */
    win.out_width = pic->width;
    win.out_height = pic->height;

    ioctl(screen.fb, ARK_IO_INIT_FB_DISPLAY, &win);
    screen.format = *pic;
    screen.configured = true;
    printf("[VIDEO] fb4 configured (%ux%u)\n", pic->width, pic->height);
}

void show_picture(const struct picture *pic) {
    const struct picture *f = &screen.format;
    if (screen.fb < 0) return;
    bool configure = !screen.configured || pic->width != f->width || pic->height != f->height ||
        pic->stride != f->stride || pic->lines != f->lines || pic->left != f->left ||
        pic->top != f->top;
    if (configure) configure_layer(pic);

    /* Also while hidden: showing the layer again must not bring back an old picture, whose memory
     * may be in use for a new one. */
    struct ark_disp_addr addr = {.y = pic->y, .cb_cr = pic->cbcr};
    ioctl(screen.fb, ARK_IO_SET_FB_ADDR, &addr);
    if (configure && screen.visible) {
        /* The address counts from the next refresh. Before that, the layer would show old memory. */
        wait_for_screen();
        ioctl(screen.fb, ARKFB_SHOW_WINDOW_REAL, 0);
    }
    screen.shown = screen.visible;
}

uint32_t address_on_screen(void) {
    struct ark_disp_addr addr = {0};
    if (screen.fb < 0 || ioctl(screen.fb, ARK_IO_GET_FB_ADDR, &addr) < 0) return 0;
    return addr.y;
}

void wait_for_screen(void) {
    if (screen.fb >= 0) ioctl(screen.fb, ARKFB_WAITFORVSYNC, 0);
}

void clear_screen(void) {
    if (screen.fb < 0) return;
    ioctl(screen.fb, ARKFB_HIDE_WINDOW_REAL, 0);
    wait_for_screen();
    screen.configured = false;
}

static void set_visible(bool visible) {
    screen.visible = visible;
    /* Without a picture there is nothing to show yet: show_picture() will do it. */
    if (screen.fb >= 0 && (screen.configured || !visible))
        ioctl(screen.fb, visible ? ARKFB_SHOW_WINDOW_REAL : ARKFB_HIDE_WINDOW_REAL, 0);
}

static uint8_t decode(size_t len) {
    screen.shown = false;
    if (!decoder_decode(len)) return VIDEO_FAILED;
    return screen.shown ? VIDEO_SHOWN : VIDEO_OK;
}

static bool read_all(void *buf, size_t len) {
    uint8_t *p = buf;
    while (len > 0) {
        ssize_t n = read(STDIN_FILENO, p, len);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return false; /* closed by the player */
        p += n;
        len -= (size_t)n;
    }
    return true;
}

static bool reply(uint8_t result) {
    ssize_t n;
    do n = write(STDIN_FILENO, &result, 1); while (n < 0 && errno == EINTR);
    return n == 1;
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    signal(SIGPIPE, SIG_IGN);

    screen.fb = open("/dev/fb4", O_RDWR);
    /* An earlier video-decoder that crashed may have left its last picture on. */
    clear_screen();
    bool ok = decoder_open(screen.fb);
    if (ok) printf("[VIDEO] H.264 hardware decoder ready\n");
    if (!reply(ok ? VIDEO_OK : VIDEO_FAILED)) ok = false;

    struct video_msg msg;
    while (ok && read_all(&msg, sizeof(msg))) {
        if (msg.type == VIDEO_MSG_H264 && msg.size > 0 && msg.size <= VIDEO_MAX_CHUNK) {
            ok = read_all(decoder_buffer(), msg.size) && reply(decode(msg.size)) &&
                 decoder_usable();
        } else if ((msg.type == VIDEO_MSG_SHOW || msg.type == VIDEO_MSG_HIDE) && msg.size == 0) {
            set_visible(msg.type == VIDEO_MSG_SHOW);
        } else {
            fprintf(stderr, "[VIDEO] bad message: type %u, %u bytes\n", msg.type, msg.size);
            ok = false;
        }
    }

    /* Take the picture off the screen before its memory is given back. */
    clear_screen();
    decoder_close();
    if (screen.fb >= 0) close(screen.fb);
    return ok ? 0 : 1;
}
