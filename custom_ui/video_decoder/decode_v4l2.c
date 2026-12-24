/* Decoding with the open Hantro driver of the Linux kernel, see decoder.h.
 *
 * The driver is "stateless": for each picture it gets the H.264 data, the headers in digested form
 * (h264.c) and the buffer to decode into, all tied together by a request. See the kernel's
 * Documentation/userspace-api/media/v4l/dev-stateless-decoder.rst.
 *
 * Pictures are shown in the order they arrive. That's right for what phones send for Android Auto,
 * Baseline profile; streams with B pictures would need sorting. */
#include "decoder.h"
#include "h264.h"
#include "video_protocol.h"

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>
#include <linux/media.h>

#define DRIVER_NAME "hantro-vpu"

/* The screen driver's ARKFB_GET_DMABUF_ADDR */
struct ark_fb_dmabuf {
    int32_t fd;
    uint32_t addr;
    uint32_t size;
};
#define ARKFB_GET_DMABUF_ADDR _IOWR('O', 64, struct ark_fb_dmabuf)

#define TIMEOUT_MS 2500 /* the driver gives up and resets the hardware after 2000 */
#define ON_SCREEN  2  /* pictures the screen may still be reading */
/* One for the picture being decoded, and one for the picture the screen still shows when newer ones
 * came faster than it refreshes. */
#define EXTRA_FRAMES (ON_SCREEN + 2)
#define MAX_FRAMES (H264_MAX_REFS + EXTRA_FRAMES)
#define SLOW_MS    1500 /* only a decoder that hangs takes this long */
#define MAX_BROKEN 30   /* pictures with errors in a row */
#define IN  V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE  /* V4L2's "output" is our input */
#define OUT V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE

static struct {
    int fb;
    int video, media, request;

    bool streaming;
    uint8_t *in;
    size_t in_size;
    unsigned int frame_count;
    uint32_t addr[MAX_FRAMES];
    uint64_t timestamp[MAX_FRAMES];  /* in ns; what the driver knows each picture by */
    int on_screen[ON_SCREEN];        /* newest first */
    uint64_t next_timestamp;

    /* what the buffers were made for */
    uint32_t mb_width, mb_height, max_refs;
    uint32_t stride, lines;

    bool have_idr;
    bool warned;
    bool lost;               /* see decoder_usable() */
    int broken;              /* pictures with errors since the last good one */

    /* With VIDEO_DECODER_CRC set, print each picture's checksum, for video-check. */
    bool crc;
    uint8_t *pixels[MAX_FRAMES];
    size_t pixels_size[MAX_FRAMES];
} dec = {.fb = -1, .video = -1, .media = -1, .request = -1};

static struct h264 h264;
static uint8_t chunk[VIDEO_MAX_CHUNK];

static int xioctl(int fd, unsigned long cmd, void *arg) {
    int r;
    do r = ioctl(fd, cmd, arg); while (r < 0 && errno == EINTR);
    return r;
}

static bool fail(const char *what) {
    fprintf(stderr, "[VIDEO] %s: %s\n", what, strerror(errno));
    return false;
}

/* --- Devices --- */

static int find_video(void) {
    char path[32];
    for (int i = 0; i < 16; i++) {
        snprintf(path, sizeof(path), "/dev/video%d", i);
        int fd = open(path, O_RDWR | O_CLOEXEC);
        if (fd < 0) continue;
        struct v4l2_capability cap;
        memset(&cap, 0, sizeof(cap));
        if (xioctl(fd, VIDIOC_QUERYCAP, &cap) == 0 &&
            !strcmp((const char *)cap.driver, DRIVER_NAME)) {
            struct v4l2_fmtdesc f;
            memset(&f, 0, sizeof(f));
            for (f.type = IN; xioctl(fd, VIDIOC_ENUM_FMT, &f) == 0; f.index++)
                if (f.pixelformat == V4L2_PIX_FMT_H264_SLICE) return fd;
        }
        close(fd);
    }
    return -1;
}

