/* How a player talks to video-decoder.
 *
 * The player starts video-decoder with a stream socket as its standard input. It sends messages:
 * a video_msg header, then `size` bytes. All numbers are in the box's own byte order.
 *
 * video-decoder sends one byte back when it's ready (or not), and one byte after each
 * VIDEO_MSG_H264, once that piece has been decoded. Closing the socket stops it. */
#ifndef VIDEO_PROTOCOL_H
#define VIDEO_PROTOCOL_H

#include <stdint.h>

#define VIDEO_MAX_CHUNK (1024 * 1024)

enum {
    VIDEO_MSG_H264 = 1, /* H.264 data, at most VIDEO_MAX_CHUNK bytes */
    VIDEO_MSG_SHOW = 2, /* no data */
    VIDEO_MSG_HIDE = 3, /* no data */
};

struct video_msg {
    uint32_t type;
    uint32_t size;
};

enum {
    VIDEO_FAILED = 0,
    VIDEO_OK     = 1, /* ready, or decoded with nothing new to show */
    VIDEO_SHOWN  = 2, /* a new picture is on the screen */
};

#endif
