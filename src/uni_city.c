/* Unicode night city. As in the ASCII version, a tower is a core, lit windows are
 * its load, and traffic is network traffic; here with varied architecture,
 * vehicles, a sky that glows with total load, and the real phase of the moon. Lit
 * windows in the distance are memory in use, and trains are disk traffic. */
#include <limits.h>
#include <stdio.h>

#include "gfx.h"
#include "noise.h"
#include "traffic.h"

#define MIN_SLOT 4          /* cells per tower, with its gap */
#define STREET 16           /* pixels: pavement, lane, divider, lane, railway */
#define TRACK 12            /* first row of the railway in it */
#define GLOW_STEP 0.1f      /* the backdrop is repainted only when the glow changes */

typedef struct {
    int    x, w, top, tip;              /* tip: highest point of the roof */
    int    cols, rows, wx, wy;          /* window grid and its first window */
    int    style, roof;
    int    first_core, ncores;
    Rgb    wall;
    float *threshold;                   /* a window is lit when load exceeds this */
    Rgb   *tint;
    float  phase;
} Tower;

typedef struct { int x, y; float phase; Rgb colour; } Star;

typedef struct {
    const char *art[4];
    int  len;                           /* cells; the art is twice as wide */
    bool heavy;
    Rgb  body;                          /* NO_COLOUR: any */
} Vehicle;

/* b body, w glass, g cargo, d dark cargo, k wheel, h headlight, t tail light,
 * y roof sign, 1 and 2 flashing lights. Facing right. */
static const Vehicle vehicle[] = {
    { { "....bbbb....",                 /* saloon */
        "..bbwwwwb...",
        "ttbbbbbbbbhh",
        "bbkkbbbbkkbb" }, 6, false, NO_COLOUR },
    { { "............",                 /* sports car */
        "....wwww....",
        "ttbbbbbbbbhh",
        "bbkkbbbbkkbb" }, 6, false, NO_COLOUR },
    { { "bbbbbbbb..",                   /* hatchback */
        "wwbbwwww..",
        "ttbbbbbbhh",
        "kkbbbbkkbb" }, 5, false, NO_COLOUR },
    { { "....yyyy....",                 /* taxi */
        "..bbwwwwb...",
        "ttbbbbbbbbhh",
        "bbkkbbbbkkbb" }, 6, false, RGB(240, 190, 40) },
    { { "..gg....",                     /* motorcycle */
        "..ggbb..",
        "ttbbbbhh",
        "kk....kk" }, 4, false, NO_COLOUR },
    { { "....1122....",                 /* police */
        "..bbwwwwb...",
        "ttbbbbbbbbhh",
        "bbkkbbbbkkbb" }, 6, false, RGB(225, 230, 240) },
    { { "bbbbbbbbbb..",                 /* van */
        "bbbbbbbbww..",
        "ttbbbbbbbbhh",
        "bbkkbbbbkkbb" }, 6, true, NO_COLOUR },
    { { "bb1122bbbb..",                 /* ambulance */
        "bbbbbbbbww..",
        "ttggggggbbhh",
        "bbkkbbbbkkbb" }, 6, true, RGB(235, 235, 235) },
    { { "bbbbbbbbbbbbbbbbbbbbbb",       /* bus */
        "wwwwbbwwwwbbwwwwbbwwww",
        "ttbbbbbbbbbbbbbbbbbbhh",
        "bbkkbbbbbbbbbbbbkkbbbb" }, 11, true, NO_COLOUR },
    { { "gggggggggggggggg..bb..",       /* lorry */
        "gggggggggggggggg..bbww",
        "ttggggggggggggggbbbbhh",
        "..kkkk........kk..kk.." }, 11, true, NO_COLOUR },
    { { "..dddddddddddd....bb..",       /* tanker */
        "gggggggggggggggg..bbww",
        "ttddddddddddddddbbbbhh",
        "..kkkk........kk..kk.." }, 11, true, NO_COLOUR },
};
#define NVEHICLES ((int)(sizeof vehicle / sizeof *vehicle))

