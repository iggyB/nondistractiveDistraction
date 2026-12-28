/* Unicode dreaming machine: a sculpted face, lit by what it dreams of. See dream.h for
 * what drives it. */
#include <string.h>

#include "dream.h"
#include "gfx.h"
#include "noise.h"

static Rgb    *mist;                /* the backdrop, refreshed now and then */
static float   mist_due;
static Relief *face;                /* the sculpture, once per size */
static float  *wires;               /* scratch: circuits, refreshed a few times a second */
static int     fw, fh;
static float   first_s, first_t, heat_shown;

static void uni_dream_init(int w, int h, const Stats *s)
{
    (void)s;
    gfx_init(w, h);
    FREE(mist);
    dream_init((float)w, 2 * (float)h);
    float size = sleeper.size;
    first_s = -0.45f;
    first_t = 0.60f;
    fw = (int)(2 * 2.1f * size) + 1;
    fh = (int)(1.25f * size) + 1;
    face = renew(face, (size_t)(fw * fh), sizeof *face);
    wires = renew(wires, (size_t)(fw * fh), sizeof *wires);
    for (int y = 0; y < fh; y++)
        for (int x = 0; x < fw; x++)
            face[y * fw + x] = dream_face(first_s + (float)x / (2 * size), first_t - (float)y / size, 0.8f / size);
}

/* Slow clouds of colour, cell by cell. */
static void draw_mist(float dt)
{
    if (mist && (mist_due -= dt) > 0) {
        gfx_load(mist);
        return;
    }
    mist_due = 0.4f;
    float t = sleeper.clock * 0.05f;
    Rgb   low = mix(RGB(12, 10, 34), RGB(30, 6, 16), heat_shown), high = mix(RGB(58, 40, 112), RGB(124, 26, 44), heat_shown);

    for (int y = 0; y < gfx.h; y += 2)
        for (int x = 0; x < gfx.w; x += 2) {
            float n = noise2((float)x * 0.022f + t * (1 + 2 * heat_shown), (float)y * 0.05f, 11);
            n = 0.65f * n + 0.35f * noise2((float)x * 0.06f - t, (float)y * 0.13f + t, 23);
            Rgb   c = mix(low, high, floorf(clampf(n * 1.8f - 0.65f, 0, 1) * 7) / 7);
            for (int k = 0; k < 4; k++)
                px(x + k % 2, y + k / 2, c);
        }
    gfx_save(&mist);
}

/* The colour of all visions together, and where they are. */
static Rgb dream_light(float *x)
{
    float r = 0, g = 0, b = 0, n = 0, at = 0;
    for (int i = 0; i < sleeper.count; i++)
        for (int k = 0; k < BITS; k += 7) {
            Rgb c = dream_ink(sleeper.vision[i].bit[k].ink);
            r += (float)(c >> 16 & 255), g += (float)(c >> 8 & 255), b += (float)(c & 255);
            at += sleeper.vision[i].x;
            n++;
        }
    *x = at / n;
    return RGB((int)(r / n), (int)(g / n), (int)(b / n));
}

static void draw_sleeper(float dt)
{
    static Rgb   held;
    static float light_due;
    float size = sleeper.size, t = sleeper.clock, from_x;
    int   left = cell(2 * (sleeper.head_x + first_s * size)), top = cell(sleeper.head_y - first_t * size);
    Rgb   shine = dream_light(&from_x);

    if (!held || (light_due -= dt) <= 0) {              /* in steps: it recolours a lot */
        held = held ? mix(held, shine, 0.35f) : shine;
        light_due = 0.8f;
    }
    float side = clampf((from_x - sleeper.head_x - 0.5f * size) / sleeper.w, -0.5f, 0.5f) + 0.55f * sinf(t * 0.21f);
    float lx = 0.8f * side, ly = -0.78f, lz = 0.50f, len = sqrtf(lx * lx + ly * ly + lz * lz);
    Rgb   warm = mix(held, RGB(255, 250, 240), 0.45f), cold = mix(RGB(60, 70, 140), RGB(150, 40, 50), heat_shown);

    lx /= len, ly /= len, lz /= len;
    bool refresh = (int)(t * 6) != (int)((t - 0.1f) * 6);
    for (int y = 0; y < fh; y++)
        for (int x = 0; x < fw; x++) {
            const Relief *r = &face[y * fw + x];
            float u = first_s + (float)x / (2 * size), v = first_t - (float)y / size;
            if (r->part == NOTHING || v < dream_blanket(u))
                continue;
            Rgb skin = r->part == PILLOW ? RGB(150, 150, 196) : r->part == LIPS ? RGB(224, 142, 150)
                     : r->part == SKULL ? RGB(92, 98, 126) : RGB(232, 218, 212);
            float b = clampf(r->nx * lx + r->ny * ly + r->nz * lz, 0, 1);
            float back = clampf(-0.8f * r->nx - 0.3f * r->ny, 0, 1);
            float shiny = r->part == PILLOW ? 0 : powf(clampf(b * 1.02f, 0, 1), 18) * (r->part == SKULL ? 0.5f : 0.35f);
            b = floorf(b * 16 + 0.5f) / 16;
            Rgb   c = dim(skin, 0.07f + 0.93f * b * b * 0.5f + 0.45f * b);
            c = RGB((c >> 16 & 255) * (warm >> 16 & 255) / 255, (c >> 8 & 255) * (warm >> 8 & 255) / 255, (c & 255) * (warm & 255) / 255);
            c = add(add(c, cold, 0.10f + 0.45f * floorf(back * 8) / 8), warm, floorf(shiny * 10) / 10);
            if (r->part == SEAM || r->part == LASHES)
                c = dim(c, r->part == SEAM ? 0.38f : 0.22f);
            if (r->part == SKULL) {
                if (refresh)
                    wires[y * fw + x] = floorf(dream_circuit(u, v) * 9) / 9;
                if (wires[y * fw + x] > 0)
                    c = mix(c, mix(RGB(70, 220, 255), RGB(255, 170, 60), heat_shown), wires[y * fw + x]);
            }
            /* The eye under its lid; it glows when the disk is busy. */
            float e = (v - 0.285f - 0.038f * sleeper.eye) / 0.034f, f = (u - 0.485f) / 0.026f, d = e * e + f * f;
            if (d < 2 && r->part != LASHES)
                c = add(c, mix(RGB(120, 110, 100), RGB(255, 200, 80), clampf(sleeper.rem * 2, 0, 1)), (0.30f + 0.8f * sleeper.rem) * (1 - d / 2));
            px(left + x, top + y, c);
        }
    if (sleeper.rem > 0.05f)
        glow(cell(2 * (sleeper.head_x + 0.485f * size)), cell(sleeper.head_y - 0.285f * size), 0.16f * size, RGB(255, 180, 70), 0.4f * sleeper.rem);
}