static int find_media(void) {
    char path[32];
    for (int i = 0; i < 16; i++) {
        snprintf(path, sizeof(path), "/dev/media%d", i);
        int fd = open(path, O_RDWR | O_CLOEXEC);
        if (fd < 0) continue;
        struct media_device_info info;
        memset(&info, 0, sizeof(info));
        if (xioctl(fd, MEDIA_IOC_DEVICE_INFO, &info) == 0 && !strcmp(info.driver, DRIVER_NAME))
            return fd;
        close(fd);
    }
    return -1;
}

bool decoder_open(int fb) {
    dec.fb = fb;
    dec.crc = getenv("VIDEO_DECODER_CRC") != NULL;
    h264_init(&h264);
    if ((dec.video = find_video()) < 0) return fail("no Hantro video decoder found");
    if ((dec.media = find_media()) < 0) return fail("no media device for the decoder found");
    if (xioctl(dec.media, MEDIA_IOC_REQUEST_ALLOC, &dec.request) < 0) {
        dec.request = -1;
        return fail("can't get a request");
    }
    return true;
}

uint8_t *decoder_buffer(void) { return chunk; }

/* --- Buffers --- */

static bool request_buffers(uint32_t type, unsigned int count, unsigned int *got) {
    struct v4l2_requestbuffers r;
    memset(&r, 0, sizeof(r));
    r.count = count;
    r.type = type;
    r.memory = V4L2_MEMORY_MMAP;
    if (xioctl(dec.video, VIDIOC_REQBUFS, &r) < 0) return false;
    if (got) *got = r.count;
    return true;
}

static void stop_streaming(void) {
    int type = IN;
    xioctl(dec.video, VIDIOC_STREAMOFF, &type);
    type = OUT;
    xioctl(dec.video, VIDIOC_STREAMOFF, &type);
    if (dec.in) munmap(dec.in, dec.in_size);
    dec.in = NULL;
    for (int i = 0; i < MAX_FRAMES; i++) {
        if (dec.pixels[i]) munmap(dec.pixels[i], dec.pixels_size[i]);
        dec.pixels[i] = NULL;
    }
    request_buffers(IN, 0, NULL);
    request_buffers(OUT, 0, NULL);
    dec.streaming = false;
}

/* The address the screen controller needs. */
static bool frame_address(unsigned int i, uint32_t need, uint32_t *addr) {
    struct v4l2_exportbuffer e;
    memset(&e, 0, sizeof(e));
    e.type = OUT;
    e.index = i;
    e.flags = O_RDONLY | O_CLOEXEC;
    if (xioctl(dec.video, VIDIOC_EXPBUF, &e) < 0) return fail("VIDIOC_EXPBUF");

    struct ark_fb_dmabuf b = {.fd = e.fd};
    int r = xioctl(dec.fb, ARKFB_GET_DMABUF_ADDR, &b);
    int err = errno;
    close(e.fd);
    errno = err;
    if (r < 0) return fail("can't get a picture's address");
    /* An older screen driver ignores the command and reports success. */
    if (!b.addr || b.size < need) {
        fprintf(stderr, "[VIDEO] the screen driver gave no address for a picture\n");
        return false;
    }
    *addr = b.addr;
    return true;
}

/* For checksums only: makes a picture readable for this program. */
static bool map_frame(unsigned int i) {
    struct v4l2_plane plane;
    struct v4l2_buffer b;
    memset(&plane, 0, sizeof(plane));
    memset(&b, 0, sizeof(b));
    b.type = OUT;
    b.memory = V4L2_MEMORY_MMAP;
    b.index = i;
    b.m.planes = &plane;
    b.length = 1;
    if (xioctl(dec.video, VIDIOC_QUERYBUF, &b) < 0) return fail("VIDIOC_QUERYBUF");
    void *p = mmap(NULL, plane.length, PROT_READ, MAP_SHARED, dec.video, plane.m.mem_offset);
    if (p == MAP_FAILED) return fail("mmap");
    dec.pixels[i] = p;
    dec.pixels_size[i] = plane.length;
    return true;
}