static const Rgb paint[] = {
    RGB(196, 62, 58), RGB(66, 118, 196), RGB(210, 210, 214), RGB(74, 150, 104),
    RGB(150, 96, 170), RGB(222, 140, 62), RGB(98, 108, 124), RGB(70, 170, 180),
};
static const Rgb walls[] = {
    RGB(44, 52, 76), RGB(74, 48, 48), RGB(58, 58, 66), RGB(38, 64, 74),
    RGB(76, 66, 52), RGB(56, 46, 78), RGB(36, 42, 58), RGB(66, 58, 60),
};
static const Rgb lights[] = {
    RGB(255, 214, 130), RGB(255, 196, 104), RGB(255, 236, 186), RGB(255, 222, 150),
    RGB(204, 226, 255), RGB(255, 176, 96),  RGB(160, 200, 255),
};
/* Window width, height, and horizontal and vertical spacing. */
static const int window[][4] = {
    { 1, 1, 2, 2 }, { 2, 1, 3, 2 }, { 1, 2, 2, 3 }, { 1, 1, 1, 2 }, { 2, 2, 3, 3 },
};
enum { FLAT, STEPPED, SPIRE, SLANTED, DOME, WATER_TOWER, MASTS, GARDEN, NROOFS };

static int    W, ground;                /* ground: first pixel row of the street */
static int    ntower;
static bool   numbered;
static Tower *tower;
static float *thresholds;
static Rgb   *tints;
static Star  *star;
static int    nstar;
/* The scene in layers, each W wide and joined end to start, so that the camera can
 * pan along it forever. See-through pixels are NO_COLOUR. */
static Rgb   *sky, *far, *near;
static float  backdrop_glow, backdrop_mem;
static int    pan, lift, max_lift;      /* camera position, in pixels */
static int    sky_moon, sky_lift;       /* what the sky picture shows */
static Lane   right, left, rail;
static float  clock_, plane_x, plane_y, meteor_age, meteor_x, meteor_y;

#define PICK(array) ((array)[rndi((int)(sizeof(array) / sizeof *(array)))])

static void city_init(int w, int h, const Stats *s)
{
    gfx_init(w, h);
    W = gfx.w;
    max_lift = clampi(gfx.h / 12, 0, 8) * 2;    /* even: cars stay on whole cells */
    ground = gfx.h - STREET - max_lift;         /* room for towers at the highest lift */
    clock_ = 0;
    right.n = left.n = rail.n = 0;
    right.gap = left.gap = rail.gap = 0;
    plane_x = -1;
    meteor_age = 9;
    backdrop_glow = backdrop_mem = -1;

    int above = ground > 0 ? ground : 0, total = 0;

    ntower = clampi(s->ncores, 1, w / MIN_SLOT > 0 ? w / MIN_SLOT : 1);
    numbered = ntower == s->ncores;
    tower = renew(tower, (size_t)ntower, sizeof *tower);
    int last_roof = -1;
    for (int i = 0; i < ntower; i++) {
        Tower *t = &tower[i];
        int x0 = i * W / ntower, slot = (i + 1) * W / ntower - x0;

        t->w = clampi(slot - 1 - rndi(slot / 5 + 1), 3, 40);
        t->x = x0 + (slot - t->w) / 2;
        t->top = ground - clampi((int)((float)above * rndf(0.34f, 0.80f)), 8, 130);
        t->wall = PICK(walls);
        do
            t->roof = rndi(NROOFS);
        while (t->roof == last_roof);
        last_roof = t->roof;
        t->phase = rndf(0, 1);
        t->style = rndi((int)(sizeof window / sizeof *window));
        if (window[t->style][0] > t->w - 2)
            t->style = 0;

        const int *g = window[t->style];
        t->cols = (t->w - 2 - g[0]) / g[2] + 1;
        t->rows = (ground - 4 - (t->top + 2) - g[1]) / g[3] + 1;
        t->cols = t->cols > 0 ? t->cols : 0;
        t->rows = t->rows > 0 ? t->rows : 0;
        t->wx = t->x + (t->w - ((t->cols - 1) * g[2] + g[0])) / 2;
        t->wy = t->top + 2;
        t->first_core = i * s->ncores / ntower;
        t->ncores = (i + 1) * s->ncores / ntower - t->first_core;
        total += t->cols * t->rows;
    }

    /* As in the ASCII city: an even spread of thresholds in random order. */
    thresholds = renew(thresholds, (size_t)total, sizeof *thresholds);
    tints = renew(tints, (size_t)total, sizeof *tints);
    int used = 0;
    for (int i = 0; i < ntower; i++) {
        Tower *t = &tower[i];
        int    n = t->cols * t->rows;
        t->threshold = thresholds + used;
        t->tint = tints + used;
        used += n;
        for (int k = 0; k < n; k++) {
            int j = rndi(k + 1);
            t->threshold[k] = t->threshold[j];
            t->threshold[j] = ((float)k + 0.5f) / (float)n;
            t->tint[k] = PICK(lights);
        }
    }

    nstar = W * above / 130;
    star = renew(star, (size_t)nstar, sizeof *star);
    for (int i = 0; i < nstar; i++) {
        static const Rgb c[] = { RGB(150, 160, 190), RGB(220, 225, 255), RGB(255, 220, 190),
                                 RGB(110, 120, 150), RGB(130, 140, 170) };
        star[i] = (Star){ rndi(2 * w), rndi(2 * above), rndf(0, 30), PICK(c) };
    }
}

