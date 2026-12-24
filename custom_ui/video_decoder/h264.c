/* See h264.h. */
#include "h264.h"

#include <stdlib.h>
#include <string.h>

/* --- Bits --- */

struct bits {
    const uint8_t *data;
    size_t size;      /* in bits, without the trailing ones */
    size_t pos;
    bool overrun;
};

#define RBSP_MAX 4096

/* Copies a NAL unit's contents without the bytes that prevent false start codes (7.4.1). Headers
 * are short, so the rest of a big slice isn't needed. */
static size_t to_rbsp(const uint8_t *nal, size_t len, uint8_t *out) {
    size_t n = 0;
    int zeros = 0;
    for (size_t i = 1; i < len && n < RBSP_MAX; i++) {
        if (zeros >= 2 && nal[i] == 3) {
            zeros = 0;
            continue;
        }
        zeros = nal[i] == 0 ? zeros + 1 : 0;
        out[n++] = nal[i];
    }
    return n;
}

static uint32_t get_bits(struct bits *b, unsigned int n) {
    uint32_t v = 0;
    while (n--) {
        v <<= 1;
        if (b->pos < b->size) v |= (b->data[b->pos >> 3] >> (7 - (b->pos & 7))) & 1;
        else b->overrun = true;
        b->pos++;
    }
    return v;
}

static bool get_flag(struct bits *b) { return get_bits(b, 1); }

static uint32_t get_ue(struct bits *b) {
    unsigned int zeros = 0;
    while (!get_bits(b, 1)) {
        if (++zeros > 31 || b->overrun) {
            b->overrun = true;
            return 0;
        }
    }
    return zeros ? (1u << zeros) - 1 + get_bits(b, zeros) : 0;
}

static int32_t get_se(struct bits *b) {
    uint32_t v = get_ue(b);
    return v & 1 ? (int32_t)(v / 2 + 1) : -(int32_t)(v / 2);
}

/* Is there more than the trailing bits (7.2)? */
static bool more_data(const struct bits *b) {
    size_t last = b->size;
    while (last > b->pos && !((b->data[(last - 1) >> 3] >> (7 - ((last - 1) & 7))) & 1)) last--;
    return last > b->pos + 1;
}

/* --- Finding NAL units --- */

static size_t find_start_code(const uint8_t *d, size_t len, size_t from) {
    for (size_t i = from; i + 3 <= len; i++)
        if (d[i] == 0 && d[i + 1] == 0 && d[i + 2] == 1) return i;
    return len;
}

long h264_next_nal(const uint8_t *data, size_t len, size_t *pos, size_t *nal_len) {
    size_t start = find_start_code(data, len, *pos);
    if (start + 3 >= len) return -1;
    start += 3;
    size_t end = find_start_code(data, len, start);
    *pos = end;
    while (end > start && data[end - 1] == 0) end--; /* zeros belong to the next start code */
    *nal_len = end - start;
    return (long)start;
}

/* --- Scaling lists --- */

static const uint8_t zigzag4[16] = {0, 1, 4, 8, 5, 2, 3, 6, 9, 12, 13, 10, 7, 11, 14, 15};
static const uint8_t zigzag8[64] = {
    0,  1,  8,  16, 9,  2,  3,  10, 17, 24, 32, 25, 18, 11, 4,  5,  12, 19, 26, 33, 40, 48,
    41, 34, 27, 20, 13, 6,  7,  14, 21, 28, 35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23,
    30, 37, 44, 51, 58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63};

/* tables 7-3 and 7-4, in zigzag order */
static const uint8_t default4[2][16] = {
    {6, 13, 13, 20, 20, 20, 28, 28, 28, 28, 32, 32, 32, 37, 37, 42},
    {10, 14, 14, 20, 20, 20, 24, 24, 24, 24, 27, 27, 27, 30, 30, 34}};
