/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#ifndef CP_PLIST_H
#define CP_PLIST_H

#include "cp_buf.h"

/* Apple's binary property lists ("bplist00"), which carry the settings of a CarPlay session. */
typedef enum { CP_BOOL, CP_INT, CP_REAL, CP_STRING, CP_DATA, CP_ARRAY, CP_DICT } cp_kind;

typedef struct cp_val {
    cp_kind kind;
    union {
        bool b;
        uint64_t n;
        double r;
    };
    cp_buf bytes; /* text or data */
    cp_buf key;   /* its name, if it is in a dictionary */
    struct cp_val **items;
    size_t count;
} cp_val;

cp_val *cp_bool(bool v);
cp_val *cp_int(uint64_t v);
cp_val *cp_num(int64_t v); /* a negative number is written as a real, like LIVI does */
cp_val *cp_real(double v);
cp_val *cp_text(const char *s);
cp_val *cp_data(const void *data, size_t n);
cp_val *cp_array(void);
cp_val *cp_dict(void);
cp_val *cp_copy(const cp_val *v);
/* Both take over `item` and return it. */
cp_val *cp_add(cp_val *array, cp_val *item);
cp_val *cp_set(cp_val *dict, const char *key, cp_val *item);
void cp_val_free(cp_val *v);

/* These take NULL and values of another kind, and then give NULL or the fallback. */
const cp_val *cp_get(const cp_val *dict, const char *key);
uint64_t cp_get_int(const cp_val *dict, const char *key, uint64_t fallback);
const char *cp_get_text(const cp_val *dict, const char *key, const char *fallback);

cp_val *cp_plist_decode(const uint8_t *data, size_t len); /* NULL if it isn't valid */
void cp_plist_encode(cp_buf *out, const cp_val *v);

#endif
