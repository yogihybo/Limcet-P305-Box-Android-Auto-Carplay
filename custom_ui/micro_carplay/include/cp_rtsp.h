/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#ifndef CP_RTSP_H
#define CP_RTSP_H

#include "cp_buf.h"

/* The requests the phone sends on the control connection. They look like HTTP. */
typedef struct {
    char method[16];
    char path[256];
    char protocol[16];
    cp_buf head; /* the header lines */
    cp_buf body;
} cp_request;

/* Takes one whole request from the front of `in`. 1: got one, 0: more bytes needed, -1: not valid. */
int cp_request_take(cp_request *r, cp_buf *in);
void cp_request_free(cp_request *r);
/* The name in lower case. False if it isn't there, or doesn't fit. */
bool cp_request_header(const cp_request *r, const char *name, char *value, size_t size);

/* status 0 is 200. type may be NULL. */
void cp_response(cp_buf *out, const cp_request *r, int status, const char *type, const void *body, size_t len);

#endif
