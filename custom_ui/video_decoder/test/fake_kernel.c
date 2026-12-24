/* Stands in for the kernel's video and screen drivers, to run ../decode_v4l2.c on a PC.
 *
 * Linked with -Wl,--wrap for open, close, ioctl, poll, mmap and munmap. Nothing is decoded; it
 * checks what would spoil the picture: a buffer reused while it's on the screen or still needed,
 * wrong references, a call out of order, memory freed while it's shown.
 * The screen takes a new address only when it refreshes, which happens at random moments.
 * FAKE_BROKEN=n marks every nth picture as broken, FAKE_HANG=n makes the decoder hang at the nth. */
#include <errno.h>
#include <poll.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
#include <linux/media.h>
#include <linux/videodev2.h>

enum { FB = 1000, VIDEO, MEDIA, REQUEST, BUF = 1100 };
#define BASE 0x01000000u
#define STEP 0x00200000u

int __real_open(const char *p, int f, ...);
int __real_close(int fd);
int __real_ioctl(int fd, unsigned long c, void *a);
int __real_poll(struct pollfd *p, nfds_t n, int t);
void *__real_mmap(void *a, size_t l, int p, int f, int fd, off_t o);

static struct { bool allocated, queued, done, error; uint64_t ts; int frame_num; } frames[32];
static unsigned count, pictures, shown_pictures;
static struct v4l2_pix_format_mplane in_fmt, out_fmt;
static struct v4l2_ctrl_h264_sps sps;
static struct v4l2_ctrl_h264_decode_params par;
static bool have_params, in_queued, in_done, streaming[2], visible, req_done;
static uint64_t in_ts;
static unsigned in_used;
static int queued = -1, on_screen = -1; /* the next picture, and the one being shown */
static uint8_t *in_mem;

static void refresh(void) {
    if (queued >= 0) on_screen = queued;
    queued = -1;
}
static int export_fd = -1;

static void bad(const char *what, long v) {
    fprintf(stderr, "FAKE KERNEL: %s (%ld) at picture %u\n", what, v, pictures);
    abort();
}
#define CHECK(c, v) do { if (!(c)) bad(#c, (long)(v)); } while (0)
static int err(int e) { errno = e; return -1; }

int __wrap_open(const char *p, int f, ...) {
    if (!strcmp(p, "/dev/fb4")) return FB;
    if (!strcmp(p, "/dev/video1")) return VIDEO;
    if (!strcmp(p, "/dev/media0")) return MEDIA;
    if (!strncmp(p, "/dev/", 5)) return err(ENOENT);
    return __real_open(p, f, 0600);
}

int __wrap_close(int fd) {
    if (fd >= BUF) { CHECK(fd == export_fd, fd); export_fd = -1; return 0; }
    if (fd == VIDEO) CHECK(!visible, 0);
    return fd >= FB ? 0 : __real_close(fd);
}

void *__wrap_mmap(void *a, size_t l, int p, int f, int fd, off_t o) {
    if (fd != VIDEO) return __real_mmap(a, l, p, f, fd, o);
    return in_mem = calloc(1, l);
}
int __wrap_munmap(void *a, size_t l) { (void)l; CHECK(a == in_mem, 0); free(a); in_mem = NULL; return 0; }

int __wrap_poll(struct pollfd *p, nfds_t n, int t) {
    if (p->fd != REQUEST) return __real_poll(p, n, t);
    CHECK(p->events == POLLPRI && req_done, 0);
    p->revents = POLLPRI;
    const char *hang = getenv("FAKE_HANG");
    if (hang && pictures == (unsigned)atoi(hang)) usleep(2000000);
    return 1;
}