/* ---- Backdrop: everything that stands still ------------------------------ */

static void solid(int x, int y, Rgb c)
{
    px(wrap(x, W), y, c);
}

static void solid_box(int x, int y, int w, int h, Rgb c)
{
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++)
            solid(x + i, y + j, c);
}

static void paint_roof(Tower *t)
{
    int x = t->x, w = t->w, y = t->top, mid = x + w / 2;
    Rgb c = dim(t->wall, 0.85f), metal = RGB(96, 100, 114);

    t->tip = y;
    switch (t->roof) {
    case STEPPED:
    case SPIRE:
        solid_box(x + w / 6, y - 2, w - 2 * (w / 6), 2, t->wall);
        solid_box(x + w / 3, y - 4, w - 2 * (w / 3), 2, c);
        t->tip = y - 4;
        if (t->roof == SPIRE) {
            solid_box(mid, y - 10, 1, 6, metal);
            t->tip = y - 10;
        }
        break;
    case SLANTED:
        for (int i = 0; i < w; i++) {
            int rise = (i + 1) * 5 / w;
            solid_box(x + i, y - rise, 1, rise, i % 2 ? c : t->wall);
        }
        t->tip = y - 5;
        break;
    case DOME:
        for (int i = 0; i < w; i++) {
            float u = 2 * ((float)i + 0.5f) / (float)w - 1;
            int   rise = (int)(sqrtf(1 - u * u) * 4.5f);
            solid_box(x + i, y - rise, 1, rise, mix(RGB(70, 110, 104), t->wall, (u + 1) / 2));
        }
        solid_box(mid, y - 6, 1, 2, metal);
        t->tip = y - 6;
        break;
    case WATER_TOWER:
        solid_box(mid - 2, y - 5, 4, 3, RGB(104, 78, 58));
        solid_box(mid - 1, y - 6, 2, 1, RGB(80, 60, 48));
        solid(mid - 2, y - 2, metal), solid(mid + 1, y - 2, metal);
        solid(mid - 2, y - 1, metal), solid(mid + 1, y - 1, metal);
        t->tip = y - 6;
        break;
    case MASTS:
        solid_box(x + 1, y - 4, 1, 4, metal);
        solid_box(mid, y - 7, 1, 7, metal);
        solid_box(mid - 1, y - 5, 3, 1, metal);
        t->tip = y - 7;
        break;
    case GARDEN:
        for (int i = 1; i < w - 1; i++) {
            int rise = 1 + (int)(hash(x + i, 5) * 2.6f);
            solid_box(x + i, y - rise, 1, rise,
                      mix(RGB(34, 84, 52), RGB(60, 120, 62), hash(x + i, 6)));
        }
        t->tip = y - 3;
        break;
    default:
        solid_box(x, y - 1, w, 1, dim(t->wall, 1.0f));
        solid_box(x + w / 4, y - 2, w / 3, 1, c);
        t->tip = y - 2;
    }
}

static void paint_tower(Tower *t)
{
    const int *g = window[t->style];
    Rgb unlit = dim(t->wall, 0.55f);

    for (int y = t->top; y < ground; y++) {
        float up = (float)(ground - y) / (float)(ground - t->top);
        for (int i = 0; i < t->w; i++) {
            Rgb c = mix(mix(t->wall, RGB(120, 92, 70), 0.16f), t->wall, up);
            if (i == 0)
                c = mix(c, RGB(170, 180, 210), 0.22f);
            else if (i == t->w - 1)
                c = dim(c, 0.6f);
            solid(t->x + i, y, c);
        }
    }
    for (int k = 0; k < t->cols * t->rows; k++)
        box(t->wx + k % t->cols * g[2], t->wy + k / t->cols * g[3], g[0], g[1], unlit);
    paint_roof(t);
}

