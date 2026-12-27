/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#include "cp_plist.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAGIC "bplist00"
#define MAX_DEPTH 64
/* One object can be referred to many times, so a small file could unfold into a huge value. */
#define MAX_VALUES 20000

static cp_val *new_val(cp_kind kind) {
    cp_val *v = cp_alloc(sizeof(*v));
    v->kind = kind;
    return v;
}

cp_val *cp_bool(bool b) {
    cp_val *v = new_val(CP_BOOL);
    v->b = b;
    return v;
}

cp_val *cp_int(uint64_t n) {
    cp_val *v = new_val(CP_INT);
    v->n = n;
    return v;
}

cp_val *cp_num(int64_t n) { return n < 0 ? cp_real((double)n) : cp_int((uint64_t)n); }

cp_val *cp_real(double r) {
    cp_val *v = new_val(CP_REAL);
    v->r = r;
    return v;
}

/* The text always has a zero after it, so it can be used as a C string. */
static void set_text(cp_buf *b, const void *s, size_t n) {
    cp_buf_put(b, s, n);
    cp_buf_u8(b, 0);
    b->len--;
}

cp_val *cp_text(const char *s) {
    cp_val *v = new_val(CP_STRING);
    set_text(&v->bytes, s, strlen(s));
    return v;
}

cp_val *cp_data(const void *data, size_t n) {
    cp_val *v = new_val(CP_DATA);
    cp_buf_put(&v->bytes, data, n);
    return v;
}

cp_val *cp_array(void) { return new_val(CP_ARRAY); }
cp_val *cp_dict(void) { return new_val(CP_DICT); }

cp_val *cp_add(cp_val *array, cp_val *item) {
    if ((array->count & (array->count + 1)) == 0) { /* room for 1, 3, 7, 15... items */
        cp_val **more = realloc(array->items, (2 * array->count + 1) * sizeof(*more));
        if (!more) abort();
        array->items = more;
    }
    array->items[array->count++] = item;
    return item;
}

cp_val *cp_set(cp_val *dict, const char *key, cp_val *item) {
    set_text(&item->key, key, strlen(key));
    return cp_add(dict, item);
}

cp_val *cp_copy(const cp_val *v) {
    cp_val *c = new_val(v->kind);
    if (v->kind == CP_BOOL) c->b = v->b;
    if (v->kind == CP_INT) c->n = v->n;
    if (v->kind == CP_REAL) c->r = v->r;
    if (v->bytes.data) set_text(&c->bytes, v->bytes.data, v->bytes.len);
    if (v->key.data) set_text(&c->key, v->key.data, v->key.len);
    for (size_t i = 0; i < v->count; i++) cp_add(c, cp_copy(v->items[i]));
    return c;
}

void cp_val_free(cp_val *v) {
    if (!v) return;
    for (size_t i = 0; i < v->count; i++) cp_val_free(v->items[i]);
    free(v->items);
    cp_buf_free(&v->bytes);
    cp_buf_free(&v->key);
    free(v);
}

const cp_val *cp_get(const cp_val *dict, const char *key) {
    if (!dict || dict->kind != CP_DICT) return NULL;
    size_t n = strlen(key);
    for (size_t i = 0; i < dict->count; i++) {
        const cp_buf *k = &dict->items[i]->key;
        if (k->len == n && memcmp(k->data, key, n) == 0) return dict->items[i];
    }
    return NULL;
}

uint64_t cp_get_int(const cp_val *dict, const char *key, uint64_t fallback) {
    const cp_val *v = cp_get(dict, key);
    return v && v->kind == CP_INT ? v->n : fallback;
}

const char *cp_get_text(const cp_val *dict, const char *key, const char *fallback) {
    const cp_val *v = cp_get(dict, key);
    return v && v->kind == CP_STRING ? (const char *)v->bytes.data : fallback;
}

/* --- Reading --- */

typedef struct {
    const uint8_t *buf;
    size_t len;
    size_t table; /* where the list of offsets starts */
    size_t objects;
    size_t offset_size;
    size_t ref_size;
    size_t values; /* made so far */
} reader;

