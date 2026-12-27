/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#include "cp_info.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

/* --- Input devices, described the way USB keyboards and touchscreens are --- */

static const uint8_t KNOB[] = {
    0x05, 0x01, 0x09, 0x08, 0xa1, 0x01, 0x05, 0x09, 0x09, 0x01, 0x15, 0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x01,
    0x81, 0x02, 0x05, 0x0c, 0x0a, 0x23, 0x02, 0x0a, 0x24, 0x02, 0x95, 0x02, 0x81, 0x02, 0x95, 0x05, 0x81, 0x01,
    0x05, 0x01, 0x09, 0x01, 0xa1, 0x00, 0x09, 0x30, 0x09, 0x31, 0x15, 0x81, 0x25, 0x7f, 0x75, 0x08, 0x95, 0x02,
    0x81, 0x02, 0xc0, 0x09, 0x38, 0x15, 0x81, 0x25, 0x7f, 0x75, 0x08, 0x95, 0x01, 0x81, 0x06, 0xc0,
};

static const uint8_t MEDIA[] = {
    0x05, 0x0c, 0x09, 0x01, 0xa1, 0x01, 0x15, 0x00, 0x25, 0x06, 0x05, 0x0c, 0x0a, 0x00, 0x00, 0x0a, 0xb0, 0x00,
    0x0a, 0xb1, 0x00, 0x0a, 0xcd, 0x00, 0x0a, 0xb5, 0x00, 0x0a, 0xb6, 0x00, 0x0a, 0x9e, 0x02, 0x75, 0x08, 0x95,
    0x01, 0x81, 0x00, 0xc0,
};

static const uint8_t PHONE[] = {
    0x05, 0x0b, 0x09, 0x07, 0xa1, 0x01, 0x15, 0x00, 0x25, 0x11, 0x05, 0x0b, 0x09, 0x00, 0x09, 0x20, 0x09, 0x21,
    0x09, 0x26, 0x09, 0x2f, 0x09, 0xb0, 0x09, 0xb1, 0x09, 0xb2, 0x09, 0xb3, 0x09, 0xb4, 0x09, 0xb5, 0x09, 0xb6,
    0x09, 0xb7, 0x09, 0xb8, 0x09, 0xb9, 0x09, 0xba, 0x09, 0xbb, 0x05, 0x07, 0x09, 0x2a, 0x75, 0x08, 0x95, 0x01,
    0x81, 0x00, 0xc0,
};

#define FINGERS 2

static void touch_descriptor(cp_buf *b, uint16_t w, uint16_t h) {
    static const uint8_t start[] = {0x05, 0x0d, 0x09, 0x04, 0xa1, 0x01};
    const uint8_t finger[] = {
        0x05, 0x0d, 0x09, 0x22, 0xa1, 0x02, 0x09, 0x38, 0x75, 0x08, 0x95, 0x01, 0x81, 0x02, 0x15, 0x00, 0x25,
        0x01, 0x09, 0x33, 0x75, 0x01, 0x95, 0x01, 0x81, 0x02, 0x95, 0x07, 0x81, 0x03, 0x05, 0x01, 0x26, (uint8_t)w,
        (uint8_t)(w >> 8), 0x09, 0x30, 0x75, 0x10, 0x95, 0x01, 0x81, 0x02, 0x26, (uint8_t)h, (uint8_t)(h >> 8),
        0x09, 0x31, 0x81, 0x02, 0xc0,
    };
    cp_buf_put(b, start, sizeof(start));
    for (int i = 0; i < FINGERS; i++) cp_buf_put(b, finger, sizeof(finger));
    cp_buf_u8(b, 0xc0);
}