static uint32_t crc32_add(uint32_t crc, const uint8_t *d, size_t len) {
    static uint32_t table[256];
    if (!table[1]) {
        for (uint32_t i = 0; i < 256; i++) {
            uint32_t v = i;
            for (int j = 0; j < 8; j++) v = v & 1 ? v >> 1 ^ 0xedb88320u : v >> 1;
            table[i] = v;
        }
    }
    while (len--) crc = table[(crc ^ *d++) & 0xff] ^ crc >> 8;
    return crc;
}

/* The visible part: brightness, then colour. The same as zlib's crc32() of an NV12 file. */
static void print_crc(int frame, const struct h264_sps *sps) {
    const uint8_t *p = dec.pixels[frame];
    uint32_t crc = 0xffffffff;
    for (uint32_t y = 0; y < sps->height; y++)
        crc = crc32_add(crc, p + (sps->crop_top + y) * dec.stride + sps->crop_left, sps->width);
    p += dec.stride * dec.lines;
    for (uint32_t y = 0; y < sps->height / 2; y++)
        crc = crc32_add(crc, p + (sps->crop_top / 2 + y) * dec.stride + sps->crop_left, sps->width);
    printf("[CRC] %08x\n", crc ^ 0xffffffff);
}

static bool set_control(uint32_t id, void *data, uint32_t size) {
    struct v4l2_ext_control c = {.id = id, .size = size, .ptr = data};
    struct v4l2_ext_controls cs = {.which = V4L2_CTRL_WHICH_CUR_VAL, .count = 1, .controls = &c};
    return xioctl(dec.video, VIDIOC_S_EXT_CTRLS, &cs) == 0;
}