static void draw_bed(void)
{
    static const Rgb patch[] = { RGB(82, 92, 176), RGB(132, 82, 160), RGB(60, 122, 168), RGB(172, 100, 130), RGB(98, 82, 140) };
    float size = sleeper.size, light = 0.55f + 0.10f * sinf(sleeper.clock * 0.21f);

    for (int x = 0; x < gfx.w; x++) {
        float u = ((float)x / 2 - sleeper.head_x) / size, edge = dream_blanket(u);
        float slope = clampf((dream_blanket(u + 0.05f) - dream_blanket(u - 0.05f)) * 4, -1.5f, 1.5f);
        int   from = clampi(cell(sleeper.head_y + 0.52f * size), 0, gfx.h);
        if (edge > -1)
            from = clampi(cell(sleeper.head_y - edge * size), 0, from);
        for (int y = from; y < gfx.h; y++) {
            float v = (sleeper.head_y - (float)y) / size, in = edge - v;
            if (edge < -1 || in < 0) {                              /* the sheet */
                float fold = noise2(u * 9 + v * 6, v * 5, 71);
                px(x, y, dim(RGB(96, 98, 150), 0.25f + 0.35f * floorf(fold * 8) / 8));
                continue;
            }
            float bend = u + 0.25f * in;
            int   i = cell(bend * 6), j = cell(in * 7.5f);
            float a = bend * 6 - (float)i, b = in * 7.5f - (float)j;
            float puff = 1 - 0.45f * (fabsf(a - 0.5f) + fabsf(b - 0.5f));
            Rgb   c = dim(patch[(int)(hash(i, j) * 4.99f)], light * puff * clampf(1.15f - 0.9f * in - 0.25f * slope, 0.35f, 1.5f));
            if (in < 1.6f / size)
                c = mix(c, RGB(224, 220, 236), 0.6f);               /* turned down */
            else if ((i + j) % 3 == 0 && fabsf(a - 0.5f) + fabsf(b - 0.5f) < 0.22f)
                c = mix(c, RGB(250, 230, 170), 0.45f);
            px(x, y, c);
        }
    }
}

static void draw_visions(void)
{
    for (int i = 0; i < MAX_DREAMS; i++) {
        const Vision *v = &sleeper.vision[i];
        if (v->y < -20)
            continue;
        Rgb hue = dream_ink(v->bit[BITS / 9].ink);
        glow(cell(2 * v->x), cell(v->y), 13, hue, 0.16f);
        for (int k = BITS - 1; k >= 0; k--) {
            const Bit *b = &v->bit[k];
            Rgb c = dream_ink(b->ink);
            if (!b->home) {
                dot(cell(2 * b->x), cell(2 * b->y), mix(c, RGB(255, 255, 255), 0.25f));
                continue;
            }
            /* Settled specks close up into a picture; light wanders over it. */
            float gleam = 0.84f + 0.16f * sinf((b->x + b->y) * 0.35f - sleeper.clock * 1.5f);
            int   x = cell(2 * b->x + 0.5f), y = cell(b->y + 0.5f);
            c = dim(c, floorf(gleam * 10 + 0.5f) / 10);
            px(x, y, c), px(x + 1, y, c);
        }
    }
    for (int i = 0; i < MAX_IDEAS; i++) {
        const Idea *d = &sleeper.idea[i];
        if (!d->alive)
            continue;
        glow(cell(2 * d->x), cell(d->y), 3, RGB(255, 220, 120), 0.8f);
        px(cell(2 * d->x), cell(d->y), RGB(255, 252, 230));
        for (int k = 1; k < 10; k++)
            dot(cell(2 * (d->x - d->vx * 0.03f * (float)k)), cell(2 * (d->y - d->vy * 0.03f * (float)k)), dim(RGB(255, 220, 130), 1 - 0.08f * (float)k));
    }
}

static void uni_dream_frame(Canvas *c, const Stats *s, float dt)
{
    dream_step(s, dt);
    heat_shown = settle(heat_shown, sleeper.heat, 0.08f);
    draw_mist(dt);
    draw_sleeper(dt);
    draw_bed();
    draw_visions();
    for (int i = 0; i < MAX_WORDS; i++) {
        const Words *w = &sleeper.words[i];
        if (w->alive)
            text(cell(w->x), cell(w->y / 2), w->text, mix(RGB(255, 246, 226), RGB(110, 90, 160), w->age / 7));
    }
    gfx_present(c);
}

static void uni_dream_release(void)
{
    FREE(mist);
    FREE(face);
    FREE(wires);
    gfx_release();
}

const Theme uni_dream = { 12, uni_dream_init, uni_dream_frame, uni_dream_release };
