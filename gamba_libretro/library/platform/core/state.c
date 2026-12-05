#include <stdlib.h>
#include <string.h>

#include "gamba/state.h"

bool state_saving(const state_t *s)
{
    return s->saving;
}

void state_bytes(state_t *s, void *data, size_t n)
{
    if (!s->ok)
        return;
    if (s->saving) {
        if (s->n + n > s->cap) {
            size_t cap = (s->n + n) * 2 + 4096;
            uint8_t *p = realloc(s->p, cap);
            if (!p) {
                s->ok = false;
                return;
            }
            s->p = p;
            s->cap = cap;
        }
        memcpy(s->p + s->n, data, n);
    } else if (s->n + n > s->cap) {
        s->ok = false;
        return;
    } else {
        memcpy(data, s->p + s->n, n);
    }
    s->n += n;
}

/* a block is a run of literals and then a copy from before, each length in
 * 7-bit groups, the copy's distance in 2 bytes: literals, copy - 3 + 1 (0:
 * the end), distance; so that what repeats (the pictures' flat colors, the
 * zeros of a memory) goes to a few bytes */
#define HASH_BITS 16
#define WINDOW 65535

static size_t put_len(uint8_t *d, size_t n)
{
    size_t i = 0;
    while (n >= 0x80) {
        d[i++] = (uint8_t)(n | 0x80);
        n >>= 7;
    }
    d[i++] = (uint8_t)n;
    return i;
}

static bool get_len(const uint8_t **s, const uint8_t *end, size_t *n)
{
    *n = 0;
    for (int shift = 0; *s < end && shift < 35; shift += 7) {
        uint8_t b = *(*s)++;
        *n |= (size_t)(b & 0x7f) << shift;
        if (!(b & 0x80))
            return true;
    }
    return false;
}

static uint32_t load32(const uint8_t *p)
{
    uint32_t v;
    memcpy(&v, p, 4);
    return v;
}

size_t state_pack(const uint8_t *src, size_t n, uint8_t *dst)
{
    uint32_t *table = calloc(1u << HASH_BITS, sizeof *table);
    if (!table)
        return 0;
    size_t ip = 0, anchor = 0, op = 0;
    while (ip + 4 <= n) {
        uint32_t h = (load32(src + ip) * 2654435761u) >> (32 - HASH_BITS);
        size_t ref = table[h];
        table[h] = (uint32_t)ip + 1;
        if (ref && ip - (ref - 1) <= WINDOW && load32(src + ref - 1) == load32(src + ip)) {
            size_t r = ref - 1, m = 4;
            while (ip + m < n && src[r + m] == src[ip + m])
                m++;
            op += put_len(dst + op, ip - anchor);
            memcpy(dst + op, src + anchor, ip - anchor);
            op += ip - anchor;
            op += put_len(dst + op, m - 3 + 1);
            dst[op++] = (uint8_t)(ip - r);
            dst[op++] = (uint8_t)((ip - r) >> 8);
            ip += m;
            anchor = ip;
        } else {
            ip++;
        }
    }
    op += put_len(dst + op, n - anchor);
    memcpy(dst + op, src + anchor, n - anchor);
    op += n - anchor;
    dst[op++] = 0;
    free(table);
    return op;
}

bool state_unpack(const uint8_t *src, size_t n, uint8_t *dst, size_t size)
{
    const uint8_t *end = src + n;
    size_t op = 0;
    for (;;) {
        size_t lit, copy;
        if (!get_len(&src, end, &lit) || lit > (size_t)(end - src) || lit > size - op)
            return false;
        memcpy(dst + op, src, lit);
        src += lit;
        op += lit;
        if (!get_len(&src, end, &copy))
            return false;
        if (!copy)
            return op == size;
        copy += 2;
        if (end - src < 2)
            return false;
        size_t dist = src[0] | (size_t)src[1] << 8;
        src += 2;
        if (!dist || dist > op || copy > size - op)
            return false;
        for (size_t i = 0; i < copy; i++, op++)
            dst[op] = dst[op - dist];
    }
}