static bool inside(const reader *r, size_t at, size_t n) { return at <= r->len && n <= r->len - at; }

/* A number of `size` bytes. False if it's outside the file or needs more than 64 bits. */
static bool sized(const reader *r, size_t at, size_t size, uint64_t *out) {
    uint64_t v = 0;
    if (!inside(r, at, size)) return false;
    for (size_t i = 0; i < size; i++) {
        if (v >> 56) return false;
        v = v << 8 | r->buf[at + i];
    }
    *out = v;
    return true;
}

static bool index_at(const reader *r, size_t at, size_t size, size_t *out) {
    uint64_t v;
    if (!sized(r, at, size, &v) || v > SIZE_MAX / 16) return false;
    *out = (size_t)v;
    return true;
}

static void put_utf8(cp_buf *b, uint32_t c) {
    if (c < 0x80) {
        cp_buf_u8(b, (uint8_t)c);
    } else if (c < 0x800) {
        cp_buf_u8(b, (uint8_t)(0xc0 | c >> 6));
        cp_buf_u8(b, (uint8_t)(0x80 | (c & 0x3f)));
    } else if (c < 0x10000) {
        cp_buf_u8(b, (uint8_t)(0xe0 | c >> 12));
        cp_buf_u8(b, (uint8_t)(0x80 | (c >> 6 & 0x3f)));
        cp_buf_u8(b, (uint8_t)(0x80 | (c & 0x3f)));
    } else {
        cp_buf_u8(b, (uint8_t)(0xf0 | c >> 18));
        cp_buf_u8(b, (uint8_t)(0x80 | (c >> 12 & 0x3f)));
        cp_buf_u8(b, (uint8_t)(0x80 | (c >> 6 & 0x3f)));
        cp_buf_u8(b, (uint8_t)(0x80 | (c & 0x3f)));
    }
}

static void utf16_text(cp_buf *b, const uint8_t *p, size_t units) {
    for (size_t i = 0; i < units; i++) {
        uint32_t c = cp_be16(p + 2 * i);
        if (c >= 0xd800 && c < 0xe000) {
            uint32_t low = i + 1 < units ? cp_be16(p + 2 * i + 2) : 0;
            if (c < 0xdc00 && low >= 0xdc00 && low < 0xe000) {
                c = 0x10000 + ((c - 0xd800) << 10) + (low - 0xdc00);
                i++;
            } else {
                c = 0xfffd; /* half a pair */
            }
        }
        put_utf8(b, c);
    }
    cp_buf_u8(b, 0);
    b->len--;
}

