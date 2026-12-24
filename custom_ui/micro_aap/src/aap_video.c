/* Sends the phone's video to video-decoder, a separate program. See ../video_decoder/. */
#include "aap_video.h"
#include "../../video_decoder/video_protocol.h"

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define DECODER_NAME       "video-decoder"
#define DECODER_TIMEOUT_MS 3000
#define DECODER_EXIT_MS    500
#define ARKFB_HIDE_WINDOW_REAL 0x4f2c

struct aap_video_sink {
    pid_t pid; /* 0 when the decoder isn't running */
    int fd;
    bool visible;
    bool failed;
};

aap_video_sink_t *aap_video_sink_create(void) {
    aap_video_sink_t *sink = calloc(1, sizeof(*sink));
    if (!sink) return NULL;
    sink->fd = -1;
    sink->visible = true;
    return sink;
}

void aap_video_sink_destroy(aap_video_sink_t *sink) {
    if (!sink) return;
    aap_video_sink_close(sink);
    free(sink);
}

/* A decoder that was killed or crashed leaves its last picture on, over the menu. */
static void hide_video_layer(void) {
    int fd = open("/dev/fb4", O_RDWR | O_CLOEXEC);
    if (fd < 0) return;
    ioctl(fd, ARKFB_HIDE_WINDOW_REAL, 0);
    close(fd);
}

/* Closing the socket tells the decoder to clean up and exit. It's killed only if it doesn't. */
void aap_video_sink_close(aap_video_sink_t *sink) {
    if (!sink || !sink->pid) return;
    close(sink->fd);
    sink->fd = -1;

    int status = 0;
    bool stuck = false;
    for (int waited = 0; ; waited += 10) {
        pid_t r = waitpid(sink->pid, &status, WNOHANG);
        if (r == sink->pid || (r < 0 && errno != EINTR)) break;
        if (waited == DECODER_EXIT_MS) {
            printf("[AA] video-decoder didn't stop, killing it\n");
            kill(sink->pid, SIGKILL);
        }
        /* A program stuck in the kernel can't be killed. Don't hang with it. */
        if (waited >= 2 * DECODER_EXIT_MS) {
            stuck = true;
            break;
        }
        nanosleep(&(struct timespec){.tv_nsec = 10 * 1000 * 1000}, NULL);
    }
    if (stuck || !WIFEXITED(status)) hide_video_layer();
    sink->pid = 0;
}

static bool fail(aap_video_sink_t *sink, const char *what) {
    printf("[AA] video-decoder: %s\n", what);
    aap_video_sink_close(sink);
    sink->failed = true;
    return false;
}

static bool send_all(int fd, const void *buf, size_t len) {
    const uint8_t *p = buf;
    while (len > 0) {
        ssize_t n = send(fd, p, len, MSG_NOSIGNAL);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return false; /* closed, or SO_SNDTIMEO passed */
        p += n;
        len -= (size_t)n;
    }
    return true;
}

static bool send_msg(aap_video_sink_t *sink, uint32_t type, const void *data, size_t len) {
    struct video_msg msg = {.type = type, .size = (uint32_t)len};
    return send_all(sink->fd, &msg, sizeof(msg)) && (len == 0 || send_all(sink->fd, data, len));
}

/* Returns the decoder's answer, or -1 if it stopped or took too long. */
static int wait_reply(int fd) {
    uint8_t result;
    ssize_t n;
    do n = recv(fd, &result, 1, 0); while (n < 0 && errno == EINTR); /* SO_RCVTIMEO applies */
    return n == 1 ? result : -1;
}

bool aap_video_sink_open(aap_video_sink_t *sink) {
    if (!sink) return false;
    /* The phone starts video again each time the user returns to Android Auto. */
    aap_video_sink_close(sink);
    sink->failed = false;

    /* The decoder is installed next to this program. */
    char path[256];
    ssize_t n = readlink("/proc/self/exe", path, sizeof(path) - sizeof(DECODER_NAME));
    if (n <= 0) return false;
    path[n] = '\0';
    char *slash = strrchr(path, '/');
    if (!slash) return false;
    strcpy(slash + 1, DECODER_NAME);

    int fds[2];
    if (socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, fds) != 0) return false;
    long max_fd = sysconf(_SC_OPEN_MAX);
    if (max_fd < 0 || max_fd > 4096) max_fd = 4096;

    pid_t pid = fork();
    if (pid == 0) {
        dup2(fds[1], STDIN_FILENO);
        /* Don't keep the phone's connection or the command socket open. */
        for (int fd = STDERR_FILENO + 1; fd < max_fd; fd++) close(fd);
        execl(path, DECODER_NAME, (char *)NULL);
        _exit(127);
    }
    close(fds[1]);
    if (pid < 0) {
        close(fds[0]);
        return false;
    }
    sink->pid = pid;
    sink->fd = fds[0];

    struct timeval timeout = {.tv_sec = DECODER_TIMEOUT_MS / 1000};
    setsockopt(sink->fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
    setsockopt(sink->fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));

    if (wait_reply(sink->fd) != VIDEO_OK) {
        printf("[AA] video-decoder couldn't start: there will be no picture\n");
        aap_video_sink_close(sink);
        return false;
    }
    if (!sink->visible && !send_msg(sink, VIDEO_MSG_HIDE, NULL, 0)) return fail(sink, "stopped");
    return true;
}

bool aap_video_sink_decode(aap_video_sink_t *sink, const uint8_t *data, size_t len) {
    if (!sink || !sink->pid || !data || len == 0) return false;
    if (len > VIDEO_MAX_CHUNK) len = VIDEO_MAX_CHUNK;

    /* Wait for each piece, so the phone never gets ahead of the decoder. */
    int result = send_msg(sink, VIDEO_MSG_H264, data, len) ? wait_reply(sink->fd) : -1;
    if (result < 0) return fail(sink, "stopped or took too long");
    return result == VIDEO_SHOWN;
}

void aap_video_sink_set_visible(aap_video_sink_t *sink, bool visible) {
    if (!sink) return;
    sink->visible = visible;
    if (sink->pid && !send_msg(sink, visible ? VIDEO_MSG_SHOW : VIDEO_MSG_HIDE, NULL, 0)) {
        fail(sink, "stopped");
    }
}

bool aap_video_sink_failed(const aap_video_sink_t *sink) {
    return sink && sink->failed;
}
