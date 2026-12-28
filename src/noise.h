/* Value noise, 0..1: the same place always gives the same value. */
#ifndef NOISE_H
#define NOISE_H

#include "theme.h"

static inline float hash(int x, int y)
{
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (float)((h ^ (h >> 16)) & 0xffff) / 65535.0f;
}

static inline float smooth(float t)
{
    return t * t * (3 - 2 * t);
}

static inline float noise1(float x, int seed)
{
    int i = cell(x);
    return lerpf(hash(i, seed), hash(i + 1, seed), x - (float)i);
}

static inline float noise2(float x, float y, int seed)
{
    int   i = cell(x), k = cell(y), j = k + seed;
    float u = smooth(x - (float)i), v = smooth(y - (float)k);
    return lerpf(lerpf(hash(i, j), hash(i + 1, j), u),
                 lerpf(hash(i, j + 1), hash(i + 1, j + 1), u), v);
}

/* Noise that closes on itself after one turn. */
static inline float around(float lon, float lat, int cells, int seed)
{
    float x = (lon - floorf(lon)) * (float)cells, y = lat * (float)cells;
    int   i = cell(x), j = cell(y);
    float u = smooth(x - (float)i), v = smooth(y - (float)j);
    int   i0 = wrap(i, cells), i1 = wrap(i + 1, cells);
    return lerpf(lerpf(hash(i0, j + seed), hash(i1, j + seed), u), lerpf(hash(i0, j + 1 + seed), hash(i1, j + 1 + seed), u), v);
}

#endif