static void paint_far_skyline(int layer, Rgb colour, float low, float high)
{
    for (int x = 0, i = 0; x < W; i++) {
        int w = 5 + (int)(hash(i, 300 + layer) * 14);
        int top = ground - (int)((float)ground * lerpf(low, high, hash(i, 400 + layer)));
        for (int k = 0; k < w; k++, x++)
            for (int y = top; y < ground; y++) {
                bool lit = k % 2 && y % 2 && hash(x, y + 1000 * layer) < backdrop_mem;
                solid(x, y, lit ? mix(colour, RGB(255, 200, 120), 0.42f) : colour);
            }
        if (hash(i, 500 + layer) < 0.25f)
            for (int y = top - 5; y < top; y++)
                solid(x - w / 2, y, colour);
    }
}

static void paint_street(void)
{
    for (int y = 0; y < STREET; y++)
        for (int x = 0; x < W; x++) {
            bool pavement = y < 2;
            Rgb  c = pavement ? RGB(74, 72, 80) : y >= TRACK ? RGB(48, 44, 46) : RGB(30, 31, 38);
            if (pavement && x % 8 == 0)
                c = RGB(62, 60, 68);
            if (y == 6 && x % 16 < 8)
                c = RGB(150, 140, 96);
            if (y == TRACK)
                c = RGB(84, 82, 88);
            if (y == STREET - 1)                /* rail and sleepers */
                c = x % 4 < 2 ? RGB(122, 118, 122) : RGB(96, 90, 92);
            px(x, ground + y, c);
        }

    for (int i = 0; i < ntower; i++) {          /* lamps and trees in the gaps */
        int x = tower[i].x - 1;
        if (x < 2)
            continue;
        if (i % 2) {
            solid_box(x, ground - 5, 1, 5, RGB(92, 96, 108));
            for (int y = -5; y < 2; y++) {
                int half = (y + 6) * 3 / 4;
                for (int k = -half; k <= half; k++)
                    if (on_screen(x + k, ground + y) && gfx.px[(ground + y) * W + x + k] != NO_COLOUR)
                        px_add(x + k, ground + y, RGB(255, 190, 110), 0.20f - 0.018f * (float)(y + 5)
                               - 0.08f * (float)abs(k) / (float)(half + 1));
            }
            px(x, ground - 5, RGB(255, 236, 190));
        } else {
            Rgb leaf = mix(RGB(30, 82, 48), RGB(86, 112, 46), hash(i, 71));
            solid_box(x, ground - 2, 1, 2, RGB(84, 60, 44));
            solid_box(x - 1, ground - 4, 3, 2, leaf);
            solid(x, ground - 5, mix(leaf, RGB(160, 200, 120), 0.25f));
        }
    }
}

static Rgb horizon_colour(void)
{
    return mix(RGB(48, 40, 84), RGB(214, 104, 62), backdrop_glow);
}

static void clear_layer(void)
{
    for (int i = 0; i < W * gfx.h; i++)
        gfx.px[i] = NO_COLOUR;
}

static void paint_layers(void)
{
    Rgb horizon = horizon_colour();

    clear_layer();
    paint_far_skyline(0, mix(RGB(26, 26, 52), horizon, 0.40f), 0.45f, 0.92f);
    paint_far_skyline(1, mix(RGB(18, 19, 38), horizon, 0.15f), 0.25f, 0.62f);
    gfx_save(&far);

    clear_layer();
    for (int i = 0; i < ntower; i++)
        paint_tower(&tower[i]);
    paint_street();
    gfx_save(&near);
}

/* moon_x: the moon crosses the sky, so that it does not stand still. */
static void paint_sky(int moon_x)
{
    Rgb horizon = horizon_colour();
    int last = ground + max_lift > 1 ? ground + max_lift - 1 : 1;

    for (int y = 0; y < gfx.h; y++) {
        float t = clampf((float)(y + lift) / (float)last, 0, 1);
        Rgb   c = mix(RGB(5, 7, 22), RGB(24, 22, 56), t);
        c = mix(c, horizon, t * t);
        for (int x = 0; x < W; x++)
            gfx.px[y * W + x] = c;
    }
    float r = clampf((float)ground / 9, 2.5f, 7);
    if (W >= 60 && ground >= 24)
        moon(moon_x, (int)r + 3, r, 1);
    gfx_save(&sky);
}

