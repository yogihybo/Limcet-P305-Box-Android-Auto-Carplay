/* video-decoder: decodes H.264 with the box's video hardware and shows it on /dev/fb4.
 *
 * This is a separate program so that the closed library it needs, libmfc.so, is never loaded into
 * the Android Auto program, which contains other people's GPL code. It knows nothing about Android
 * Auto: it takes plain H.264 from its standard input. See video_protocol.h. */
#include "video_protocol.h"

#include <errno.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <dlfcn.h>

#define MEMALLOC_IOCXGETBUFFER  0xc0046b01
#define MEMALLOC_IOCXFREEBUFFER 0x40046b02
#define ARK_IO_INIT_FB_DISPLAY  0x403c4f27
#define ARK_IO_SET_FB_ADDR      0x40104f2a
#define ARK_DISPLAY_IOC_SHOW    0x8004a009
#define ARK_DISPLAY_IOC_HIDE    0x8004a00a

#define ARKFB_SHOW_WINDOW_REAL 0x4f2b
#define ARKFB_HIDE_WINDOW_REAL 0x4f2c

#define STREAM_BUF_SIZE VIDEO_MAX_CHUNK

typedef struct {
    uint32_t busAddress;
    uint32_t size;
} MemallocParams;

typedef struct {
    uint32_t pStream;
    uint32_t streamBusAddress;
    uint32_t dataLen;
    uint32_t picId;
} H264DecInput;

typedef struct {
    uint32_t pStrmCurrPos;
    uint32_t strmCurrBusAddress;
    uint32_t dataLeft;
    uint8_t  pad[64];
} H264DecOutput;

typedef struct {
    uint32_t picWidth;
    uint32_t picHeight;
    uint32_t cropLeftOffset;
    uint32_t cropOutWidth;
    uint32_t cropTopOffset;
    uint32_t cropOutHeight;
    const uint32_t *pOutputPicture;
    uint32_t outputPictureBusAddress;
    uint32_t picId;
    uint32_t picCodingType;
    uint32_t isIdrPicture;
    uint32_t nbrOfErrMBs;
    uint32_t interlaced;
    uint32_t fieldPicture;
    uint32_t topField;
    uint32_t viewId;
    uint32_t outputFormat; /* 0=raster scan, 1=8x4 tiled */
} H264DecPicture;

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

typedef struct {
    uint32_t width;
    uint32_t height;
    bool is_visible;
    bool is_configured;

    void *hantro_lib;
    void *hantro_dec;
    int (*h264_init)(void **dec_inst, uint32_t arg1, uint32_t arg2, uint32_t arg3);
    int (*h264_decode)(void *dec_inst, const H264DecInput *input, H264DecOutput *output);
    int (*h264_next_picture)(void *dec_inst, H264DecPicture *picture, uint32_t end_of_stream);
    void (*h264_release)(void *dec_inst);

    int memalloc_fd;
    uint32_t stream_bus_addr;
    uint8_t *stream_vir_addr;

    int fb4_fd;
    int ark_disp_fd;
    uint32_t pic_id;
} video_sink_t;

