/* Prints what ../h264.c makes of an H.264 file, for compare.py. Runs on a PC. */
#include "../h264.h"

#include <stdio.h>
#include <stdlib.h>

static struct h264 h;
static struct h264_controls c;
static uint64_t ts[4096];

static void end(int frame) {
    printf("PIC fn=%u idr=%d ref=%d lsb=%u marking=%u poc=%d,%d dpb=", h.slice.frame_num,
           h.slice.idr, h.slice.nal_ref_idc != 0, h.slice.poc_lsb, h.slice.marking_bits,
           h.top_poc, h.bottom_poc);
    for (int i = 0; i < 16; i++)
        if (c.decode.dpb[i].flags) printf("%u ", c.decode.dpb[i].frame_num);
    h264_end_picture(&h, frame);
    printf("after=");
    for (unsigned i = 0; i < h.ref_count; i++)
        printf("%s%d:%d ", h.refs[i].long_term ? "L" : "",
               h.refs[i].long_term ? h.refs[i].long_term_frame_idx : h.refs[i].frame_num,
               h.refs[i].top_poc < h.refs[i].bottom_poc ? h.refs[i].top_poc
                                                         : h.refs[i].bottom_poc);
    puts("");
}

int main(int argc, char **argv) {
    FILE *f = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!f) return 1;
    fseek(f, 0, SEEK_END);
    size_t len = (size_t)ftell(f), pos = 0, n;
    rewind(f);
    uint8_t *d = malloc(len + 1);
    if (fread(d, 1, len, f) != len) return 1;
    fclose(f);

    h264_init(&h);
    bool open = false;
    int frame = 0;
    long at;
    while ((at = h264_next_nal(d, len, &pos, &n)) >= 0) {
        int type = d[at] & 0x1f;
        if (open && type != H264_NAL_SLICE && type != H264_NAL_IDR && type != 12) {
            end(frame++ % 4096);
            open = false;
        }
        if (type == H264_NAL_SPS) {
            printf("SPS %d\n", h264_read_sps(&h, d + at, n));
        } else if (type == H264_NAL_PPS) {
            printf("PPS %d\n", h264_read_pps(&h, d + at, n));
        } else if (type == H264_NAL_SLICE || type == H264_NAL_IDR) {
            struct h264_slice s;
            if (!h264_read_slice(&h, d + at, n, &s)) {
                puts("BAD SLICE");
                continue;
            }
            if (open && !h264_same_picture(&h.slice, &s)) {
                end(frame++ % 4096);
                open = false;
            }
            if (!open) h264_start_picture(&h, &s, ts, &c);
            open = true;
        }
    }
    if (open) end(frame);
    free(d);
    return 0;
}
