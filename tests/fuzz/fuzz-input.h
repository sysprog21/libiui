/*
 * Input decoding shared by the fuzz harnesses
 *
 * A harness reads its arguments from the fuzz input one at a time; a reader
 * that runs out of bytes returns zeros, so every input is a complete script.
 * Numbers come from a few kinds of source on purpose: raw bit patterns (NaN,
 * infinities, denormals), a table of the extremes that break arithmetic, and
 * small values around a 64 by 48 screen, where most of the drawing happens.
 *
 * A harness may read several values in one argument list. The fuzz build is
 * clang's, which evaluates arguments left to right, and the seed corpora are
 * decoded that way; a crash input replays under the same build.
 */

#ifndef FUZZ_INPUT_H
#define FUZZ_INPUT_H

#include <limits.h>
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

typedef struct {
    const uint8_t *p;
    size_t n;
} fz_in;

static inline uint8_t fz_u8(fz_in *in)
{
    if (in->n == 0)
        return 0;
    in->n--;
    return *in->p++;
}

static inline uint32_t fz_u32(fz_in *in)
{
    uint32_t v = 0;
    for (int i = 0; i < 4; i++)
        v = v << 8 | fz_u8(in);
    return v;
}

static inline uint64_t fz_u64(fz_in *in)
{
    uint64_t v = (uint64_t) fz_u32(in) << 32;
    return v | fz_u32(in);
}

static inline size_t fz_left(const fz_in *in)
{
    return in->n;
}

/* A float: a bit pattern, an extreme, or a small value near the screen */
static inline float fz_float(fz_in *in)
{
    static const float extreme[] = {
        0.f,          -0.f,       1.f,       -1.f,          0.5f,
        63.5f,        64.f,       1048575.f, 1048576.f,     1048577.f,
        -1048576.f,   1e9f,       -1e9f,     2147483648.f,  -2147483904.f,
        4294967296.f, 1e30f,      -1e30f,    3.4028235e38f, -3.4028235e38f,
        1e-30f,       1e-45f,     INFINITY,  -INFINITY,     NAN,
        3.14159265f,  6.2831853f, 6.2830f,   1e7f,          -65536.f,
    };
    uint8_t kind = fz_u8(in);
    switch (kind & 7) {
    case 0: {
        uint32_t bits = fz_u32(in);
        float f;
        memcpy(&f, &bits, sizeof(f));
        return f;
    }
    case 1:
        return extreme[fz_u8(in) % (sizeof(extreme) / sizeof(extreme[0]))];
    case 2:
        return (float) (int8_t) fz_u8(in);
    default:
        return (float) fz_u8(in) * 0.5f - 16.f;
    }
}

/* An int: a bit pattern, an extreme, or a small value near the screen */
static inline int fz_int(fz_in *in)
{
    static const int extreme[] = {
        INT_MIN, INT_MIN + 1, -65536, -1,    0,           1,
        63,      64,          65535,  65536, INT_MAX - 1, INT_MAX,
    };
    uint8_t kind = fz_u8(in);
    switch (kind & 3) {
    case 0:
        return (int) fz_u32(in);
    case 1:
        return extreme[fz_u8(in) % (sizeof(extreme) / sizeof(extreme[0]))];
    default:
        return (int) fz_u8(in) - 16;
    }
}

#endif /* FUZZ_INPUT_H */