static const uint8_t default8[2][64] = {
    {6,  10, 10, 13, 11, 13, 16, 16, 16, 16, 18, 18, 18, 18, 18, 23, 23, 23, 23, 23, 23, 25,
     25, 25, 25, 25, 25, 25, 27, 27, 27, 27, 27, 27, 27, 27, 29, 29, 29, 29, 29, 29, 29, 31,
     31, 31, 31, 31, 31, 33, 33, 33, 33, 33, 36, 36, 36, 36, 38, 38, 38, 40, 40, 42},
    {9,  13, 13, 15, 13, 15, 17, 17, 17, 17, 19, 19, 19, 19, 19, 21, 21, 21, 21, 21, 21, 22,
     22, 22, 22, 22, 22, 22, 24, 24, 24, 24, 24, 24, 24, 24, 25, 25, 25, 25, 25, 25, 25, 27,
     27, 27, 27, 27, 27, 28, 28, 28, 28, 28, 30, 30, 30, 30, 32, 32, 32, 33, 33, 35}};

/* Lists 0-5 are 4x4, 6-11 are 8x8. */
static uint8_t *list_of(struct v4l2_ctrl_h264_scaling_matrix *m, int i) {
    return i < 6 ? m->scaling_list_4x4[i] : m->scaling_list_8x8[i - 6];
}

static void set_default(struct v4l2_ctrl_h264_scaling_matrix *m, int i) {
    uint8_t *out = list_of(m, i);
    if (i < 6) {
        for (int j = 0; j < 16; j++) out[zigzag4[j]] = default4[i / 3][j];
    } else {
        for (int j = 0; j < 64; j++) out[zigzag8[j]] = default8[i & 1][j];
    }
}

static void read_lists(struct bits *b, int count, struct v4l2_ctrl_h264_scaling_matrix *m,
                       uint16_t *sent, uint16_t *use_default) {
    *sent = *use_default = 0;
    for (int i = 0; i < count; i++) {
        if (!get_flag(b)) continue;
        *sent |= 1u << i;
        int size = i < 6 ? 16 : 64, last = 8, next = 8;
        const uint8_t *scan = i < 6 ? zigzag4 : zigzag8;
        uint8_t *out = list_of(m, i);
        for (int j = 0; j < size; j++) {
            if (next) {
                next = (last + get_se(b)) & 0xff;
                if (j == 0 && next == 0) {
                    *use_default |= 1u << i;
                    break;
                }
            }
            if (next) last = next;
            out[scan[j]] = (uint8_t)last;
        }
    }
}

/* Fills the lists that weren't sent (table 7-2). `base` is NULL for the default lists. */
static void complete_lists(struct v4l2_ctrl_h264_scaling_matrix *m, uint16_t sent,
                           uint16_t use_default, const struct v4l2_ctrl_h264_scaling_matrix *base) {
    for (int i = 0; i < 12; i++) {
        bool first = i == 0 || i == 3 || i == 6 || i == 7;
        size_t size = i < 6 ? 16 : 64;
        if (sent & (1u << i)) {
            if (use_default & (1u << i)) set_default(m, i);
        } else if (!first) {
            memcpy(list_of(m, i), list_of(m, i < 6 ? i - 1 : i - 2), size);
        } else if (base) {
            memcpy(list_of(m, i), list_of((struct v4l2_ctrl_h264_scaling_matrix *)base, i), size);
        } else {
            set_default(m, i);
        }
    }
}

/* --- Parameter sets --- */

void h264_init(struct h264 *h) { memset(h, 0, sizeof(*h)); }

static bool is_high_profile(uint8_t p) {
    return p == 100 || p == 110 || p == 122 || p == 244 || p == 44 || p == 83 || p == 86 ||
           p == 118 || p == 128 || p == 138 || p == 139 || p == 134 || p == 135;
}

