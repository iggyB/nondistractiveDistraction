#include "gfx.h"

#include <string.h>
#include <time.h>

#include "noise.h"

typedef struct {
    uint32_t ch;        /* text, or 0 */
    uint8_t  dots;      /* Braille pattern */
    Rgb      colour;
} Overlay;

/* The character last worked out for a cell, reused while its pixels stay the same. */
typedef struct {
    Rgb  px[4];
    Cell cell;
} Known;

Gfx gfx;
static Overlay *over;
static Known   *known;
static int      cols, rows;

void gfx_init(int c, int r)
{
    cols = c;
    rows = r;
    gfx.w = 2 * c;
    gfx.h = 2 * r;
    gfx.px = renew(gfx.px, (size_t)(gfx.w * gfx.h), sizeof *gfx.px);
    over = renew(over, (size_t)(c * r), sizeof *over);
    known = renew(known, (size_t)(c * r), sizeof *known);
}

void gfx_release(void)
{
    FREE(gfx.px);
    FREE(over);
    FREE(known);
}

void gfx_save(Rgb **copy)
{
    size_t n = (size_t)(gfx.w * gfx.h);
    *copy = renew(*copy, n, sizeof **copy);
    memcpy(*copy, gfx.px, n * sizeof **copy);
}

void gfx_load(const Rgb *copy)
{
    memcpy(gfx.px, copy, (size_t)(gfx.w * gfx.h) * sizeof *copy);
}

/* ---- Drawing ------------------------------------------------------------ */

void box(int x, int y, int w, int h, Rgb c)
{
    for (int j = y; j < y + h; j++)
        for (int i = x; i < x + w; i++)
            px(i, j, c);
}

void glow(int cx, int cy, float r, Rgb c, float strength)
{
    int ry = (int)r, rx = (int)(2 * r);
    for (int y = -ry; y <= ry; y++)
        for (int x = -rx; x <= rx; x++) {
            float d = sqrtf((float)(x * x) / 4 + (float)(y * y)) / r;
            if (d < 1)
                px_add(cx + x, cy + y, c, strength * (1 - d) * (1 - d));
        }
}

void moon(int cx, int cy, float r, float strength)
{
    /* Days since a known new moon, as a fraction of the lunar month. */
    double days = difftime(time(NULL), 947182440) / 86400;
    float  phase = (float)fmod(days / 29.530588853, 1);
    float  edge = cosf(6.2831853f * phase);
    int    ry = (int)r, rx = (int)(2 * r);

    glow(cx, cy, r * 2.6f, RGB(120, 130, 170), 0.35f * strength);
    for (int y = -ry; y <= ry; y++)
        for (int x = -rx; x <= rx; x++) {
            float nx = (float)x / (2 * r), ny = (float)y / r, d2 = nx * nx + ny * ny;
            if (d2 > 0.98f)
                continue;
            float limb = sqrtf(1 - ny * ny) * edge;
            bool  lit = phase < 0.5f ? nx > limb : nx < -limb;
            float crater = noise2(nx * 2.6f + 9, ny * 2.6f + 9, 40);
            Rgb   c = lit ? mix(RGB(250, 246, 225), RGB(176, 172, 165), crater * 1.3f - 0.35f)
                          : RGB(44, 48, 66);
            px_mix(cx + x, cy + y, c, strength);
        }
}

void dot_behind(int x, int y, Rgb c, Rgb sky)
{
    int px_x = x & ~1, px_y = y / 2 & ~1;
    for (int k = 0; k < 4; k++)
        if (!on_screen(px_x + k % 2, px_y + k / 2) || gfx.px[(px_y + k / 2) * gfx.w + px_x + k % 2] != sky)
            return;
    dot(x, y, c);
}

void dot(int x, int y, Rgb c)
{
    static const uint8_t bit[4][2] = { { 1, 8 }, { 2, 16 }, { 4, 32 }, { 64, 128 } };
    if (x < 0 || y < 0 || x >= 2 * cols || y >= 4 * rows)
        return;
    Overlay *o = &over[y / 4 * cols + x / 2];
    o->dots |= bit[y % 4][x % 2];
    o->colour = c;
}

void glyph(int col, int row, uint32_t ch, Rgb c)
{
    if (col < 0 || row < 0 || col >= cols || row >= rows)
        return;
    over[row * cols + col] = (Overlay){ ch, 0, c };
}

void text(int col, int row, const char *s, Rgb c)
{
    for (; *s; s++, col++)
        glyph(col, row, (unsigned char)*s, c);
}

