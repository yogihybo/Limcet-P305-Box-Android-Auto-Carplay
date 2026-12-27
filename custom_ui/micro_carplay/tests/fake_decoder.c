/* SPDX-License-Identifier: GPL-3.0-or-later */

/* Stands in for video-decoder: keeps the video in $FAKE_VIDEO, and what else it is told in $FAKE_VIDEO.log.
 * A piece with the text "CRASH" makes it stop. */
#define _GNU_SOURCE
#include "../../video_decoder/video_protocol.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static int whole(void *p, size_t n) { return recv(0, p, n, MSG_WAITALL) == (ssize_t)n; }

int main(void) {
    static uint8_t data[VIDEO_MAX_CHUNK];
    const char *path = getenv("FAKE_VIDEO");
    char log_path[300];
    struct video_msg m;
    uint8_t answer = VIDEO_OK;
    if (!path) return 1;
    snprintf(log_path, sizeof(log_path), "%s.log", path);
    FILE *video = fopen(path, "ab"), *log = fopen(log_path, "a");
    if (!video || !log) return 1;
    setlinebuf(log);
    fputs("start\n", log);
    if (write(0, &answer, 1) != 1) return 1;
    answer = VIDEO_SHOWN;
    while (whole(&m, sizeof(m)) && m.size <= sizeof(data) && (!m.size || whole(data, m.size))) {
        if (m.type != VIDEO_MSG_H264) {
            fputs(m.type == VIDEO_MSG_SHOW ? "show\n" : "hide\n", log);
            continue;
        }
        if (memmem(data, m.size, "CRASH", 5)) abort();
        fwrite(data, 1, m.size, video);
        fflush(video);
        if (write(0, &answer, 1) != 1) break;
    }
    fputs("end\n", log);
    return 0;
}
