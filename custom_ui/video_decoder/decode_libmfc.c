/* Decoding with libmfc.so, see decoder.h. */
#include "decoder.h"
#include "video_protocol.h"

#include <dlfcn.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>

#define MEMALLOC_IOCXGETBUFFER  0xc0046b01
#define MEMALLOC_IOCXFREEBUFFER 0x40046b02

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

static struct {
    void *lib;
    void *inst;
    int (*init)(void **dec_inst, uint32_t arg1, uint32_t arg2, uint32_t arg3);
    int (*decode)(void *dec_inst, const H264DecInput *input, H264DecOutput *output);
    int (*next_picture)(void *dec_inst, H264DecPicture *picture, uint32_t end_of_stream);
    void (*release)(void *dec_inst);

    int memalloc_fd;
    uint32_t bus_addr;
    uint8_t *buf;
    uint32_t pic_id;
} dec = {.memalloc_fd = -1};

bool decoder_open(int fb) {
    (void)fb;
    dec.lib = dlopen("/usr/lib/libmfc.so", RTLD_NOW);
    if (!dec.lib) {
        fprintf(stderr, "[VIDEO] dlopen(/usr/lib/libmfc.so) failed: %s\n", dlerror());
        return false;
    }

    dec.init = dlsym(dec.lib, "H264DecInit");
    dec.decode = dlsym(dec.lib, "H264DecDecode");
    dec.next_picture = dlsym(dec.lib, "H264DecNextPicture");
    dec.release = dlsym(dec.lib, "H264DecRelease");
    if (!dec.init || !dec.decode || !dec.next_picture || !dec.release) {
        fprintf(stderr, "[VIDEO] dlsym failed for Hantro functions\n");
        return false;
    }

    /* Match original tested H264DecInit arguments (all zeros) to avoid dark overlay */
    int ret = dec.init(&dec.inst, 0, 0, 0);
    if (ret != 0) {
        fprintf(stderr, "[VIDEO] H264DecInit failed with %d\n", ret);
        return false;
    }

    /* Open memalloc with O_SYNC for cache coherency */
    dec.memalloc_fd = open("/tmp/dev/memalloc", O_RDWR | O_SYNC);
    if (dec.memalloc_fd < 0) dec.memalloc_fd = open("/dev/memalloc", O_RDWR | O_SYNC);
    if (dec.memalloc_fd < 0) {
        fprintf(stderr, "[VIDEO] open memalloc failed\n");
        return false;
    }

    MemallocParams params = {0, STREAM_BUF_SIZE};
    if (ioctl(dec.memalloc_fd, MEMALLOC_IOCXGETBUFFER, &params) != 0) {
        fprintf(stderr, "[VIDEO] ioctl MEMALLOC_IOCXGETBUFFER failed\n");
        return false;
    }
    dec.bus_addr = params.busAddress;

    void *p = mmap(NULL, STREAM_BUF_SIZE, PROT_READ | PROT_WRITE, MAP_SHARED, dec.memalloc_fd,
                   (off_t)params.busAddress);
    if (p == MAP_FAILED) {
        fprintf(stderr, "[VIDEO] mmap stream buffer failed\n");
        return false;
    }
    dec.buf = p;
    return true;
}

void decoder_close(void) {
    if (dec.buf) munmap(dec.buf, STREAM_BUF_SIZE);
    if (dec.memalloc_fd >= 0) {
        if (dec.bus_addr) {
            MemallocParams params = {dec.bus_addr, STREAM_BUF_SIZE};
            ioctl(dec.memalloc_fd, MEMALLOC_IOCXFREEBUFFER, &params);
        }
        close(dec.memalloc_fd);
    }
    if (dec.inst) dec.release(dec.inst);
    if (dec.lib) dlclose(dec.lib);
}

bool decoder_usable(void) { return true; }

uint8_t *decoder_buffer(void) { return dec.buf; }

bool decoder_decode(size_t len) {
    msync(dec.buf, len, MS_SYNC);

    H264DecInput in;
    H264DecOutput out;
    memset(&in, 0, sizeof(in));
    memset(&out, 0, sizeof(out));
    in.pStream = (uint32_t)(uintptr_t)dec.buf;
    in.streamBusAddress = dec.bus_addr;
    in.dataLen = (uint32_t)len;
    in.picId = ++dec.pic_id;

    int ret = dec.decode(dec.inst, &in, &out);
    while (ret >= 0 && out.dataLeft > 0) {
        in.pStream = out.pStrmCurrPos;
        in.streamBusAddress = out.strmCurrBusAddress;
        in.dataLen = out.dataLeft;
        ret = dec.decode(dec.inst, &in, &out);
    }
    if (ret < 0) return false;

    H264DecPicture pic;
    memset(&pic, 0, sizeof(pic));
    while (dec.next_picture(dec.inst, &pic, 0) == 2 /* kH264DecPicRdy */) {
        if (pic.outputFormat != 0) continue;
        struct picture p = {
            .y = pic.outputPictureBusAddress,
            .cbcr = pic.outputPictureBusAddress + pic.picWidth * pic.picHeight,
            .stride = (pic.picWidth + 15) & ~15u,
            .lines = (pic.picHeight + 15) & ~15u,
            .width = pic.picWidth,
            .height = pic.picHeight,
        };
        show_picture(&p);
    }
    return true;
}