static void run(void) {
    CHECK(have_params && in_queued && streaming[0] && streaming[1], 0);
    int cur = -1;
    for (unsigned i = 0; i < count; i++) if (frames[i].queued) { CHECK(cur < 0, i); cur = (int)i; }
    CHECK(cur >= 0, 0);
    if (rand() % 3 == 0) refresh();
    CHECK(!visible || (cur != queued && cur != on_screen), cur);
    CHECK(in_used > 4 && !memcmp(in_mem, "\0\0\1", 3), in_used);
    int type = in_mem[3] & 31;
    CHECK(!!(par.flags & V4L2_H264_DECODE_PARAM_FLAG_IDR_PIC) == (type == 5), type);
    unsigned refs = 0;
    for (int i = 0; i < 16; i++) {
        const struct v4l2_h264_dpb_entry *e = &par.dpb[i];
        if (!e->flags) continue;
        refs++;
        int hit = -1;
        for (unsigned j = 0; j < count; j++) if (frames[j].done && frames[j].ts == e->reference_ts) hit = (int)j;
        CHECK(hit >= 0, e->reference_ts);  /* else it was overwritten */
        CHECK(hit != cur, hit);
    }
    unsigned max = sps.max_num_ref_frames ? sps.max_num_ref_frames : 1; /* 0: one is kept anyway */
    CHECK(refs <= max && !(type == 5 && refs), refs);
    const char *every = getenv("FAKE_BROKEN");
    frames[cur].queued = false;
    frames[cur].done = true;
    frames[cur].ts = in_ts;
    frames[cur].error = every && pictures % (unsigned)atoi(every) == (unsigned)atoi(every) - 1;
    in_queued = false; in_done = true; req_done = true; have_params = false;
    pictures++;
}

static int video(unsigned long cmd, void *arg) {
    if (cmd == VIDIOC_QUERYCAP) { strcpy((char *)((struct v4l2_capability *)arg)->driver, "hantro-vpu"); return 0; }
    if (cmd == VIDIOC_ENUM_FMT) {
        struct v4l2_fmtdesc *f = arg;
        if (f->index) return err(EINVAL);
        f->pixelformat = V4L2_PIX_FMT_H264_SLICE;
        return 0;
    }
    if (cmd == VIDIOC_S_FMT || cmd == VIDIOC_G_FMT) {
        struct v4l2_format *f = arg;
        bool in = f->type == V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE;
        if (cmd == VIDIOC_S_FMT) {
            CHECK(!streaming[0] && !streaming[1] && !count, 0);
            if (in) {
                if (f->fmt.pix_mp.width > 1280) f->fmt.pix_mp.width = 1280;
                in_fmt = f->fmt.pix_mp;
                out_fmt = in_fmt;
                out_fmt.pixelformat = V4L2_PIX_FMT_NV12;
                out_fmt.plane_fmt[0].bytesperline = in_fmt.width;
                out_fmt.plane_fmt[0].sizeimage = in_fmt.width * in_fmt.height * 3 / 2;
            } else CHECK(f->fmt.pix_mp.width == out_fmt.width, 0);
        }
        f->fmt.pix_mp = in ? in_fmt : out_fmt;
        return 0;
    }
    if (cmd == VIDIOC_REQBUFS) {
        struct v4l2_requestbuffers *r = arg;
        if (r->type == V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE) { CHECK(!in_mem, 0); in_queued = in_done = false; return 0; }
        if (!r->count) CHECK(!visible, 0);
        memset(frames, 0, sizeof(frames));
        count = r->count;
        CHECK(count <= 32, count);
        queued = on_screen = -1;
        return 0;
    }
    if (cmd == VIDIOC_QUERYBUF) { ((struct v4l2_buffer *)arg)->m.planes[0].length = in_fmt.plane_fmt[0].sizeimage; return 0; }
    if (cmd == VIDIOC_EXPBUF) { CHECK(export_fd < 0, 0); return ((struct v4l2_exportbuffer *)arg)->fd = export_fd = BUF + (int)((struct v4l2_exportbuffer *)arg)->index, 0; }
    if (cmd == VIDIOC_STREAMON || cmd == VIDIOC_STREAMOFF) {
        streaming[*(int *)arg == V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE] = cmd == VIDIOC_STREAMON;
        return 0;
    }
    if (cmd == VIDIOC_S_EXT_CTRLS) {
        struct v4l2_ext_controls *c = arg;
        if (c->which == V4L2_CTRL_WHICH_REQUEST_VAL) CHECK(c->request_fd == REQUEST && c->count == 4, c->count);
        for (unsigned i = 0; i < c->count; i++) {
            if (c->controls[i].id == V4L2_CID_STATELESS_H264_SPS) memcpy(&sps, c->controls[i].ptr, sizeof(sps));
            if (c->controls[i].id == V4L2_CID_STATELESS_H264_DECODE_PARAMS) {
                CHECK(c->controls[i].size == sizeof(par), c->controls[i].size);
                memcpy(&par, c->controls[i].ptr, sizeof(par));
                have_params = true;
            }
        }
        CHECK((sps.pic_width_in_mbs_minus1 + 1u) * 16 == in_fmt.width, 0);
        return 0;
    }
    if (cmd == VIDIOC_QBUF || cmd == VIDIOC_DQBUF) {
        struct v4l2_buffer *b = arg;
        bool q = cmd == VIDIOC_QBUF;
        if (b->type == V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE) {
            if (q) {
                CHECK(!in_queued && !in_done && (b->flags & V4L2_BUF_FLAG_REQUEST_FD), 0);
                in_queued = true;
                in_used = b->m.planes[0].bytesused;
                in_ts = (uint64_t)b->timestamp.tv_sec * 1000000000 + (uint64_t)b->timestamp.tv_usec * 1000;
            } else { CHECK(in_done, 0); in_done = false; }
            return 0;
        }
        if (q) {
            CHECK(b->index < count && !frames[b->index].queued, b->index);
            frames[b->index].queued = true;
            frames[b->index].done = false;
            return 0;
        }
        for (unsigned i = 0; i < count; i++)
            if (frames[i].done && frames[i].ts == in_ts) {
                b->index = i;
                if (frames[i].error) b->flags |= V4L2_BUF_FLAG_ERROR;
                return 0;
            }
        bad("nothing to dequeue", 0);
    }
    bad("unknown video ioctl", (long)cmd);
    return -1;
}