bool h264_read_sps(struct h264 *h, const uint8_t *nal, size_t len) {
    uint8_t rbsp[RBSP_MAX];
    struct bits b = {.data = rbsp, .size = to_rbsp(nal, len, rbsp) * 8};
    struct h264_sps s;
    memset(&s, 0, sizeof(s));
    struct v4l2_ctrl_h264_sps *c = &s.ctrl;

    c->profile_idc = get_bits(&b, 8);
    /* The first flag is the highest bit there, the lowest one here. */
    for (int i = 0; i < 6; i++)
        if (get_flag(&b)) c->constraint_set_flags |= 1u << i;
    get_bits(&b, 2);
    c->level_idc = get_bits(&b, 8);
    uint32_t id = get_ue(&b);
    if (id >= H264_MAX_SPS) return false;
    c->seq_parameter_set_id = id;

    c->chroma_format_idc = 1;
    memset(&s.scaling, 16, sizeof(s.scaling));
    if (is_high_profile(c->profile_idc)) {
        c->chroma_format_idc = get_ue(&b);
        if (c->chroma_format_idc != 1) return false;
        c->bit_depth_luma_minus8 = get_ue(&b);
        c->bit_depth_chroma_minus8 = get_ue(&b);
        if (c->bit_depth_luma_minus8 || c->bit_depth_chroma_minus8) return false;
        if (get_flag(&b)) c->flags |= V4L2_H264_SPS_FLAG_QPPRIME_Y_ZERO_TRANSFORM_BYPASS;
        s.scaling_present = get_flag(&b);
        if (s.scaling_present) {
            uint16_t sent, use_default;
            read_lists(&b, 8, &s.scaling, &sent, &use_default);
            complete_lists(&s.scaling, sent, use_default, NULL);
        }
    }

    uint32_t v = get_ue(&b);
    if (v > 12) return false;
    c->log2_max_frame_num_minus4 = v;
    v = get_ue(&b);
    if (v > 2) return false;
    c->pic_order_cnt_type = v;
    if (v == 0) {
        v = get_ue(&b);
        if (v > 12) return false;
        c->log2_max_pic_order_cnt_lsb_minus4 = v;
    } else if (v == 1) {
        if (get_flag(&b)) c->flags |= V4L2_H264_SPS_FLAG_DELTA_PIC_ORDER_ALWAYS_ZERO;
        c->offset_for_non_ref_pic = get_se(&b);
        c->offset_for_top_to_bottom_field = get_se(&b);
        v = get_ue(&b);
        if (v > 255) return false;
        c->num_ref_frames_in_pic_order_cnt_cycle = v;
        for (uint32_t i = 0; i < v; i++) c->offset_for_ref_frame[i] = get_se(&b);
    }
    v = get_ue(&b);
    if (v > H264_MAX_REFS) return false;
    c->max_num_ref_frames = v;
    if (get_flag(&b)) c->flags |= V4L2_H264_SPS_FLAG_GAPS_IN_FRAME_NUM_VALUE_ALLOWED;

    uint32_t w = get_ue(&b), hgt = get_ue(&b);
    if (w >= 256 || hgt >= 256) return false;
    c->pic_width_in_mbs_minus1 = w;
    c->pic_height_in_map_units_minus1 = hgt;
    if (!get_flag(&b)) return false; /* interlaced */
    c->flags |= V4L2_H264_SPS_FLAG_FRAME_MBS_ONLY;
    if (get_flag(&b)) c->flags |= V4L2_H264_SPS_FLAG_DIRECT_8X8_INFERENCE;

    s.width = (w + 1) * 16;
    s.height = (hgt + 1) * 16;
    if (get_flag(&b)) {
        uint32_t left = get_ue(&b), right = get_ue(&b), top = get_ue(&b), bottom = get_ue(&b);
        if (left > 4096 || right > 4096 || top > 4096 || bottom > 4096 ||
            (left + right) * 2 >= s.width || (top + bottom) * 2 >= s.height)
            return false;
        s.crop_left = left * 2;
        s.crop_top = top * 2;
        s.width -= (left + right) * 2;
        s.height -= (top + bottom) * 2;
    }
    /* What follows (VUI) doesn't matter for decoding. */
    if (b.overrun) return false;

    s.valid = true;
    h->sps[id] = s;
    return true;
}

