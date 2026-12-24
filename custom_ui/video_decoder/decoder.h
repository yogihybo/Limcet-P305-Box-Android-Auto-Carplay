/* What decodes, for video_decoder.c. There are two, chosen when building:
 *
 *   decode_libmfc.c  the closed library libmfc.so, with Linux 4.19's /dev/hx170dec
 *   decode_v4l2.c    the open Hantro driver of Linux 6.18; nothing closed */
#ifndef DECODER_H
#define DECODER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

struct picture {
    uint32_t y, cbcr;             /* addresses for the screen controller */
    uint32_t stride, lines;       /* size in memory */
    uint32_t left, top;           /* the visible part */
    uint32_t width, height;
};

/* fb: /dev/fb4, or -1. After false, decoder_close() must still be called. */
bool decoder_open(int fb);
void decoder_close(void);

/* Where to put the next piece of H.264, VIDEO_MAX_CHUNK bytes. */
uint8_t *decoder_buffer(void);

/* Decodes it, calling show_picture() for each picture. A picture's memory stays untouched until
 * two more have been shown. False if it failed. */
bool decoder_decode(size_t len);

/* False if it can't go on after a failure, and the program should be started again. */
bool decoder_usable(void);

/* In video_decoder.c. */
void show_picture(const struct picture *pic);
/* The address the screen is reading from now, or 0. */
uint32_t address_on_screen(void);
void wait_for_screen(void);
/* Takes the picture off the screen, because its memory is about to go away. */
void clear_screen(void);

#endif
