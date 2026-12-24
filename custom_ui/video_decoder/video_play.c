/* video-play: plays an H.264 file through video-decoder, for testing without a phone.
 *
 *   video-play FILE.h264 [PICTURES_PER_SECOND]     0: as fast as it goes
 *
 * Sends one picture per message, like the Android Auto program. Close Android Auto first. Ends
 * with status 0 if every picture was decoded. */
#include "video_protocol.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static double now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + (double)t.tv_nsec / 1e9;
}

static size_t start_code(const uint8_t *d, size_t len, size_t from) {
    for (size_t i = from; i + 4 < len; i++)
        if (!d[i] && !d[i + 1] && d[i + 2] == 1) return i;
    return len;
}

/* The end of the picture that starts at `from`, with the headers before it. */
static size_t picture_end(const uint8_t *d, size_t len, size_t from) {
    bool has_picture = false;
    for (size_t i = start_code(d, len, from); i < len; i = start_code(d, len, i + 3)) {
        int type = d[i + 3] & 0x1f;
        bool slice = type == 1 || type == 5;
        if (has_picture && (!slice || (d[i + 4] & 0x80))) return i; /* 0x80: its first slice */
        has_picture |= slice;
    }
    return len;
}

static bool send_all(int fd, const void *p, size_t len) {
    const uint8_t *b = p;
    while (len) {
        ssize_t n = send(fd, b, len, MSG_NOSIGNAL);
        if (n <= 0) return false;
        b += n;
        len -= (size_t)n;
    }
    return true;
}

int main(int argc, char **argv) {
    FILE *f = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!f) {
        fprintf(stderr, "usage: video-play FILE.h264 [PICTURES_PER_SECOND]\n");
        return 2;
    }
    double rate = argc > 2 ? atof(argv[2]) : 30;
    fseek(f, 0, SEEK_END);
    size_t len = (size_t)ftell(f);
    rewind(f);
    uint8_t *d = malloc(len + 1);
    if (!d || fread(d, 1, len, f) != len) return 2;
    fclose(f);

    int s[2];
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, s) < 0) return 2;
    const char *program = getenv("VIDEO_DECODER") ? getenv("VIDEO_DECODER") : "/usr/bin/video-decoder";
    pid_t pid = fork();
    if (pid == 0) {
        dup2(s[1], STDIN_FILENO);
        close(s[0]);
        close(s[1]);
        execl(program, "video-decoder", (char *)NULL);
        _exit(127);
    }
    close(s[1]);
    struct timeval limit = {.tv_sec = 5};
    setsockopt(s[0], SOL_SOCKET, SO_RCVTIMEO, &limit, sizeof(limit));

    uint8_t answer = VIDEO_FAILED;
    if (recv(s[0], &answer, 1, 0) != 1 || answer != VIDEO_OK) {
        fprintf(stderr, "video-decoder didn't start\n");
        close(s[0]);
        return 1;
    }

    unsigned int sent = 0, shown = 0, failed = 0;
    double start = now(), busy = 0, slowest = 0;
    for (size_t pos = 0, end; pos < len; pos = end) {
        end = picture_end(d, len, pos);
        struct video_msg m = {VIDEO_MSG_H264, (uint32_t)(end - pos)};
        double t = now();
        if (!send_all(s[0], &m, sizeof(m)) || !send_all(s[0], d + pos, m.size) ||
            recv(s[0], &answer, 1, 0) != 1) {
            fprintf(stderr, "video-decoder stopped at picture %u\n", sent);
            failed++;
            break;
        }
        t = now() - t;
        busy += t;
        if (t > slowest) slowest = t;
        sent++;
        shown += answer == VIDEO_SHOWN;
        failed += answer == VIDEO_FAILED;
        double wait = rate > 0 ? start + sent / rate - now() : 0;
        if (wait > 0) usleep((useconds_t)(wait * 1e6));
    }
    close(s[0]);
    int status = 0;
    waitpid(pid, &status, 0);
    fprintf(stderr, "%u pictures: %u shown, %u failed; %.1f ms each on average, %.1f ms at most\n",
            sent, shown, failed, sent ? busy * 1000 / sent : 0, slowest * 1000);
    return failed || !sent || status ? 1 : 0;
}