bool h264_read_pps(struct h264 *h, const uint8_t *nal, size_t len) {
    uint8_t rbsp[RBSP_MAX];
    struct bits b = {.data = rbsp, .size = to_rbsp(nal, len, rbsp) * 8};
    struct h264_pps p;
    memset(&p, 0, sizeof(p));
    struct v4l2_ctrl_h264_pps *c = &p.ctrl;

    uint32_t id = get_ue(&b), sps_id = get_ue(&b);
    if (id >= H264_MAX_PPS || sps_id >= H264_MAX_SPS) return false;
    c->pic_parameter_set_id = id;
    c->seq_parameter_set_id = sps_id;
    if (get_flag(&b)) c->flags |= V4L2_H264_PPS_FLAG_ENTROPY_CODING_MODE;
    if (get_flag(&b)) c->flags |= V4L2_H264_PPS_FLAG_BOTTOM_FIELD_PIC_ORDER_IN_FRAME_PRESENT;
    if (get_ue(&b) != 0) return false; /* slice groups: the hardware can't do them */
    uint32_t l0 = get_ue(&b), l1 = get_ue(&b);
    if (l0 > 31 || l1 > 31) return false;
    c->num_ref_idx_l0_default_active_minus1 = l0;
    c->num_ref_idx_l1_default_active_minus1 = l1;
    if (get_flag(&b)) c->flags |= V4L2_H264_PPS_FLAG_WEIGHTED_PRED;
    c->weighted_bipred_idc = get_bits(&b, 2);
    c->pic_init_qp_minus26 = get_se(&b);
    c->pic_init_qs_minus26 = get_se(&b);
    c->chroma_qp_index_offset = get_se(&b);
    c->second_chroma_qp_index_offset = c->chroma_qp_index_offset;
    if (get_flag(&b)) c->flags |= V4L2_H264_PPS_FLAG_DEBLOCKING_FILTER_CONTROL_PRESENT;
    if (get_flag(&b)) c->flags |= V4L2_H264_PPS_FLAG_CONSTRAINED_INTRA_PRED;
    if (get_flag(&b)) c->flags |= V4L2_H264_PPS_FLAG_REDUNDANT_PIC_CNT_PRESENT;
    if (b.overrun) return false;

    if (more_data(&b)) {
        bool t8x8 = get_flag(&b);
        if (t8x8) c->flags |= V4L2_H264_PPS_FLAG_TRANSFORM_8X8_MODE;
        p.scaling_present = get_flag(&b);
        if (p.scaling_present)
            read_lists(&b, 6 + (t8x8 ? 2 : 0), &p.scaling, &p.scaling_sent, &p.scaling_default);
        c->second_chroma_qp_index_offset = get_se(&b);
        if (b.overrun) return false;
    }

    p.valid = true;
    h->pps[id] = p;
    return true;
}

/* --- Slice header (7.3.3) --- */

static void skip_ref_list_modification(struct bits *b) {
    if (!get_flag(b)) return;
    uint32_t op;
    do {
        op = get_ue(b);
        if (op < 3) get_ue(b);
    } while (op != 3 && !b->overrun);
}

static void skip_pred_weights(struct bits *b, uint32_t type, const uint32_t *active) {
    get_ue(b);
    get_ue(b);
    for (int list = 0; list < (type == 1 ? 2 : 1); list++) {
        for (uint32_t i = 0; i < active[list] && !b->overrun; i++) {
            if (get_flag(b)) {
                get_se(b);
                get_se(b);
            }
            if (get_flag(b))
                for (int j = 0; j < 4; j++) get_se(b);
        }
    }
}