/* Lay the two city layers over the sky. The far one slides at half the speed. */
static void compose(void)
{
    int down = max_lift - lift;             /* layers are painted for the highest lift */

    gfx_load(sky);
    for (int y = down > 0 ? down : 0; y < gfx.h; y++) {
        const Rgb *f = far + (y - down) * W, *n = near + (y - down) * W;
        int fx = wrap(pan / 2, W), nx = wrap(pan, W);
        for (int x = 0; x < W; x++) {
            Rgb c = n[nx];
            if (c == NO_COLOUR)
                c = f[fx];
            if (c != NO_COLOUR)
                gfx.px[y * W + x] = c;
            fx = fx + 1 == W ? 0 : fx + 1;
            nx = nx + 1 == W ? 0 : nx + 1;
        }
    }
}

/* The river below the street mirrors the city. */
static void draw_river(int bank)
{
    float now = floorf(clock_ * 4) / 4;

    for (int y = bank; y < gfx.h; y++) {
        int from = bank - STREET - 1 - (y - bank) * 3;
        for (int x = 0; x < W; x++) {
            int sx = clampi(x + (int)(2.4f * sinf((float)y * 2.1f + now * 2.3f + (float)x * 0.11f)), 0, W - 1);
            Rgb c = mix(from >= 0 ? gfx.px[from * W + sx] : 0, RGB(14, 22, 46), 0.5f);
            if (hash(x / 3 + (int)(now * 1.5f), y * 7 + (int)(now * 2)) > 0.975f)
                c = add(c, RGB(120, 120, 150), 0.35f);
            gfx.px[y * W + x] = c;
        }
    }
}

/* ---- Moving parts -------------------------------------------------------- */

static void sky_dot(int x, int y, Rgb c)        /* dot coordinates; behind towers */
{
    int row = y / 2 - (max_lift - lift);
    if (x < 0 || x >= W || y < 0 || y / 2 >= ground + max_lift - lift)
        return;
    for (int i = x & ~1; row >= 0 && i <= (x | 1); i++)
        for (int j = row & ~1; j <= (row | 1); j++)
            if (near[j * W + wrap(i + pan, W)] != NO_COLOUR || far[j * W + wrap(i + pan / 2, W)] != NO_COLOUR)
                return;
    dot(x, y, c);
}

static void draw_sky(float dt)
{
    for (int i = 0; i < nstar; i++) {
        float p = fmodf(clock_ + star[i].phase, 30);
        sky_dot(wrap(star[i].x - (int)(clock_ * 0.4f), W), star[i].y, p < 0.3f ? RGB(255, 255, 255) : star[i].colour);
    }

    if (plane_x < 0) {                          /* an airliner now and then */
        if (rndf(0, 1) < dt / 25) {
            plane_x = 0;
            plane_y = rndf(4, (float)ground * 0.5f);
        }
    } else {
        plane_x += 7 * dt;
        int x = (int)plane_x, y = (int)plane_y;
        for (int i = 0; i < 5; i++)
            sky_dot(x + i, y, RGB(190, 196, 210));
        sky_dot(x, y - 1, RGB(190, 196, 210));
        if (fmodf(clock_, 1) < 0.3f)
            sky_dot(x + 2, y + 1, RGB(255, 70, 60));
        if (plane_x > (float)W)
            plane_x = -1;
    }

    meteor_age += dt;                           /* and a shooting star */
    if (meteor_age > 1 && rndf(0, 1) < dt / 30) {
        meteor_age = 0;
        meteor_x = rndf(0, (float)W * 0.8f);
        meteor_y = rndf(0, (float)ground * 0.5f);
    }
    if (meteor_age < 0.7f)
        for (int i = 0; i < 9; i++)
            sky_dot((int)(meteor_x + meteor_age * 70) - 2 * i,
                    (int)(meteor_y + meteor_age * 34) - i,
                    dim(RGB(255, 250, 230), 1 - (float)i / 10));
}

