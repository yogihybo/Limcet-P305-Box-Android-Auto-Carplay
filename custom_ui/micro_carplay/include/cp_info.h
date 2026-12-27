/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#ifndef CP_INFO_H
#define CP_INFO_H

#include "cp_plist.h"

/* What the box tells the phone about itself, and the reports of its touchscreen and buttons. */

#define CP_FEATURES 0x6144540380ull /* also announced on the network, see cp_features_text() */
#define CP_DISPLAY_UUID "b7e6c5a0-1111-4000-8000-000000000001"

enum { CP_INPUT_TOUCH = 1, CP_INPUT_KNOB = 3 };

typedef struct {
    int top, bottom, left, right;
} cp_insets;

typedef struct {
    const char *name;           /* shown on the phone */
    const char *brand;          /* maker and model */
    const char *device_id;      /* "AA:BB:CC:DD:EE:FF" */
    const char *bt_mac;         /* the same form */
    const char *source_version; /* the protocol version we claim */
    int width, height, fps;
    int width_mm, height_mm;    /* 0: worked out from the pixels */
    int primary_input;          /* CP_INPUT_... */
    const cp_insets *view_area; /* the part of the screen to use, NULL for all of it */
    const cp_insets *safe_area; /* inside it, where nothing is covered. Needs a view area */
    bool draw_outside_safe_area;
    int sample_rate;            /* of music: 48000 or 44100 */
    bool right_hand_drive;
    bool night;
    int appearance_setting;     /* 0: automatic */
    const char *icon_label;     /* the button that leaves CarPlay */
    const uint8_t *icon_png;    /* NULL for none */
    size_t icon_len;
    int icon_size;              /* pixels, square */
} cp_info;

cp_val *cp_info_build(const cp_info *info);
void cp_features_text(char out[32]);

typedef struct {
    int x, y;
    bool down;
} cp_touch;

#define CP_TOUCH_UUID "2a2a2a2a"
#define CP_KNOB_UUID "2a2a2a2b"
#define CP_MEDIA_UUID "2a2a2a2c"
#define CP_PHONE_UUID "2a2a2a2d"

#define CP_TOUCH_REPORT_LEN 12
#define CP_KNOB_REPORT_LEN 4

enum cp_media_button { CP_MEDIA_NONE, CP_MEDIA_PLAY, CP_MEDIA_PAUSE, CP_MEDIA_PLAY_PAUSE, CP_MEDIA_NEXT, CP_MEDIA_PREV };
enum cp_phone_button { CP_PHONE_NONE, CP_PHONE_HOOK, CP_PHONE_FLASH, CP_PHONE_DROP, CP_PHONE_MUTE };

void cp_touch_report(uint8_t out[CP_TOUCH_REPORT_LEN], const cp_touch *touches, size_t count); /* at most 2 */
void cp_knob_report(uint8_t out[CP_KNOB_REPORT_LEN], bool select, bool home, bool back, int x, int y, int wheel);

/* A media or phone button report is one byte, the enum above. */

#endif