static int fb(unsigned long cmd, void *arg) {
    if (cmd == _IOWR('O', 64, uint32_t[3])) {
        uint32_t *b = arg;
        CHECK((int)b[0] == export_fd, b[0]);
        b[1] = BASE + (b[0] - BUF) * STEP;
        b[2] = out_fmt.plane_fmt[0].sizeimage;
    } else if (cmd == 0x4f2b) {
        CHECK(on_screen >= 0, 0); /* else it shows old memory */
        visible = true;
    } else if (cmd == 0x4f2c) visible = false;
    else if (cmd == 0x40104f2a) {
        uint32_t *a = arg;
        int i = (int)((a[0] - BASE) / STEP);
        CHECK(a[0] == BASE + (uint32_t)i * STEP && a[1] == a[0] + out_fmt.width * out_fmt.height, a[0]);
        CHECK(i >= 0 && i < (int)count && frames[i].done && frames[i].ts == in_ts && !frames[i].error, i);
        queued = i;
        shown_pictures++;
    } else if (cmd == 0x80104f36) {
        *(uint32_t *)arg = on_screen >= 0 ? BASE + (uint32_t)on_screen * STEP : 0;
    } else if (cmd == 0x4f26) refresh();
    else CHECK(cmd == 0x403c4f27, cmd);
    return 0;
}

int __wrap_ioctl(int fd, unsigned long cmd, ...) {
    va_list ap;
    va_start(ap, cmd);
    void *arg = va_arg(ap, void *);
    va_end(ap);
    if (fd == VIDEO) return video(cmd, arg);
    if (fd == FB) return fb(cmd, arg);
    if (fd == MEDIA) {
        if (cmd == MEDIA_IOC_DEVICE_INFO) strcpy(((struct media_device_info *)arg)->driver, "hantro-vpu");
        else *(int *)arg = REQUEST;
        return 0;
    }
    if (fd == REQUEST) {
        if (cmd == MEDIA_REQUEST_IOC_QUEUE) run();
        else { CHECK(req_done && !in_done, 0); req_done = false; }
        return 0;
    }
    return __real_ioctl(fd, cmd, arg);
}

__attribute__((destructor)) static void report(void) {
    fprintf(stderr, "FAKE KERNEL: %u pictures decoded, %u shown\n", pictures, shown_pictures);
}