static void add_device(cp_val *list, const char *brand, const char *what, const char *uuid, const void *desc,
                       size_t len) {
    char name[64];
    cp_val *d = cp_add(list, cp_dict());
    snprintf(name, sizeof(name), "%s %s", brand, what);
    cp_set(d, "hidProductID", cp_int(1));
    cp_set(d, "hidVendorID", cp_int(2));
    cp_set(d, "hidCountryCode", cp_int(0));
    cp_set(d, "uuid", cp_text(uuid));
    cp_set(d, "name", cp_text(name));
    cp_set(d, "displayUUID", cp_text(CP_DISPLAY_UUID));
    cp_set(d, "hidDescriptor", cp_data(desc, len));
}

static uint16_t axis(int v) { return (uint16_t)(v < 0 ? 0 : v > 0xffff ? 0xffff : v); }
static uint8_t step(int v) { return (uint8_t)(v < -127 ? -127 : v > 127 ? 127 : v); }

void cp_touch_report(uint8_t out[CP_TOUCH_REPORT_LEN], const cp_touch *touches, size_t count) {
    memset(out, 0, CP_TOUCH_REPORT_LEN);
    for (size_t i = 0; i < FINGERS; i++, out += 6) {
        out[0] = (uint8_t)i;
        if (i >= count) continue;
        uint16_t x = axis(touches[i].x), y = axis(touches[i].y);
        out[1] = touches[i].down;
        out[2] = (uint8_t)x;
        out[3] = (uint8_t)(x >> 8);
        out[4] = (uint8_t)y;
        out[5] = (uint8_t)(y >> 8);
    }
}

void cp_knob_report(uint8_t out[CP_KNOB_REPORT_LEN], bool select, bool home, bool back, int x, int y, int wheel) {
    out[0] = (uint8_t)(select | home << 1 | back << 2);
    out[1] = step(x);
    out[2] = step(y);
    out[3] = step(wheel);
}

/* --- The answer to GET /info --- */

enum { SCREEN = 1, SOUND = 2 };        /* what is shared */
enum { THE_PHONE = 1, THE_BOX = 2 };   /* who has it */
enum { TAKE = 1, NICE_TO_HAVE = 100, ANYTIME = 100 };

static void add_resource(cp_val *list, uint64_t id) {
    cp_val *r = cp_add(list, cp_dict());
    cp_set(r, "resourceID", cp_int(id));
    cp_set(r, "transferType", cp_int(TAKE));
    cp_set(r, "transferPriority", cp_int(NICE_TO_HAVE));
    cp_set(r, "takeConstraint", cp_int(ANYTIME));
    cp_set(r, "borrowConstraint", cp_int(ANYTIME));
    cp_set(r, "unborrowConstraint", cp_int(ANYTIME));
}

static void add_app_state(cp_val *list, uint64_t id) {
    cp_val *s = cp_add(list, cp_dict());
    cp_set(s, "appStateID", cp_int(id));
    if (id == 1)
        cp_set(s, "speechMode", cp_num(-1));
    else
        cp_set(s, "state", cp_bool(false));
}

static cp_val *modes(void) {
    cp_val *m = cp_dict();
    cp_val *resources = cp_set(m, "resources", cp_array());
    add_resource(resources, SCREEN);
    add_resource(resources, SOUND);
    cp_val *owners = cp_set(m, "initialPermanentEntity", cp_array());
    cp_val *o = cp_add(owners, cp_dict());
    cp_set(o, "permanentEntity", cp_int(THE_BOX));
    cp_set(o, "resourceID", cp_int(SCREEN));
    cp_set(o, "takeConstraint", cp_int(ANYTIME));
    cp_set(o, "borrowConstraint", cp_int(ANYTIME));
    o = cp_add(owners, cp_dict());
    cp_set(o, "permanentEntity", cp_int(THE_PHONE));
    cp_set(o, "resourceID", cp_int(SOUND));
    cp_val *states = cp_set(m, "appStates", cp_array());
    add_app_state(states, 2);
    add_app_state(states, 1);
    add_app_state(states, 3);
    return m;
}