bool h264_read_slice(const struct h264 *h, const uint8_t *nal, size_t len, struct h264_slice *s) {
    uint8_t rbsp[RBSP_MAX];
    struct bits b = {.data = rbsp, .size = to_rbsp(nal, len, rbsp) * 8};
    memset(s, 0, sizeof(*s));
    if (len < 2) return false;

    s->nal_ref_idc = (nal[0] >> 5) & 3;
    s->idr = (nal[0] & 0x1f) == H264_NAL_IDR;
    s->first_mb = get_ue(&b);
    uint32_t type = get_ue(&b), pps_id = get_ue(&b);
    if (type > 9 || pps_id >= H264_MAX_PPS || !h->pps[pps_id].valid) return false;
    s->type = type % 5;
    s->pps = &h->pps[pps_id];
    s->sps = &h->sps[s->pps->ctrl.seq_parameter_set_id];
    if (!s->sps->valid) return false;
    const struct v4l2_ctrl_h264_sps *sps = &s->sps->ctrl;
    const struct v4l2_ctrl_h264_pps *pps = &s->pps->ctrl;

    s->frame_num = get_bits(&b, sps->log2_max_frame_num_minus4 + 4);
    if (s->idr) s->idr_pic_id = get_ue(&b);

    size_t start = b.pos;
    bool bottom_present = pps->flags & V4L2_H264_PPS_FLAG_BOTTOM_FIELD_PIC_ORDER_IN_FRAME_PRESENT;
    if (sps->pic_order_cnt_type == 0) {
        s->poc_lsb = get_bits(&b, sps->log2_max_pic_order_cnt_lsb_minus4 + 4);
        if (bottom_present) s->delta_poc_bottom = get_se(&b);
    } else if (sps->pic_order_cnt_type == 1 &&
               !(sps->flags & V4L2_H264_SPS_FLAG_DELTA_PIC_ORDER_ALWAYS_ZERO)) {
        s->delta_poc[0] = get_se(&b);
        if (bottom_present) s->delta_poc[1] = get_se(&b);
    }
    s->poc_bits = b.pos - start;

    if (pps->flags & V4L2_H264_PPS_FLAG_REDUNDANT_PIC_CNT_PRESENT)
        if (get_ue(&b) != 0) return false; /* a spare copy of a slice */

    bool is_b = s->type == 1, is_p = s->type == 0 || s->type == 3;
    if (is_b) get_flag(&b);
    uint32_t active[2] = {pps->num_ref_idx_l0_default_active_minus1 + 1u,
                          pps->num_ref_idx_l1_default_active_minus1 + 1u};
    if (is_b || is_p) {
        if (get_flag(&b)) {
            active[0] = get_ue(&b) + 1;
            if (is_b) active[1] = get_ue(&b) + 1;
        }
        if (active[0] > 32 || active[1] > 32) return false;
        skip_ref_list_modification(&b);
        if (is_b) skip_ref_list_modification(&b);
        if ((is_p && (pps->flags & V4L2_H264_PPS_FLAG_WEIGHTED_PRED)) ||
            (is_b && pps->weighted_bipred_idc == 1))
            skip_pred_weights(&b, s->type, active);
    }

    start = b.pos;
    if (s->nal_ref_idc) {
        if (s->idr) {
            s->no_output_of_prior_pics = get_flag(&b);
            s->long_term_reference = get_flag(&b);
        } else {
            s->adaptive_marking = get_flag(&b);
            while (s->adaptive_marking) {
                struct h264_mmco m = {.op = 0};
                uint32_t op = get_ue(&b);
                if (op == 0) break;
                if (op > 6 || b.overrun || s->mmco_count == sizeof(s->mmco) / sizeof(s->mmco[0]))
                    return false;
                m.op = op;
                if (op != 5) m.a = get_ue(&b);
                if (op == 3) m.b = get_ue(&b);
                s->mmco[s->mmco_count++] = m;
            }
        }
    }
    s->marking_bits = b.pos - start;
    return !b.overrun;
}

bool h264_same_picture(const struct h264_slice *a, const struct h264_slice *b) {
    /* Not in the standard, but catches a picture that follows a lost one. */
    if (b->first_mb == 0) return false;
    return a->pps == b->pps && a->frame_num == b->frame_num && a->idr == b->idr &&
           (a->nal_ref_idc == 0) == (b->nal_ref_idc == 0) && a->idr_pic_id == b->idr_pic_id &&
           a->poc_lsb == b->poc_lsb && a->delta_poc_bottom == b->delta_poc_bottom &&
           a->delta_poc[0] == b->delta_poc[0] && a->delta_poc[1] == b->delta_poc[1];
}

/* --- Picture order count (8.2.1) --- */