static cp_val *object(reader *r, size_t index, int depth) {
    size_t p;
    if (depth > MAX_DEPTH || index >= r->objects || ++r->values > MAX_VALUES ||
        !index_at(r, r->table + index * r->offset_size, r->offset_size, &p) || !inside(r, p, 1))
        return NULL;
    uint8_t kind = r->buf[p] >> 4, low = r->buf[p] & 0x0f;
    size_t n = low;
    p++;
    if (kind >= 0x4 && low == 0x0f) { /* the length follows as an integer */
        if (!inside(r, p, 1)) return NULL;
        size_t size = (size_t)1 << (r->buf[p] & 0x0f);
        if (!index_at(r, p + 1, size, &n)) return NULL;
        p += 1 + size;
    }
    cp_val *v = NULL;
    uint64_t bits;
    switch (kind) {
    case 0x0:
        return low == 8 || low == 9 ? cp_bool(low == 9) : NULL;
    case 0x1:
        return sized(r, p, (size_t)1 << low, &bits) ? cp_int(bits) : NULL;
    case 0x2:
    case 0x3: /* a date, in seconds */
        if (kind == 0x2 && low == 2 && sized(r, p, 4, &bits)) {
            float f;
            uint32_t half = (uint32_t)bits;
            memcpy(&f, &half, sizeof(f));
            return cp_real(f);
        }
        if (low == 3 && sized(r, p, 8, &bits)) {
            double d;
            memcpy(&d, &bits, sizeof(d));
            return cp_real(d);
        }
        return NULL;
    case 0x4:
        return inside(r, p, n) ? cp_data(r->buf + p, n) : NULL;
    case 0x5:
        if (!inside(r, p, n)) return NULL;
        v = new_val(CP_STRING);
        set_text(&v->bytes, r->buf + p, n);
        for (size_t i = 0; i < n; i++) v->bytes.data[i] &= 0x7f;
        return v;
    case 0x6:
        if (n > r->len || !inside(r, p, 2 * n)) return NULL;
        v = new_val(CP_STRING);
        utf16_text(&v->bytes, r->buf + p, n);
        return v;
    case 0xa:
    case 0xd:
        if (n > r->len) return NULL;
        v = new_val(kind == 0xa ? CP_ARRAY : CP_DICT);
        for (size_t i = 0; i < n; i++) {
            size_t ref;
            cp_val *key = NULL, *item = NULL;
            if (kind == 0xd) {
                if (!index_at(r, p + i * r->ref_size, r->ref_size, &ref) || !(key = object(r, ref, depth + 1))) break;
            }
            size_t at = p + (kind == 0xd ? n + i : i) * r->ref_size;
            if (index_at(r, at, r->ref_size, &ref)) item = object(r, ref, depth + 1);
            if (item && key) {
                char number[24];
                if (key->kind == CP_STRING) {
                    set_text(&item->key, key->bytes.data, key->bytes.len);
                } else {
                    number[0] = 0;
                    if (key->kind == CP_INT) snprintf(number, sizeof(number), "%llu", (unsigned long long)key->n);
                    set_text(&item->key, number, strlen(number));
                }
            }
            cp_val_free(key);
            if (!item) break;
            cp_add(v, item);
        }
        if (v->count != n) {
            cp_val_free(v);
            return NULL;
        }
        return v;
    default:
        return NULL;
    }
}

cp_val *cp_plist_decode(const uint8_t *data, size_t len) {
    if (len < 8 + 32 || memcmp(data, MAGIC, 8) != 0) return NULL;
    const uint8_t *trailer = data + len - 32;
    reader r = {.buf = data, .len = len, .offset_size = trailer[6], .ref_size = trailer[7]};
    size_t top;
    if (!r.offset_size || !r.ref_size || !index_at(&r, len - 24, 8, &r.objects) || !index_at(&r, len - 16, 8, &top) ||
        !index_at(&r, len - 8, 8, &r.table) || r.objects > len / r.offset_size ||
        !inside(&r, r.table, r.objects * r.offset_size))
        return NULL;
    return object(&r, top, 0);
}

/* --- Writing --- */

typedef struct {
    cp_buf head; /* the object, without the references of an array or dictionary */
    size_t *refs;
    size_t ref_count;
} node;

typedef struct {
    node *nodes;
    size_t count, cap;
} writer;

static void put_marker(cp_buf *b, uint8_t kind, size_t count) {
    if (count < 0x0f) {
        cp_buf_u8(b, (uint8_t)(kind << 4 | count));
        return;
    }
    int log = count > 0xffff ? 2 : count > 0xff ? 1 : 0;
    cp_buf_u8(b, (uint8_t)(kind << 4 | 0x0f));
    cp_buf_u8(b, (uint8_t)(0x10 | log));
    cp_buf_be(b, count, (size_t)1 << log);
}

static size_t new_node(writer *w) {
    if (w->count == w->cap) {
        w->cap = w->cap ? 2 * w->cap : 64;
        node *more = realloc(w->nodes, w->cap * sizeof(*more));
        if (!more) abort();
        w->nodes = more;
    }
    memset(&w->nodes[w->count], 0, sizeof(node));
    return w->count++;
}

/* The next character of valid UTF-8. */
static uint32_t next_char(const uint8_t *s, size_t n, size_t *i) {
    uint32_t c = s[(*i)++];
    int more = c >= 0xf0 ? 3 : c >= 0xe0 ? 2 : c >= 0xc0 ? 1 : 0;
    if (more) c &= 0x3f >> more;
    while (more-- && *i < n) c = c << 6 | (s[(*i)++] & 0x3f);
    return c;
}