static bool video_open(video_sink_t *sink) {
    sink->hantro_lib = dlopen("/usr/lib/libmfc.so", RTLD_NOW);
    if (!sink->hantro_lib) {
        fprintf(stderr, "[VIDEO] dlopen(/usr/lib/libmfc.so) failed: %s\n", dlerror());
        return false;
    }

    sink->h264_init = dlsym(sink->hantro_lib, "H264DecInit");
    sink->h264_decode = dlsym(sink->hantro_lib, "H264DecDecode");
    sink->h264_next_picture = dlsym(sink->hantro_lib, "H264DecNextPicture");
    sink->h264_release = dlsym(sink->hantro_lib, "H264DecRelease");

    if (!sink->h264_init || !sink->h264_decode || !sink->h264_next_picture || !sink->h264_release) {
        fprintf(stderr, "[VIDEO] dlsym failed for Hantro functions\n");
        return false;
    }

    /* Match original tested H264DecInit arguments (all zeros) to avoid dark overlay */
    int ret = sink->h264_init(&sink->hantro_dec, 0, 0, 0);
    if (ret != 0) {
        fprintf(stderr, "[VIDEO] H264DecInit failed with %d\n", ret);
        return false;
    }

    /* Open memalloc with O_SYNC for cache coherency */
    sink->memalloc_fd = open("/tmp/dev/memalloc", O_RDWR | O_SYNC);
    if (sink->memalloc_fd < 0) {
        sink->memalloc_fd = open("/dev/memalloc", O_RDWR | O_SYNC);
    }
    if (sink->memalloc_fd < 0) {
        fprintf(stderr, "[VIDEO] open memalloc failed\n");
        return false;
    }

    MemallocParams params = {0, STREAM_BUF_SIZE};
    if (ioctl(sink->memalloc_fd, MEMALLOC_IOCXGETBUFFER, &params) != 0) {
        fprintf(stderr, "[VIDEO] ioctl MEMALLOC_IOCXGETBUFFER failed\n");
        return false;
    }

    sink->stream_bus_addr = params.busAddress;
    sink->stream_vir_addr = (uint8_t *)mmap(NULL, STREAM_BUF_SIZE, PROT_READ | PROT_WRITE,
                                            MAP_SHARED, sink->memalloc_fd, (off_t)params.busAddress);
    if (sink->stream_vir_addr == MAP_FAILED) {
        fprintf(stderr, "[VIDEO] mmap stream buffer failed\n");
        return false;
    }

    sink->fb4_fd = open("/dev/fb4", O_RDWR);
    sink->ark_disp_fd = open("/dev/ark_display", O_RDWR);

    printf("[VIDEO] Hantro H.264 hardware decoder initialized (800x480)\n");
    return true;
}

static void video_close(video_sink_t *sink) {
    /* Take the picture off the screen before its memory is given back. */
    if (sink->fb4_fd >= 0) ioctl(sink->fb4_fd, ARKFB_HIDE_WINDOW_REAL, 0);

    if (sink->stream_vir_addr && sink->stream_vir_addr != MAP_FAILED) {
        munmap(sink->stream_vir_addr, STREAM_BUF_SIZE);
        sink->stream_vir_addr = NULL;
    }
    if (sink->memalloc_fd >= 0) {
        if (sink->stream_bus_addr) {
            MemallocParams params = {sink->stream_bus_addr, STREAM_BUF_SIZE};
            ioctl(sink->memalloc_fd, MEMALLOC_IOCXFREEBUFFER, &params);
        }
        close(sink->memalloc_fd);
        sink->memalloc_fd = -1;
    }

    if (sink->hantro_dec && sink->h264_release) {
        sink->h264_release(sink->hantro_dec);
        sink->hantro_dec = NULL;
    }
    if (sink->hantro_lib) {
        dlclose(sink->hantro_lib);
        sink->hantro_lib = NULL;
    }
    if (sink->fb4_fd >= 0) {
        close(sink->fb4_fd);
        sink->fb4_fd = -1;
    }
    if (sink->ark_disp_fd >= 0) {
        close(sink->ark_disp_fd);
        sink->ark_disp_fd = -1;
    }
}

static void configure_video_layer(video_sink_t *sink, uint32_t width, uint32_t height) {
    if (sink->fb4_fd < 0 || sink->is_configured) return;

    struct ark_disp_update_window win;
    memset(&win, 0, sizeof(win));
    win.win_x = 0;
    win.win_y = 0;
    win.win_width = width;
    win.win_height = height;
    win.width = (width + 15) & ~15;
    win.height = (height + 15) & ~15;
    win.format = 0x11; /* YUV420 semi-planar */
    win.rgb_order = 0;
    win.yuyv_order = 0;
    win.out_x = 0;
    win.out_y = 0;
    win.out_width = width;
    win.out_height = height;
    win.interlace_out = 0;
    win.show_tv = 0;

    ioctl(sink->fb4_fd, ARK_IO_INIT_FB_DISPLAY, &win);
    ioctl(sink->fb4_fd, ARKFB_SHOW_WINDOW_REAL, 0);
    sink->is_configured = true;
    printf("[VIDEO] fb4 configured and shown (%ux%u)\n", width, height);
}

