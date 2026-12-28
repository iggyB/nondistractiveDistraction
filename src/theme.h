/* Theme interface plus small helpers shared by the themes. */
#ifndef THEME_H
#define THEME_H

#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>

#include "stats.h"
#include "term.h"

typedef struct {
    int  fps;
    /* Set up for a w x h screen. Called again after a resize, without release(). */
    void (*init)(int w, int h, const Stats *s);
    /* Draw one frame on a blank canvas; dt = seconds since the previous frame. */
    void (*frame)(Canvas *c, const Stats *s, float dt);
    /* Free everything. The theme may be started again later, with init(). */
    void (*release)(void);
} Theme;

extern const Theme theme_city, theme_mountains, theme_shooter, theme_plasma, theme_kart,
                   theme_aquarium, theme_world, theme_dungeon, theme_dream, theme_station, theme_volcano, theme_desktop, theme_earth, theme_dna;
extern const Theme uni_city, uni_mountains, uni_shooter, uni_plasma, uni_kart, uni_aquarium,
                   uni_world, uni_dungeon, uni_dream, uni_station, uni_volcano, uni_desktop, uni_earth, uni_dna;

/* ---- Helpers (the first ones are defined in util.c) ---------------------- */

void     rnd_seed(uint32_t seed);
uint32_t rnd(void);                         /* random 32-bit number */
void    *renew(void *old, size_t n, size_t size);  /* free old, return n zeroed items */
#define FREE(p) (free(p), (p) = NULL)       /* so that renew() works afterwards */

static inline float rndf(float lo, float hi)
{
    return lo + (hi - lo) * (float)(rnd() >> 8) / 16777216.0f;
}

static inline int rndi(int n)               /* 0 .. n-1 */
{
    return n > 0 ? (int)(rnd() % (uint32_t)n) : 0;
}

static inline float clampf(float v, float lo, float hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

static inline int clampi(int v, int lo, int hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

static inline float lerpf(float a, float b, float t)
{
    return a + (b - a) * t;
}

static inline int cell(float v)             /* position to cell, also below zero */
{
    int i = (int)v;                         /* faster than floorf */
    return i - ((float)i > v);
}

static inline int wrap(int v, int n)        /* v modulo n, never negative */
{
    v %= n;
    return v < 0 ? v + n : v;
}

/* Follow v in steps, moving only on a clear change. For values that recolour a
 * large part of the screen: small wobbles then cost nothing. */
static inline float settle(float held, float v, float step)
{
    return fabsf(v - held) > 0.75f * step ? step * floorf(v / step + 0.5f) : held;
}

/* ---- Keeping things moving ------------------------------------------------
 * Nothing bright may rest in one place for long: `make check` tests that. */

/* 0, 1, .. n, .. 1, 0, 1 ..., one step per unit of t. */
static inline int bounce(float t, int n)
{
    if (n <= 0)
        return 0;
    int k = (int)fmodf(t, (float)(2 * n));
    return k <= n ? k : 2 * n - k;
}

/* Position for a line of text of the given length: it slides sideways and changes
 * rows every so often. Slots 0 and 1 are never on the same row, and neither of them
 * takes a row that was just in use. */
static inline void roam(float t, int slot, int w, int h, int len, int *x, int *y)
{
    int turn = (int)(t / 20) % 6, from_edge = turn % 3;
    bool bottom = (turn + slot) % 2 == 0;

    *x = bounce(t / 1.5f + (float)(slot * (w / 3)), w - len);
    *y = clampi(bottom ? h - 1 - from_edge : from_edge, 0, h - 1);
}

#endif
