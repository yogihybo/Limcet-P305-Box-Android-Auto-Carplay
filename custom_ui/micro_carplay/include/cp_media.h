/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#ifndef CP_MEDIA_H
#define CP_MEDIA_H

#include "cp_codec.h"
#include "cp_net.h"

/* Video and sound of a session. Each stream has its own thread, so a slow picture never holds up the
 * sound or the phone's requests. Everything here is called from the main thread. */

typedef struct cp_video cp_video;
cp_video *cp_video_open(const cp_iface *f, const uint8_t key[32], bool visible, uint16_t *port); /* NULL if it fails */
void cp_video_show(cp_video *v, bool visible);
bool cp_video_wants_keyframe(cp_video *v); /* the decoder started again. True once each time */
void cp_video_close(cp_video *v);

typedef struct {
    cp_codec codec;
    unsigned rate, channels;
    unsigned latency_ms; /* from the arrival of a packet until it is heard */
    const char *device;  /* ALSA's name */
    struct in6_addr phone;
    uint16_t resend_port; /* where to ask the phone for lost packets, 0 if it can't be */
} cp_sound_config;

typedef struct cp_sound cp_sound;
cp_sound *cp_sound_open(const cp_iface *f, const uint8_t key[32], const cp_sound_config *c, uint16_t *data_port,
                        uint16_t *control_port);
/* Which sample is heard now. False while nothing has come. */
bool cp_sound_position(cp_sound *s, uint32_t *sample);
void cp_sound_volume(cp_sound *s, float level, unsigned ms); /* fades to level, 1 is unchanged */
void cp_sound_close(cp_sound *s);

typedef struct {
    cp_codec codec;
    uint8_t type;
    unsigned rate, channels, bitrate, packet_ms;
    struct in6_addr phone;
    uint16_t port;
} cp_mic_config;

typedef struct cp_mic cp_mic;
cp_mic *cp_mic_open(const cp_iface *f, const uint8_t key[32], const cp_mic_config *c);
void cp_mic_close(cp_mic *m);

#endif