static bool start_streaming(const struct h264_sps *sps) {
    uint32_t mb_width = sps->ctrl.pic_width_in_mbs_minus1 + 1u;
    uint32_t mb_height = sps->ctrl.pic_height_in_map_units_minus1 + 1u;

    if (dec.streaming) {
        clear_screen();
        stop_streaming();
    }

    struct v4l2_format f;
    memset(&f, 0, sizeof(f));
    f.type = IN;
    f.fmt.pix_mp.pixelformat = V4L2_PIX_FMT_H264_SLICE;
    f.fmt.pix_mp.width = mb_width * 16;
    f.fmt.pix_mp.height = mb_height * 16;
    f.fmt.pix_mp.num_planes = 1;
    f.fmt.pix_mp.plane_fmt[0].sizeimage = VIDEO_MAX_CHUNK;
    if (xioctl(dec.video, VIDIOC_S_FMT, &f) < 0) return fail("can't set the H.264 format");
    if (f.fmt.pix_mp.width != mb_width * 16 || f.fmt.pix_mp.height != mb_height * 16) {
        fprintf(stderr, "[VIDEO] the decoder can't do %ux%u\n", mb_width * 16, mb_height * 16);
        return false;
    }

    struct v4l2_ctrl_h264_sps ctrl = sps->ctrl;
    if (!set_control(V4L2_CID_STATELESS_H264_SPS, &ctrl, sizeof(ctrl)))
        return fail("the decoder doesn't accept this kind of video");

    memset(&f, 0, sizeof(f));
    f.type = OUT;
    if (xioctl(dec.video, VIDIOC_G_FMT, &f) < 0) return fail("VIDIOC_G_FMT");
    f.fmt.pix_mp.pixelformat = V4L2_PIX_FMT_NV12;
    if (xioctl(dec.video, VIDIOC_S_FMT, &f) < 0) return fail("can't set the picture format");
    const struct v4l2_pix_format_mplane *pix = &f.fmt.pix_mp;
    if (pix->pixelformat != V4L2_PIX_FMT_NV12 || pix->num_planes != 1 ||
        pix->width < mb_width * 16 || pix->height < mb_height * 16) {
        fprintf(stderr, "[VIDEO] unexpected picture format\n");
        return false;
    }
    dec.stride = pix->plane_fmt[0].bytesperline;
    dec.lines = pix->height;

    uint32_t refs = sps->ctrl.max_num_ref_frames ? sps->ctrl.max_num_ref_frames : 1;
    unsigned int want = refs + EXTRA_FRAMES, got;
    dec.streaming = true; /* from here on there is something to undo */
    if (!request_buffers(IN, 1, NULL)) return fail("no memory for H.264 data");
    if (!request_buffers(OUT, want, &got) || got < want) return fail("no memory for pictures");
    dec.frame_count = got < MAX_FRAMES ? got : MAX_FRAMES;

    struct v4l2_plane plane;
    struct v4l2_buffer b;
    memset(&plane, 0, sizeof(plane));
    memset(&b, 0, sizeof(b));
    b.type = IN;
    b.memory = V4L2_MEMORY_MMAP;
    b.m.planes = &plane;
    b.length = 1;
    if (xioctl(dec.video, VIDIOC_QUERYBUF, &b) < 0) return fail("VIDIOC_QUERYBUF");
    void *p = mmap(NULL, plane.length, PROT_READ | PROT_WRITE, MAP_SHARED, dec.video,
                   plane.m.mem_offset);
    if (p == MAP_FAILED) return fail("mmap");
    dec.in = p;
    dec.in_size = plane.length;

    for (unsigned int i = 0; i < dec.frame_count; i++) {
        dec.addr[i] = 0;
        dec.timestamp[i] = 0;
        if (dec.fb >= 0 && !frame_address(i, dec.stride * dec.lines * 3 / 2, &dec.addr[i]))
            return false;
        if (dec.crc && !map_frame(i)) return false;
    }
    for (int i = 0; i < ON_SCREEN; i++) dec.on_screen[i] = H264_NO_FRAME;

    int type = IN;
    if (xioctl(dec.video, VIDIOC_STREAMON, &type) < 0) return fail("VIDIOC_STREAMON");
    type = OUT;
    if (xioctl(dec.video, VIDIOC_STREAMON, &type) < 0) return fail("VIDIOC_STREAMON");

    dec.mb_width = mb_width;
    dec.mb_height = mb_height;
    dec.max_refs = refs;
    printf("[VIDEO] open Hantro driver, %ux%u, %u pictures\n", sps->width, sps->height,
           dec.frame_count);
    return true;
}

void decoder_close(void) {
    if (dec.streaming) stop_streaming();
    if (dec.request >= 0) close(dec.request);
    if (dec.media >= 0) close(dec.media);
    if (dec.video >= 0) close(dec.video);
}

/* --- Pictures --- */

static int find_free_frame(void) {
    uint32_t shown = address_on_screen();
    for (unsigned int i = 0; i < dec.frame_count; i++) {
        bool busy = h264_is_ref(&h264, (int)i) || (shown && dec.addr[i] == shown);
        for (int j = 0; j < ON_SCREEN; j++) busy |= dec.on_screen[j] == (int)i;
        if (!busy) return (int)i;
    }
    return H264_NO_FRAME;
}

static int free_frame(void) {
    int frame = find_free_frame();
    if (frame != H264_NO_FRAME) return frame;
    wait_for_screen();
    return find_free_frame();
}