static void compute_poc(struct h264 *h, const struct h264_slice *s) {
    const struct v4l2_ctrl_h264_sps *sps = &s->sps->ctrl;
    int32_t max_frame_num = 1 << (sps->log2_max_frame_num_minus4 + 4);

    if (sps->pic_order_cnt_type == 0) {
        int32_t max_lsb = 1 << (sps->log2_max_pic_order_cnt_lsb_minus4 + 4);
        int32_t prev_msb = s->idr ? 0 : h->prev_poc_msb, prev_lsb = s->idr ? 0 : h->prev_poc_lsb;
        int32_t lsb = (int32_t)s->poc_lsb;
        h->poc_msb = prev_msb;
        if (lsb < prev_lsb && prev_lsb - lsb >= max_lsb / 2) h->poc_msb += max_lsb;
        else if (lsb > prev_lsb && lsb - prev_lsb > max_lsb / 2) h->poc_msb -= max_lsb;
        h->top_poc = h->poc_msb + lsb;
        h->bottom_poc = h->top_poc + s->delta_poc_bottom;
        return;
    }

    int32_t prev_offset = h->prev_had_mmco5 ? 0 : h->prev_frame_num_offset;
    if (s->idr) h->frame_num_offset = 0;
    else if (h->prev_frame_num > s->frame_num) h->frame_num_offset = prev_offset + max_frame_num;
    else h->frame_num_offset = prev_offset;

    int32_t abs_num = h->frame_num_offset + (int32_t)s->frame_num;
    if (sps->pic_order_cnt_type == 2) {
        int32_t poc = s->idr ? 0 : 2 * abs_num - (s->nal_ref_idc == 0);
        h->top_poc = h->bottom_poc = poc;
        return;
    }

    int32_t cycle_len = sps->num_ref_frames_in_pic_order_cnt_cycle, expected = 0;
    if (cycle_len == 0) abs_num = 0;
    if (s->nal_ref_idc == 0 && abs_num > 0) abs_num--;
    if (abs_num > 0) {
        int32_t cycle_sum = 0, in_cycle = (abs_num - 1) % cycle_len;
        for (int32_t i = 0; i < cycle_len; i++) cycle_sum += sps->offset_for_ref_frame[i];
        expected = (abs_num - 1) / cycle_len * cycle_sum;
        for (int32_t i = 0; i <= in_cycle; i++) expected += sps->offset_for_ref_frame[i];
    }
    if (s->nal_ref_idc == 0) expected += sps->offset_for_non_ref_pic;
    h->top_poc = expected + s->delta_poc[0];
    h->bottom_poc = h->top_poc + sps->offset_for_top_to_bottom_field + s->delta_poc[1];
}

/* --- Reference pictures (8.2.5) --- */

static void remove_ref(struct h264 *h, unsigned int i) {
    h->ref_count--;
    memmove(&h->refs[i], &h->refs[i + 1], (h->ref_count - i) * sizeof(h->refs[0]));
}

static void update_wraps(struct h264 *h, uint32_t frame_num, int32_t max_frame_num) {
    for (unsigned int i = 0; i < h->ref_count; i++) {
        struct h264_ref *r = &h->refs[i];
        r->frame_num_wrap = r->frame_num > (int)frame_num ? r->frame_num - max_frame_num
                                                          : r->frame_num;
    }
}

static unsigned int max_refs(const struct h264_sps *sps) {
    return sps->ctrl.max_num_ref_frames ? sps->ctrl.max_num_ref_frames : 1;
}

/* Makes room for one more by dropping the oldest (8.2.5.3). */
static void slide_window(struct h264 *h, const struct h264_sps *sps) {
    while (h->ref_count >= max_refs(sps)) {
        int oldest = -1;
        for (unsigned int i = 0; i < h->ref_count; i++)
            if (!h->refs[i].long_term &&
                (oldest < 0 || h->refs[i].frame_num_wrap < h->refs[oldest].frame_num_wrap))
                oldest = (int)i;
        /* Only long-term ones: the stream is broken. Drop one rather than overflow. */
        remove_ref(h, oldest < 0 ? 0 : (unsigned int)oldest);
    }
}

static struct h264_ref *newest_ref(struct h264 *h) {
    struct h264_ref *best = NULL;
    for (unsigned int i = 0; i < h->ref_count; i++) {
        struct h264_ref *r = &h->refs[i];
        if (!r->long_term && (!best || r->frame_num_wrap > best->frame_num_wrap)) best = r;
    }
    return best ? best : h->ref_count ? &h->refs[h->ref_count - 1] : NULL;
}