static cp_val *latencies(void) {
    static const struct {
        uint64_t stream;
        const char *use;
    } all[] = {
        {100, NULL},    {100, "default"}, {100, "media"}, {100, "telephony"}, {100, "speechRecognition"},
        {100, "alert"}, {101, NULL},      {101, "default"}, {102, "default"},
    };
    cp_val *list = cp_array();
    for (size_t i = 0; i < sizeof(all) / sizeof(all[0]); i++) {
        cp_val *e = cp_add(list, cp_dict());
        cp_set(e, "type", cp_int(all[i].stream));
        cp_set(e, "inputLatencyMicros", cp_int(0));
        cp_set(e, "outputLatencyMicros", cp_int(0));
        if (all[i].use) cp_set(e, "audioType", cp_text(all[i].use));
    }
    return list;
}

/* Each bit is a format, and the phone picks one of them for a stream. */
static cp_val *formats(int rate) {
    const bool is48 = rate == 48000;
    const uint64_t pcm = 0x3fc | (is48 ? 0xc000 : 0xc00), mono = 0x154 | (is48 ? 0x4000 : 0x400);
    const uint64_t music = is48 ? 0x8000 : 0x800, aac = is48 ? 0x800000 : 0x400000, opus = 0x70000000;
    const struct {
        uint64_t stream;
        const char *use;
        uint64_t out, in;
    } all[] = {
        {100, "compatibility", pcm, mono},
        {101, "compatibility", pcm, 0},
        {100, "default", pcm | opus, mono | opus},
        {100, "alert", pcm | opus, 0},
        {100, "media", music, 0},
        {100, "telephony", mono | opus, mono | opus},
        {100, "speechRecognition", mono | opus, mono | opus},
        {101, "default", pcm | opus, 0},
        {102, "media", aac, 0},
    };
    cp_val *list = cp_array();
    for (size_t i = 0; i < sizeof(all) / sizeof(all[0]); i++) {
        cp_val *e = cp_add(list, cp_dict());
        cp_set(e, "type", cp_int(all[i].stream));
        cp_set(e, "audioType", cp_text(all[i].use));
        cp_set(e, "audioOutputFormats", cp_int(all[i].out));
        if (all[i].in) cp_set(e, "audioInputFormats", cp_int(all[i].in));
    }
    return list;
}

static void set_area(cp_val *d, const cp_info *in, const cp_insets *a) {
    cp_set(d, "widthPixels", cp_num(in->width - a->left - a->right));
    cp_set(d, "heightPixels", cp_num(in->height - a->top - a->bottom));
    cp_set(d, "originXPixels", cp_num(a->left));
    cp_set(d, "originYPixels", cp_num(a->top));
}

static int larger(int a, int b) { return a > b ? a : b; }
static int rounded(double v) { return larger((int)floor(v + 0.5), 1); }

static cp_val *display(const cp_info *in) {
    cp_val *d = cp_dict();
    int w_mm = in->width_mm ? in->width_mm : rounded(in->width * 25.4 / 200); /* as if it had 200 dpi */
    int h_mm = in->height_mm ? in->height_mm : rounded((double)w_mm * in->height / larger(in->width, 1));
    cp_set(d, "uuid", cp_text(CP_DISPLAY_UUID));
    cp_set(d, "type", cp_int(110));
    cp_set(d, "maxFPS", cp_num(in->fps));
    cp_set(d, "widthPixels", cp_num(in->width));
    cp_set(d, "heightPixels", cp_num(in->height));
    cp_set(d, "widthPhysical", cp_num(w_mm));
    cp_set(d, "heightPhysical", cp_num(h_mm));
    cp_set(d, "features", cp_int(0x08 | 0x02)); /* touch and knob */
    cp_set(d, "primaryInputDevice", cp_num(in->primary_input));
    cp_set(d, "cornerMasks", cp_bool(false));
    cp_set(d, "adjacentViewAreas", cp_array());
    cp_set(d, "uiAppearanceMode", cp_int(in->night));
    cp_set(d, "uiAppearanceSetting", cp_num(in->appearance_setting));
    cp_set(d, "mapAppearanceMode", cp_int(in->night));
    cp_set(d, "mapAppearanceSetting", cp_num(in->appearance_setting));
    if (in->view_area) {
        const cp_insets *v = in->view_area, *s = in->safe_area;
        cp_val *area = cp_add(cp_set(d, "viewAreas", cp_array()), cp_dict());
        set_area(area, in, v);
        if (s) {
            const cp_insets inner = {larger(s->top, v->top), larger(s->bottom, v->bottom), larger(s->left, v->left),
                                     larger(s->right, v->right)};
            cp_val *safe = cp_set(area, "safeArea", cp_dict());
            set_area(safe, in, &inner);
            cp_set(safe, "drawUIOutsideSafeArea", cp_bool(in->draw_outside_safe_area));
        }
        cp_set(area, "viewAreaTransitionControl", cp_bool(false));
        cp_set(area, "viewAreaSupportsFocusTransfer", cp_bool(false));
        cp_set(d, "initialViewArea", cp_int(0));
    }
    return d;
}