/* dx, dy: from the position in the layer to the screen. */
static void draw_tower(const Tower *t, int dx, int dy, float load)
{
    const int *g = window[t->style];
    int   n = t->cols * t->rows, mid = t->x + t->w / 2 + dx;
    float hot = clampf((load - 0.8f) * 2.5f, 0, 0.45f);

    for (int k = 0; k < n; k++) {
        float on = clampf((load - t->threshold[k]) * (float)n + 0.5f, 0, 1);
        if (on <= 0)
            continue;
        Rgb c = mix(t->tint[k], RGB(255, 120, 50), hot);
        int x = t->wx + dx + k % t->cols * g[2], y = t->wy + dy + k / t->cols * g[3];
        for (int j = 0; j < g[1]; j++)
            for (int i = 0; i < g[0]; i++)
                px_mix(x + i, y + j, c, on);
    }

    if (load > 0.5f)                            /* steam from busy roofs */
        for (int k = 0; k < 4; k++) {
            float p = fmodf(clock_ * 0.4f + (float)k / 4 + t->phase, 1);
            float a = (1 - p) * (load - 0.4f) * 0.75f;
            int   x = t->x + dx + t->w / 4 + (int)(p * 5 + sinf(p * 9 + t->phase * 6));
            int   y = t->top + dy - 2 - (int)(p * 9);
            for (int i = 0; i < 2 + (int)(p * 3); i++)
                px_mix(x + i, y, RGB(170, 174, 196), a);
        }
    if (load > 0.9f && fmodf(clock_ + t->phase, 1) < 0.5f) {
        glow(mid, t->tip + dy - 1, 3, RGB(255, 40, 30), 0.7f);
        px(mid, t->tip + dy - 1, RGB(255, 90, 70));
    }

    if (numbered && ground >= 2) {
        char num[12];
        int  len = snprintf(num, sizeof num, "%d", t->first_core);
        if (2 * len <= t->w)
            text(cell((float)(mid + 1 - len) / 2), (ground + dy) / 2 - 1, num, RGB(150, 150, 168));
    }
}

static void drive(Lane *l, float level, float dt)
{
    if (!lane_move(l, level, dt, W / 2))
        return;
    bool heavy = rndf(0, 1) < 0.08f + 0.5f * level;
    int  type;
    do                                          /* taxis, police and so on are rarer */
        type = rndi(NVEHICLES);
    while (vehicle[type].heavy != heavy || (vehicle[type].body != NO_COLOUR && rndi(3)));
    Rgb c = vehicle[type].body;
    lane_add(l, level, (Car){ .type = type, .len = vehicle[type].len,
                              .colour = c == NO_COLOUR ? PICK(paint) : c });
}

static Rgb car_key(char ch, const void *ctx)
{
    const Car *car = ctx;
    bool flash = fmodf(clock_ * 2.5f, 1) < 0.5f;
    switch (ch) {
    case 'b': return car->colour;
    case 'w': return RGB(120, 160, 190);
    case 'g': return vehicle[car->type].heavy ? RGB(186, 178, 166) : RGB(60, 60, 72);
    case 'd': return RGB(140, 136, 130);
    case 'k': return RGB(8, 8, 10);
    case 'h': return RGB(255, 250, 215);
    case 't': return RGB(255, 40, 40);
    case 'y': return RGB(255, 246, 190);
    case '1': return flash ? RGB(255, 50, 50) : RGB(70, 16, 20);
    case '2': return flash ? RGB(20, 26, 80) : RGB(80, 120, 255);
    }
    return NO_COLOUR;
}

/* Cars move in whole cells, so that each half cell keeps its own colour. */
static void draw_lane(const Lane *l, int y, bool to_right)
{
    for (int i = 0; i < l->n; i++) {
        const Car *car = &l->car[i];
        int w = 2 * car->len;
        int x = 2 * cell(car->x);
        if (!to_right)
            x = W - w - x;

        for (int k = 0; k < 8; k++) {           /* headlight beam */
            int bx = to_right ? x + w + k : x - 1 - k;
            for (int j = 2; j < 4; j++)
                px_add(bx, y + j, RGB(255, 240, 180), 0.36f - 0.09f * (float)(k / 2));
        }
        sprite(x, y, vehicle[car->type].art, w, 4, !to_right, car_key, car);
    }
}

/* Rolling stock, facing right, wheels on the rail. Six cells each, and the engine. */
#define WAGON 6
static const char *const wagon_art[][4] = {
    { "bbbbbbbbbbb.", "bwwbwwbwwbb.", "bbbbbbbbbbb-", ".kk.....kk.." },     /* coach */
    { ".ggggggggg..", "ggggggggggg.", "dgggggggggd-", ".kk.....kk.." },     /* tank */
    { "bbbbb.ggggg.", "bbbbb.ggggg.", "ddddddddddd-", ".kk.....kk.." },     /* containers */
    { "..k.kkk.kk..", "dkkkkkkkkkd.", "ddddddddddd-", ".kk.....kk.." },     /* coal */
};
static const char *const engine_art[4] =
    { "rrrrrrrrr...", "rrwrrrrwwrr.", "yyyyyyyyyyyh", ".kk.kk..kk.." };