/* Frame numbers were skipped: put stand-ins in the list, as the standard asks (8.2.5.2). They
 * point to the last real picture, which is also the best guess if a picture was lost. */
static void fill_gap(struct h264 *h, const struct h264_slice *s) {
    int32_t max_frame_num = 1 << (s->sps->ctrl.log2_max_frame_num_minus4 + 4);
    uint32_t mask = (uint32_t)max_frame_num - 1;
    uint32_t missing = (s->frame_num - h->prev_ref_frame_num - 1) & mask;
    uint32_t num = (h->prev_ref_frame_num + 1) & mask;

    if (s->idr || s->frame_num == h->prev_ref_frame_num || missing == 0 || !h->ref_count) return;
    if (missing > max_refs(s->sps)) {
        num = (s->frame_num - max_refs(s->sps)) & mask; /* the older ones would be dropped again */
        missing = max_refs(s->sps);
    }
    for (; missing; missing--, num = (num + 1) & mask) {
        update_wraps(h, num, max_frame_num);
        struct h264_ref r = *newest_ref(h);
        r.long_term = false;
        r.frame_num = (int)num;
        r.frame_num_wrap = (int)num;
        slide_window(h, s->sps);
        h->refs[h->ref_count++] = r;
        if (h->prev_frame_num > num) h->prev_frame_num_offset += max_frame_num;
        h->prev_frame_num = num;
        h->prev_had_mmco5 = false;
    }
    h->prev_ref_frame_num = (s->frame_num - 1) & mask;
}

static void drop_long_term(struct h264 *h, int idx) {
    for (unsigned int i = 0; i < h->ref_count; i++)
        if (h->refs[i].long_term && h->refs[i].long_term_frame_idx == idx) {
            remove_ref(h, i);
            return;
        }
}

static int find_ref(const struct h264 *h, bool long_term, int num) {
    for (unsigned int i = 0; i < h->ref_count; i++) {
        const struct h264_ref *r = &h->refs[i];
        if (r->long_term == long_term &&
            (long_term ? r->long_term_frame_idx : r->frame_num_wrap) == num)
            return (int)i;
    }
    return -1;
}

/* --- Pictures --- */

static void fill_scaling(const struct h264_slice *s, struct h264_controls *out) {
    const struct h264_sps *sps = s->sps;
    const struct h264_pps *pps = s->pps;
    out->scaling = sps->scaling;
    if (pps->scaling_present) {
        out->scaling = pps->scaling;
        complete_lists(&out->scaling, pps->scaling_sent, pps->scaling_default,
                       sps->scaling_present ? &sps->scaling : NULL);
    }
    if (sps->scaling_present || pps->scaling_present)
        out->pps.flags |= V4L2_H264_PPS_FLAG_SCALING_MATRIX_PRESENT;
}

void h264_start_picture(struct h264 *h, const struct h264_slice *s, const uint64_t *timestamps,
                        struct h264_controls *out) {
    h->slice = *s;
    if (s->idr) h->ref_count = 0;
    fill_gap(h, s);
    compute_poc(h, s);
    update_wraps(h, s->frame_num, 1 << (s->sps->ctrl.log2_max_frame_num_minus4 + 4));

    memset(out, 0, sizeof(*out));
    out->sps = s->sps->ctrl;
    out->pps = s->pps->ctrl;
    fill_scaling(s, out);

    struct v4l2_ctrl_h264_decode_params *d = &out->decode;
    d->nal_ref_idc = s->nal_ref_idc;
    d->frame_num = s->frame_num;
    d->top_field_order_cnt = h->top_poc;
    d->bottom_field_order_cnt = h->bottom_poc;
    d->idr_pic_id = s->idr_pic_id;
    d->pic_order_cnt_lsb = s->poc_lsb;
    d->delta_pic_order_cnt_bottom = s->delta_poc_bottom;
    d->delta_pic_order_cnt0 = s->delta_poc[0];
    d->delta_pic_order_cnt1 = s->delta_poc[1];
    d->dec_ref_pic_marking_bit_size = s->marking_bits;
    d->pic_order_cnt_bit_size = s->poc_bits;
    if (s->idr) d->flags |= V4L2_H264_DECODE_PARAM_FLAG_IDR_PIC;
    if (s->type == 0 || s->type == 3) d->flags |= V4L2_H264_DECODE_PARAM_FLAG_PFRAME;
    if (s->type == 1) d->flags |= V4L2_H264_DECODE_PARAM_FLAG_BFRAME;

    for (unsigned int i = 0; i < h->ref_count; i++) {
        const struct h264_ref *r = &h->refs[i];
        struct v4l2_h264_dpb_entry *e = &d->dpb[i];
        e->reference_ts = timestamps[r->frame];
        e->fields = V4L2_H264_FRAME_REF;
        e->top_field_order_cnt = r->top_poc;
        e->bottom_field_order_cnt = r->bottom_poc;
        e->flags = V4L2_H264_DPB_ENTRY_FLAG_VALID | V4L2_H264_DPB_ENTRY_FLAG_ACTIVE;
        if (r->long_term) {
            e->flags |= V4L2_H264_DPB_ENTRY_FLAG_LONG_TERM;
            e->frame_num = r->long_term_frame_idx;
            e->pic_num = r->long_term_frame_idx;
        } else {
            e->frame_num = r->frame_num;
            e->pic_num = r->frame_num_wrap;
        }
    }
}