static bool set_picture_controls(struct h264_controls *c) {
    struct v4l2_ext_control list[] = {
        {.id = V4L2_CID_STATELESS_H264_SPS, .size = sizeof(c->sps), .ptr = &c->sps},
        {.id = V4L2_CID_STATELESS_H264_PPS, .size = sizeof(c->pps), .ptr = &c->pps},
        {.id = V4L2_CID_STATELESS_H264_SCALING_MATRIX, .size = sizeof(c->scaling),
         .ptr = &c->scaling},
        {.id = V4L2_CID_STATELESS_H264_DECODE_PARAMS, .size = sizeof(c->decode),
         .ptr = &c->decode},
    };
    struct v4l2_ext_controls cs = {
        .which = V4L2_CTRL_WHICH_REQUEST_VAL,
        .count = sizeof(list) / sizeof(list[0]),
        .request_fd = dec.request,
        .controls = list,
    };
    return xioctl(dec.video, VIDIOC_S_EXT_CTRLS, &cs) == 0;
}

static void init_buffer(struct v4l2_buffer *b, struct v4l2_plane *plane, uint32_t type,
                        uint32_t index) {
    memset(b, 0, sizeof(*b));
    memset(plane, 0, sizeof(*plane));
    b->type = type;
    b->memory = V4L2_MEMORY_MMAP;
    b->index = index;
    b->m.planes = plane;
    b->length = 1;
}

/* Decodes dec.in[0..size) into a frame. *broken: the picture has errors, but decoding can go on.
 * False means that the driver's state is unknown. */
static bool run_request(struct h264_controls *c, size_t size, int frame, bool *broken) {
    struct v4l2_buffer b;
    struct v4l2_plane plane;
    uint64_t us = ++dec.next_timestamp;

    if (!set_picture_controls(c)) return fail("the decoder refused a picture's headers");

    init_buffer(&b, &plane, IN, 0);
    plane.bytesused = (uint32_t)size;
    b.flags = V4L2_BUF_FLAG_REQUEST_FD;
    b.request_fd = dec.request;
    b.timestamp.tv_sec = (long)(us / 1000000);
    b.timestamp.tv_usec = (long)(us % 1000000);
    if (xioctl(dec.video, VIDIOC_QBUF, &b) < 0) return fail("can't queue H.264 data");

    init_buffer(&b, &plane, OUT, (uint32_t)frame);
    if (xioctl(dec.video, VIDIOC_QBUF, &b) < 0) return fail("can't queue a picture");
    if (xioctl(dec.request, MEDIA_REQUEST_IOC_QUEUE, NULL) < 0) return fail("can't start decoding");

    struct pollfd p = {.fd = dec.request, .events = POLLPRI};
    struct timespec start, end;
    clock_gettime(CLOCK_MONOTONIC, &start);
    int r;
    do r = poll(&p, 1, TIMEOUT_MS); while (r < 0 && errno == EINTR);
    if (r <= 0) {
        fprintf(stderr, "[VIDEO] the decoder doesn't answer\n");
        return false;
    }

    clock_gettime(CLOCK_MONOTONIC, &end);
    if ((end.tv_sec - start.tv_sec) * 1000 + (end.tv_nsec - start.tv_nsec) / 1000000 > SLOW_MS) {
        fprintf(stderr, "[VIDEO] the decoder hung\n"); /* the driver reset it */
        return false;
    }

    init_buffer(&b, &plane, IN, 0);
    if (xioctl(dec.video, VIDIOC_DQBUF, &b) < 0) return fail("can't get the data buffer back");
    init_buffer(&b, &plane, OUT, 0);
    if (xioctl(dec.video, VIDIOC_DQBUF, &b) < 0) return fail("can't get the picture");
    *broken = b.flags & V4L2_BUF_FLAG_ERROR;
    if (xioctl(dec.request, MEDIA_REQUEST_IOC_REINIT, NULL) < 0) return fail("can't reuse request");

    dec.timestamp[frame] = us * 1000;
    return true;
}