static Rgb train_key(char ch, const void *ctx)
{
    static const Rgb body[] = { RGB(60, 110, 170), RGB(170, 90, 50), RGB(70, 130, 90), RGB(150, 60, 80) };
    int id = *(const int *)ctx;
    switch (ch) {
    case 'b': return body[id % 4];
    case 'g': return id % 3 ? RGB(150, 152, 160) : RGB(196, 150, 60);
    case 'w': return RGB(255, 226, 150);
    case 'd': return RGB(84, 80, 88);
    case 'k': return RGB(20, 20, 24);
    case '-': return RGB(100, 96, 100);
    case 'r': return RGB(200, 54, 48);
    case 'y': return RGB(224, 200, 90);
    case 'h': return RGB(255, 250, 215);
    }
    return NO_COLOUR;
}

static void draw_trains(float level, float dt, int y)
{
    if (lane_move(&rail, level, dt, W / 2)) {
        int wagons = 1 + (int)(level * 8) + rndi(2);
        lane_add(&rail, level, (Car){ .type = rndi(1000), .len = WAGON * (wagons + 1) });
        rail.gap += lerpf(60, 6, level);
    }
    for (int i = 0; i < rail.n; i++) {
        const Car *t = &rail.car[i];
        int x = 2 * cell(t->x), wagons = t->len / WAGON - 1;
        for (int n = 0; n < wagons; n++) {
            int id = (int)(hash(t->type, n) * 1000);
            /* Mostly one kind of wagon per train. */
            int kind = (int)(hash(t->type, id % 4 ? 99 : 100 + n) * 4);
            sprite(x + 2 * WAGON * n, y, wagon_art[kind], 2 * WAGON, 4, false, train_key, &id);
        }
        sprite(x + 2 * WAGON * wagons, y, engine_art, 2 * WAGON, 4, false, train_key, &t->type);
        for (int k = 0; k < 10; k++)
            px_add(x + 2 * t->len + k, y + 2, RGB(255, 240, 180), 0.40f - 0.04f * (float)k);
    }
}

static void city_frame(Canvas *c, const Stats *s, float dt)
{
    clock_ += dt;
    pan = (int)(clock_ * 1.3f);
    lift = 2 * bounce(clock_ / 8, max_lift / 2);

    float glowing = settle(backdrop_glow, s->heat, GLOW_STEP);
    float used = settle(backdrop_mem, s->full, 0.04f);
    int   room = 40, moon_x = W + room - wrap((int)(clock_ * 0.9f) + W / 5, W + 2 * room);
    if (glowing != backdrop_glow || used != backdrop_mem) {
        backdrop_glow = glowing;
        backdrop_mem = used;
        paint_layers();
        sky_moon = INT_MIN;
    }
    if (moon_x != sky_moon || lift != sky_lift) {
        sky_moon = moon_x;
        sky_lift = lift;
        paint_sky(moon_x);
    }
    compose();
    draw_sky(dt);

    int dy = max_lift - lift, street = ground + dy;
    for (int i = 0; i < ntower; i++) {
        const Tower *t = &tower[i];
        float load = 0;
        for (int k = 0; k < t->ncores; k++)
            load += s->core[t->first_core + k];
        load /= (float)t->ncores;
        int x = wrap(t->x - pan, W);
        draw_tower(t, x - t->x, dy, load);
        if (x + t->w > W)                       /* the ring's end is its start */
            draw_tower(t, x - t->x - W, dy, load);
    }
    draw_river(street + STREET);
    drive(&right, s->down, dt);
    drive(&left, s->up, dt);
    draw_lane(&right, street + 2, true);
    draw_lane(&left, street + 8, false);
    draw_trains(s->disk, dt, street + TRACK);
    gfx_present(c);
}

static void city_release(void)
{
    FREE(tower);
    FREE(thresholds);
    FREE(tints);
    FREE(star);
    FREE(sky);
    FREE(far);
    FREE(near);
    gfx_release();
}

const Theme uni_city = { 10, city_init, city_frame, city_release };