void sprite(int x, int y, const char *const *art, int w, int h, bool flip,
            Rgb (*key)(char ch, const void *ctx), const void *ctx)
{
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) {
            char ch = art[j][flip ? w - 1 - i : i];
            Rgb  c = ch == '.' ? NO_COLOUR : key(ch, ctx);
            if (c != NO_COLOUR)
                px(x + i, y + j, c);
        }
}

/* ---- Pixels to characters ----------------------------------------------- */

/* Split four pixels into two groups. Pixel 0 is always background, so an even
 * mask covers every case. Bits: 1 top left, 2 top right, 4 bottom left,
 * 8 bottom right. */
static int split(const Rgb p[4], Rgb *fg, Rgb *bg)
{
    /* Two colours at most: exact. */
    Rgb other = p[1] != p[0] ? p[1] : p[2] != p[0] ? p[2] : p[3];
    int mask = 0;
    for (int i = 1; i < 4; i++) {
        if (p[i] == p[0])
            continue;
        if (p[i] != other) {
            mask = 0;
            break;
        }
        mask |= 1 << i;
    }
    *fg = other;
    *bg = p[0];
    if (mask)
        return mask;

    /* Otherwise the split with the least squared error, which is the one with the
     * largest sum of |group total|^2 / group size. Scaled by 12 to stay integer. */
    static const int weight[5] = { 0, 12, 6, 4, 3 };
    int c[4][3], total[3] = { 0 }, best = 0, best_score = -1, best_sum[3] = { 0 };
    for (int i = 0; i < 4; i++)
        for (int k = 0; k < 3; k++) {
            c[i][k] = (int)(p[i] >> (16 - 8 * k) & 0xff);
            total[k] += c[i][k];
        }
    for (int m = 2; m < 16; m += 2) {
        int n = (m >> 1 & 1) + (m >> 2 & 1) + (m >> 3 & 1), score = 0, sum[3];
        for (int k = 0; k < 3; k++) {
            sum[k] = (m >> 1 & 1) * c[1][k] + (m >> 2 & 1) * c[2][k] + (m >> 3 & 1) * c[3][k];
            int rest = total[k] - sum[k];
            score += sum[k] * sum[k] * weight[n] + rest * rest * weight[4 - n];
        }
        if (score > best_score) {
            best_score = score;
            best = m;
            memcpy(best_sum, sum, sizeof sum);
        }
    }
    int n = (best >> 1 & 1) + (best >> 2 & 1) + (best >> 3 & 1);
    *fg = RGB(best_sum[0] / n, best_sum[1] / n, best_sum[2] / n);
    n = 4 - n;
    *bg = RGB((total[0] - best_sum[0]) / n, (total[1] - best_sum[1]) / n,
              (total[2] - best_sum[2]) / n);
    return best;
}

static Rgb average(const Rgb p[4])
{
    Rgb out = 0;
    for (int s = 0; s <= 16; s += 8)
        out |= ((p[0] >> s & 0xff) + (p[1] >> s & 0xff) +
                (p[2] >> s & 0xff) + (p[3] >> s & 0xff)) / 4 << s;
    return out;
}

void gfx_present(Canvas *canvas)
{
    static const uint16_t block[16] = {
        ' ',    0x2598, 0x259d, 0x2580, 0x2596, 0x258c, 0x259e, 0x259b,
        0x2597, 0x259a, 0x2590, 0x259c, 0x2584, 0x2599, 0x259f, 0x2588,
    };

    for (int row = 0; row < rows; row++) {
        const Rgb *top = gfx.px + 2 * row * gfx.w, *low = top + gfx.w;
        for (int col = 0; col < cols; col++, top += 2, low += 2) {
            const Rgb p[4] = { top[0], top[1], low[0], low[1] };
            Overlay  *o = &over[row * cols + col];
            Known    *k = &known[row * cols + col];

            if (o->ch || o->dots) {
                put_bg(canvas, col, row, o->ch ? o->ch : 0x2800u + o->dots,
                       o->colour | COLOUR_RGB, average(p) | COLOUR_RGB);
                *o = (Overlay){ 0 };
                continue;
            }
            if (!k->cell.ch || memcmp(k->px, p, sizeof p) != 0) {
                Rgb fg = 0, bg = p[0];
                bool flat = p[1] == p[0] && p[2] == p[0] && p[3] == p[0];
                uint32_t ch = flat ? ' ' : block[split(p, &fg, &bg)];
                k->cell = (Cell){ ch, fg | COLOUR_RGB, bg | COLOUR_RGB };
                memcpy(k->px, p, sizeof p);
            }
            canvas->cells[row * canvas->w + col] = k->cell;
        }
    }
}