static void put_text(cp_buf *b, const cp_buf *s) {
    bool ascii = true;
    for (size_t i = 0; i < s->len; i++) ascii = ascii && s->data[i] < 0x80;
    if (ascii) {
        put_marker(b, 0x5, s->len);
        cp_buf_put(b, s->data, s->len);
        return;
    }
    cp_buf units = {0};
    for (size_t i = 0; i < s->len;) {
        uint32_t c = next_char(s->data, s->len, &i);
        if (c >= 0x10000) {
            cp_buf_be(&units, 0xd800 + ((c - 0x10000) >> 10), 2);
            cp_buf_be(&units, 0xdc00 + ((c - 0x10000) & 0x3ff), 2);
        } else {
            cp_buf_be(&units, c, 2);
        }
    }
    put_marker(b, 0x6, units.len / 2);
    cp_buf_put(b, units.data, units.len);
    cp_buf_free(&units);
}

/* An object comes before what it contains; a dictionary has all its keys before its values. */
static size_t add_node(writer *w, const cp_val *v) {
    size_t index = new_node(w);
    cp_buf head = {0};
    size_t *refs = NULL, count = 0;
    uint64_t bits;
    int log;
    switch (v->kind) {
    case CP_BOOL:
        cp_buf_u8(&head, v->b ? 0x09 : 0x08);
        break;
    case CP_INT:
        log = v->n > 0xffffffff ? 3 : v->n > 0xffff ? 2 : v->n > 0xff ? 1 : 0;
        cp_buf_u8(&head, (uint8_t)(0x10 | log));
        cp_buf_be(&head, v->n, (size_t)1 << log);
        break;
    case CP_REAL:
        memcpy(&bits, &v->r, sizeof(bits));
        cp_buf_u8(&head, 0x23);
        cp_buf_be(&head, bits, 8);
        break;
    case CP_STRING:
        put_text(&head, &v->bytes);
        break;
    case CP_DATA:
        put_marker(&head, 0x4, v->bytes.len);
        cp_buf_put(&head, v->bytes.data, v->bytes.len);
        break;
    case CP_ARRAY:
    case CP_DICT:
        put_marker(&head, v->kind == CP_ARRAY ? 0xa : 0xd, v->count);
        refs = cp_alloc(2 * v->count * sizeof(*refs));
        if (v->kind == CP_DICT) {
            for (size_t i = 0; i < v->count; i++) {
                refs[count] = new_node(w);
                cp_buf key = {0};
                put_text(&key, &v->items[i]->key);
                w->nodes[refs[count++]].head = key;
            }
        }
        for (size_t i = 0; i < v->count; i++) refs[count++] = add_node(w, v->items[i]);
        break;
    }
    w->nodes[index].head = head;
    w->nodes[index].refs = refs;
    w->nodes[index].ref_count = count;
    return index;
}

static size_t width(size_t n) { return n > 0xffff ? 4 : n > 0xff ? 2 : 1; }

void cp_plist_encode(cp_buf *out, const cp_val *v) {
    writer w = {0};
    size_t start = out->len, top = add_node(&w, v), ref_size = width(w.count);
    size_t *offsets = cp_alloc(w.count * sizeof(*offsets));
    cp_buf_str(out, MAGIC);
    for (size_t i = 0; i < w.count; i++) {
        node *n = &w.nodes[i];
        offsets[i] = out->len - start;
        cp_buf_put(out, n->head.data, n->head.len);
        for (size_t k = 0; k < n->ref_count; k++) cp_buf_be(out, n->refs[k], ref_size);
        cp_buf_free(&n->head);
        free(n->refs);
    }
    size_t table = out->len - start, offset_size = width(table);
    for (size_t i = 0; i < w.count; i++) cp_buf_be(out, offsets[i], offset_size);
    cp_buf_be(out, 0, 6);
    cp_buf_u8(out, (uint8_t)offset_size);
    cp_buf_u8(out, (uint8_t)ref_size);
    cp_buf_be(out, w.count, 8);
    cp_buf_be(out, top, 8);
    cp_buf_be(out, table, 8);
    free(offsets);
    free(w.nodes);
}