cp_val *cp_info_build(const cp_info *in) {
    cp_val *i = cp_dict();
    cp_set(i, "sourceVersion", cp_text(in->source_version));
    cp_set(i, "features", cp_int(CP_FEATURES));
    cp_set(i, "statusFlags", cp_int(4));
    cp_set(i, "model", cp_text(in->brand));
    cp_set(i, "manufacturer", cp_text(in->brand));
    cp_set(i, "deviceID", cp_text(in->device_id));
    cp_add(cp_set(i, "bluetoothIDs", cp_array()), cp_text(in->bt_mac));
    cp_set(i, "name", cp_text(in->name));
    cp_set(i, "nightMode", cp_bool(in->night));
    cp_set(i, "rightHandDrive", cp_bool(in->right_hand_drive));
    cp_set(i, "keepAliveLowPower", cp_bool(true));
    cp_set(i, "keepAliveSendStatsAsBody", cp_bool(false));
    cp_set(i, "modes", modes());
    cp_set(i, "audioLatencies", latencies());
    cp_set(i, "audioFormats", formats(in->sample_rate));
    cp_val *extended = cp_set(i, "extendedFeatures", cp_array());
    cp_add(extended, cp_text("vocoderInfo"));
    cp_add(extended, cp_text("enhancedRequestCarUI"));
    cp_add(cp_set(i, "displays", cp_array()), display(in));

    cp_val *devices = cp_set(i, "hidDevices", cp_array());
    cp_buf touch = {0};
    touch_descriptor(&touch, axis(in->width), axis(in->height));
    add_device(devices, in->brand, "Touchscreen", CP_TOUCH_UUID, touch.data, touch.len);
    add_device(devices, in->brand, "Knob", CP_KNOB_UUID, KNOB, sizeof(KNOB));
    add_device(devices, in->brand, "Media", CP_MEDIA_UUID, MEDIA, sizeof(MEDIA));
    add_device(devices, in->brand, "Telephony", CP_PHONE_UUID, PHONE, sizeof(PHONE));
    cp_buf_free(&touch);

    if (in->icon_png) {
        cp_set(i, "oemIconVisible", cp_bool(true));
        cp_set(i, "oemIconLabel", cp_text(in->icon_label));
        cp_val *icon = cp_add(cp_set(i, "oemIcons", cp_array()), cp_dict());
        cp_set(icon, "imageData", cp_data(in->icon_png, in->icon_len));
        cp_set(icon, "widthPixels", cp_num(in->icon_size));
        cp_set(icon, "heightPixels", cp_num(in->icon_size));
        cp_set(icon, "prerendered", cp_bool(true));
    }
    return i;
}

void cp_features_text(char out[32]) {
    snprintf(out, 32, "0x%X,0x%X", (unsigned)(CP_FEATURES & 0xffffffff), (unsigned)(CP_FEATURES >> 32));
}