/* Decodes one picture: slices of `first`, already copied to dec.in. */
static bool decode_picture(const struct h264_slice *first, size_t size) {
    static struct h264_controls c;
    const struct h264_sps *sps = first->sps;
    h264_start_picture(&h264, first, dec.timestamp, &c);

    int frame = free_frame();
    if (frame == H264_NO_FRAME) {
        fprintf(stderr, "[VIDEO] no free picture\n");
        return false;
    }
    bool broken = false;
    if (!run_request(&c, size, frame, &broken)) return false;
    h264_end_picture(&h264, frame);
    if (dec.crc) print_crc(frame, sps);
    if (broken) {
        fprintf(stderr, "[VIDEO] picture with errors\n");
        return ++dec.broken < MAX_BROKEN; /* keep showing the last good one */
    }
    dec.broken = 0;

    struct picture pic = {
        .y = dec.addr[frame],
        .cbcr = dec.addr[frame] + dec.stride * dec.lines,
        .stride = dec.stride,
        .lines = dec.lines,
        .left = sps->crop_left,
        .top = sps->crop_top,
        .width = sps->width,
        .height = sps->height,
    };
    show_picture(&pic);
    for (int i = ON_SCREEN - 1; i > 0; i--) dec.on_screen[i] = dec.on_screen[i - 1];
    dec.on_screen[0] = frame;
    return true;
}

static bool fits(const struct h264_sps *sps) {
    return dec.streaming && dec.mb_width == sps->ctrl.pic_width_in_mbs_minus1 + 1u &&
           dec.mb_height == sps->ctrl.pic_height_in_map_units_minus1 + 1u &&
           sps->ctrl.max_num_ref_frames <= dec.max_refs;
}

static void warn_once(const char *what) {
    if (!dec.warned) fprintf(stderr, "[VIDEO] %s\n", what);
    dec.warned = true;
}

static bool decode_chunk(size_t len) {
    struct h264_slice first, s;
    size_t pos = 0, nal_len, size = 0;
    bool open = false;
    long at;

    while ((at = h264_next_nal(chunk, len, &pos, &nal_len)) >= 0) {
        const uint8_t *nal = chunk + at;
        int type = nal[0] & 0x1f;
        bool slice = type == H264_NAL_SLICE || type == H264_NAL_IDR;

        if (open && type >= H264_NAL_SLICE && type <= 9 &&
            (type == H264_NAL_SPS || type == H264_NAL_PPS || type == 6 || type == 9)) {
            if (!decode_picture(&first, size)) return false;
            open = false;
        }
        if (type == H264_NAL_SPS) {
            if (!h264_read_sps(&h264, nal, nal_len)) warn_once("can't use this SPS");
        } else if (type == H264_NAL_PPS) {
            if (!h264_read_pps(&h264, nal, nal_len)) warn_once("can't use this PPS");
        }
        if (!slice) continue;

        if (!h264_read_slice(&h264, nal, nal_len, &s)) {
            warn_once("skipping a slice with a bad header");
            continue;
        }
        if (open && !h264_same_picture(&first, &s)) {
            if (!decode_picture(&first, size)) return false;
            open = false;
        }
        if (!open) {
            /* Without an IDR picture there is nothing to build on. */
            if (s.idr) dec.have_idr = true;
            if (!dec.have_idr) continue;
            if (!fits(s.sps)) {
                if (!s.idr) {
                    warn_once("the picture size changed in the middle");
                    dec.have_idr = false;
                    continue;
                }
                if (!start_streaming(s.sps)) return false;
            }
            first = s;
            size = 0;
            open = true;
        }
        if (size + 3 + nal_len > dec.in_size) {
            warn_once("a picture is too big");
            continue;
        }
        memcpy(dec.in + size, "\0\0\1", 3);
        memcpy(dec.in + size + 3, nal, nal_len);
        size += 3 + nal_len;
    }
    return !open || decode_picture(&first, size);
}

bool decoder_decode(size_t len) {
    /* After a failure the driver's buffers are in an unknown state. */
    if (!dec.lost) dec.lost = !decode_chunk(len);
    return !dec.lost;
}

bool decoder_usable(void) { return !dec.lost; }
