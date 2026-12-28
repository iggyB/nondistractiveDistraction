/* Pixel drawing for the Unicode themes. Every character cell holds 2 x 2 pixels,
 * shown with quadrant blocks, so a pixel is twice as tall as it is wide. Dots
 * (Braille, 2 x 4 per cell) and text go on top. */
#ifndef GFX_H
#define GFX_H

#include "theme.h"

typedef uint32_t Rgb;       /* 0xRRGGBB */
#define RGB(r, g, b) ((Rgb)(r) << 16 | (Rgb)(g) << 8 | (Rgb)(b))

typedef struct {
    int  w, h;              /* pixels: twice the columns, twice the rows */
    Rgb *px;
} Gfx;

extern Gfx gfx;

void gfx_init(int cols, int rows);
void gfx_release(void);
void gfx_save(Rgb **copy);          /* keep the current picture as a backdrop ... */
void gfx_load(const Rgb *copy);     /* ... and start a frame from it */
void gfx_present(Canvas *c);        /* convert to characters; clears dots and text */

/* Blend from a (t = 0) to b (t = 1). */
static inline Rgb mix(Rgb a, Rgb b, float t)
{
    uint32_t k = t <= 0 ? 0 : t >= 1 ? 256 : (uint32_t)(t * 256);
    uint32_t rb = ((a & 0xff00ff) * (256 - k) + (b & 0xff00ff) * k) >> 8;
    uint32_t g  = ((a & 0x00ff00) * (256 - k) + (b & 0x00ff00) * k) >> 8;
    return (rb & 0xff00ff) | (g & 0x00ff00);
}

/* Brighten a by colour b. */
static inline Rgb add(Rgb a, Rgb b, float t)
{
    Rgb out = 0;
    for (int s = 0; s <= 16; s += 8) {
        int v = (int)(a >> s & 0xff) + (int)((float)(b >> s & 0xff) * t);
        out |= (Rgb)(v > 255 ? 255 : v) << s;
    }
    return out;
}

static inline Rgb dim(Rgb c, float t)
{
    return mix(0, c, t);
}

static inline bool on_screen(int x, int y)
{
    return x >= 0 && y >= 0 && x < gfx.w && y < gfx.h;
}

static inline void px(int x, int y, Rgb c)
{
    if (on_screen(x, y))
        gfx.px[y * gfx.w + x] = c;
}

static inline void px_mix(int x, int y, Rgb c, float t)
{
    if (on_screen(x, y))
        gfx.px[y * gfx.w + x] = mix(gfx.px[y * gfx.w + x], c, t);
}

static inline void px_add(int x, int y, Rgb c, float t)
{
    if (on_screen(x, y))
        gfx.px[y * gfx.w + x] = add(gfx.px[y * gfx.w + x], c, t);
}

void box(int x, int y, int w, int h, Rgb c);

/* Soft round light; r in pixel heights. */
void glow(int cx, int cy, float r, Rgb c, float strength);

/* The moon in its current real phase; r in pixel heights. */
void moon(int cx, int cy, float r, float strength);

/* Dot at 2 per column, 4 per row. The last colour drawn in a cell wins. */
void dot(int x, int y, Rgb c);

/* A dot that only shows where the whole cell has the colour of the sky. */
void dot_behind(int x, int y, Rgb c, Rgb sky);

/* Character at a cell position. */
void glyph(int col, int row, uint32_t ch, Rgb c);
void text(int col, int row, const char *s, Rgb c);

/* Pixel art: rows of `w` characters. key maps a character to a colour; '.' and
 * characters mapped to NO_COLOUR are transparent. flip mirrors left to right. */
#define NO_COLOUR 0xffffffffu
void sprite(int x, int y, const char *const *rows, int w, int h, bool flip,
            Rgb (*key)(char ch, const void *ctx), const void *ctx);

#endif