/* Decodes the first `len` bytes of the stream buffer. */
static uint8_t video_decode(video_sink_t *sink, size_t len) {
    msync(sink->stream_vir_addr, len, MS_SYNC);

    H264DecInput in;
    H264DecOutput out;
    memset(&in, 0, sizeof(in));
    memset(&out, 0, sizeof(out));

    in.pStream = (uint32_t)sink->stream_vir_addr;
    in.streamBusAddress = sink->stream_bus_addr;
    in.dataLen = (uint32_t)len;
    in.picId = ++sink->pic_id;

    int ret = sink->h264_decode(sink->hantro_dec, &in, &out);
    while (ret >= 0 && out.dataLeft > 0) {
        in.pStream = out.pStrmCurrPos;
        in.streamBusAddress = out.strmCurrBusAddress;
        in.dataLen = out.dataLeft;
        ret = sink->h264_decode(sink->hantro_dec, &in, &out);
    }

    if (ret < 0) return VIDEO_FAILED;

    H264DecPicture pic;
    memset(&pic, 0, sizeof(pic));
    uint8_t result = VIDEO_OK;

    while (sink->h264_next_picture(sink->hantro_dec, &pic, 0) == 2 /* kH264DecPicRdy */) {
        if (!sink->is_configured || pic.picWidth != sink->width || pic.picHeight != sink->height) {
            configure_video_layer(sink, pic.picWidth, pic.picHeight);
            sink->width = pic.picWidth;
            sink->height = pic.picHeight;
        }

        if (sink->fb4_fd >= 0 && sink->is_visible && pic.outputFormat == 0) {
            struct ark_disp_addr addr;
            addr.y = pic.outputPictureBusAddress;
            addr.cb_cr = pic.outputPictureBusAddress + (pic.picWidth * pic.picHeight);
            addr.reserved0 = 0;
            addr.reserved1 = 0;
            ioctl(sink->fb4_fd, ARK_IO_SET_FB_ADDR, &addr);
            result = VIDEO_SHOWN;
        }
    }

    return result;
}

static void video_set_visible(video_sink_t *sink, bool visible) {
    sink->is_visible = visible;
    if (sink->fb4_fd >= 0) {
        ioctl(sink->fb4_fd, visible ? ARKFB_SHOW_WINDOW_REAL : ARKFB_HIDE_WINDOW_REAL, 0);
    }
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

    video_sink_t sink = {
        .width = 800, .height = 480, .is_visible = true,
        .memalloc_fd = -1, .fb4_fd = -1, .ark_disp_fd = -1,
    };

    bool ok = video_open(&sink);
    if (!reply(ok ? VIDEO_OK : VIDEO_FAILED)) ok = false;

    struct video_msg msg;
    while (ok && read_all(&msg, sizeof(msg))) {
        if (msg.type == VIDEO_MSG_H264 && msg.size > 0 && msg.size <= STREAM_BUF_SIZE) {
            ok = read_all(sink.stream_vir_addr, msg.size) && reply(video_decode(&sink, msg.size));
        } else if ((msg.type == VIDEO_MSG_SHOW || msg.type == VIDEO_MSG_HIDE) && msg.size == 0) {
            video_set_visible(&sink, msg.type == VIDEO_MSG_SHOW);
        } else {
            fprintf(stderr, "[VIDEO] bad message: type %u, %u bytes\n", msg.type, msg.size);
            ok = false;
        }
    }

    video_close(&sink);
    return ok ? 0 : 1;
}