void h264_end_picture(struct h264 *h, int frame) {
    const struct h264_slice *s = &h->slice;
    struct h264_ref cur = {.frame = frame, .frame_num = (int)s->frame_num,
                           .frame_num_wrap = (int)s->frame_num,
                           .top_poc = h->top_poc, .bottom_poc = h->bottom_poc};
    bool mmco5 = false;

    if (s->nal_ref_idc) {
        if (s->idr) {
            cur.long_term = s->long_term_reference;
        } else if (s->adaptive_marking) {
            for (unsigned int i = 0; i < s->mmco_count; i++) {
                const struct h264_mmco *m = &s->mmco[i];
                int pic_num = (int)s->frame_num - (int)(m->a + 1), r;
                switch (m->op) {
                case 1:
                    if ((r = find_ref(h, false, pic_num)) >= 0) remove_ref(h, r);
                    break;
                case 2:
                    if ((r = find_ref(h, true, (int)m->a)) >= 0) remove_ref(h, r);
                    break;
                case 3:
                    drop_long_term(h, (int)m->b);
                    if ((r = find_ref(h, false, pic_num)) >= 0) {
                        h->refs[r].long_term = true;
                        h->refs[r].long_term_frame_idx = (int)m->b;
                    }
                    break;
                case 4: /* a is the highest allowed index plus one */
                    for (unsigned int j = h->ref_count; j-- > 0;)
                        if (h->refs[j].long_term && h->refs[j].long_term_frame_idx >= (int)m->a)
                            remove_ref(h, j);
                    break;
                case 5:
                    h->ref_count = 0;
                    mmco5 = true;
                    break;
                case 6:
                    drop_long_term(h, (int)m->a);
                    cur.long_term = true;
                    cur.long_term_frame_idx = (int)m->a;
                    break;
                }
            }
        }
        if (mmco5) {
            /* It now counts as if it had been frame 0 (8.2.1). */
            int32_t base = cur.top_poc < cur.bottom_poc ? cur.top_poc : cur.bottom_poc;
            cur.top_poc -= base;
            cur.bottom_poc -= base;
            cur.frame_num = cur.frame_num_wrap = 0;
        }
        slide_window(h, s->sps); /* does nothing if the commands above made room */
        h->refs[h->ref_count++] = cur;

        h->prev_poc_msb = mmco5 ? 0 : h->poc_msb;
        h->prev_poc_lsb = mmco5 ? cur.top_poc : (int32_t)s->poc_lsb;
        h->prev_ref_frame_num = mmco5 ? 0 : s->frame_num;
    }
    h->prev_frame_num = mmco5 ? 0 : s->frame_num;
    h->prev_frame_num_offset = h->frame_num_offset;
    h->prev_had_mmco5 = mmco5;
}

bool h264_is_ref(const struct h264 *h, int frame) {
    for (unsigned int i = 0; i < h->ref_count; i++)
        if (h->refs[i].frame == frame) return true;
    return false;
}
