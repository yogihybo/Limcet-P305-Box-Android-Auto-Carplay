/* Reads H.264 headers and keeps track of reference pictures.
 *
 * The Hantro driver in the Linux kernel is "stateless": it decodes one picture at a time and
 * must be told everything about it, in the structures of <linux/v4l2-controls.h>. This fills them
 * in. It has nothing to do with devices, so it can be tested on any computer.
 *
 * Section and table numbers are those of the H.264 standard. Limits: whole frames only (no
 * interlaced video), 8 bits, 4:2:0. */
#ifndef H264_H
#define H264_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <linux/videodev2.h>

#define H264_MAX_SPS  32
#define H264_MAX_PPS  256
#define H264_MAX_REFS V4L2_H264_NUM_DPB_ENTRIES
#define H264_NO_FRAME (-1)

/* A picture that later ones may refer to. */
struct h264_ref {
    int frame;               /* the caller's number for the buffer with the picture */
    bool long_term;
    int frame_num;
    int frame_num_wrap;
    int long_term_frame_idx;
    int32_t top_poc, bottom_poc;
};

struct h264_sps {
    bool valid;
    struct v4l2_ctrl_h264_sps ctrl;
    struct v4l2_ctrl_h264_scaling_matrix scaling;
    bool scaling_present;
    /* the visible part, in pixels */
    uint32_t crop_left, crop_top, width, height;
};

struct h264_pps {
    bool valid;
    struct v4l2_ctrl_h264_pps ctrl;
    struct v4l2_ctrl_h264_scaling_matrix scaling; /* what it sends, before falling back to the SPS */
    uint16_t scaling_sent;   /* bit per list */
    uint16_t scaling_default;
    bool scaling_present;
};

struct h264_mmco {
    uint8_t op;
    uint32_t a, b;
};

struct h264_slice {
    uint32_t first_mb;
    uint32_t type;           /* 0 P, 1 B, 2 I, 3 SP, 4 SI */
    const struct h264_sps *sps;
    const struct h264_pps *pps;
    uint8_t nal_ref_idc;
    bool idr;
    uint32_t frame_num;
    uint32_t idr_pic_id;
    uint32_t poc_lsb;
    int32_t delta_poc_bottom;
    int32_t delta_poc[2];
    uint32_t poc_bits;       /* size of the picture order count fields */
    bool no_output_of_prior_pics;
    bool long_term_reference;
    bool adaptive_marking;
    struct h264_mmco mmco[66];
    unsigned int mmco_count;
    uint32_t marking_bits;   /* size of dec_ref_pic_marking() */
};

struct h264 {
    struct h264_sps sps[H264_MAX_SPS];
    struct h264_pps pps[H264_MAX_PPS];

    struct h264_ref refs[H264_MAX_REFS];
    unsigned int ref_count;

    /* from the picture before (8.2.1) */
    int32_t prev_poc_msb, prev_poc_lsb;
    uint32_t prev_frame_num, prev_ref_frame_num;
    int32_t prev_frame_num_offset;
    bool prev_had_mmco5;

    /* the current picture */
    struct h264_slice slice;
    int32_t top_poc, bottom_poc;
    int32_t poc_msb, frame_num_offset;
};

/* Everything the kernel wants to know about a picture. */
struct h264_controls {
    struct v4l2_ctrl_h264_sps sps;
    struct v4l2_ctrl_h264_pps pps;
    struct v4l2_ctrl_h264_scaling_matrix scaling;
    struct v4l2_ctrl_h264_decode_params decode;
};

enum {
    H264_NAL_SLICE = 1,
    H264_NAL_IDR   = 5,
    H264_NAL_SPS   = 7,
    H264_NAL_PPS   = 8,
};

void h264_init(struct h264 *h);

/* Finds the next NAL unit in data[*pos..len). Returns its first byte's position, after the start
 * code, and sets *nal_len and *pos; returns -1 if there is none. */
long h264_next_nal(const uint8_t *data, size_t len, size_t *pos, size_t *nal_len);

bool h264_read_sps(struct h264 *h, const uint8_t *nal, size_t len);
bool h264_read_pps(struct h264 *h, const uint8_t *nal, size_t len);
bool h264_read_slice(const struct h264 *h, const uint8_t *nal, size_t len, struct h264_slice *s);

/* True if b belongs to the same picture as a (7.4.1.2.4). */
bool h264_same_picture(const struct h264_slice *a, const struct h264_slice *b);

/* Starts a picture. timestamps[frame] is what the kernel knows each buffer by. */
void h264_start_picture(struct h264 *h, const struct h264_slice *first, const uint64_t *timestamps,
                        struct h264_controls *out);

/* Ends it: `frame` is the buffer it was decoded into. Afterwards, h->refs lists what is still
 * needed. */
void h264_end_picture(struct h264 *h, int frame);

/* True if the buffer is still needed as a reference. */
bool h264_is_ref(const struct h264 *h, int frame);

#endif
