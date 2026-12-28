/* Unicode mountains. CPU load is the weather, download is snow or rain, upload is
 * birds, and the light follows the local time of day. The lake fills up with memory
 * in use, and its boats are disk traffic. */
#include <string.h>

#include "gfx.h"
#include "noise.h"

#define NLAYERS 4
#define MAX_BIRDS 60
#define MAX_BOLT 400
#define MAX_BOATS 14

typedef struct { float base, relief, scale, speed, haze; Rgb rock; bool snow; } Layer;
typedef struct { int x, y; float phase; Rgb colour; } Star;
typedef struct { float x, y, speed, kind; } Drop;
typedef struct { float x, y, vx, vy, phase; bool alive; } Bird;
typedef struct { float x, speed, deep; int type, id; bool alive; } Boat;   /* deep: 0..1 */

/* Heights are parts of the land area, scale is relative to the screen height,
 * speed is in pixels per second. Far to near. */
static const Layer layer[NLAYERS] = {
    { 0.44f, 0.46f, 1.30f, 0.8f, 0.52f, RGB(120, 126, 150), true  },
    { 0.26f, 0.38f, 1.00f, 1.2f, 0.28f, RGB(104, 104, 118), true  },
    { 0.14f, 0.24f, 0.80f, 2.4f, 0.12f, RGB(66, 92, 74),    false },
    { 0.05f, 0.10f, 0.70f, 4.5f, 0.00f, RGB(44, 78, 46),    false },
};

/* Sky through the day. light: how bright the land is. */
static const struct { float hour; Rgb top, horizon; float light; } sky_key[] = {
    {  0.0f, RGB(7, 11, 32),    RGB(34, 48, 92),    0.42f },
    {  5.0f, RGB(12, 16, 48),   RGB(70, 52, 98),    0.47f },
    {  6.7f, RGB(64, 76, 138),  RGB(252, 156, 112), 0.70f },
    {  8.5f, RGB(66, 126, 206), RGB(188, 214, 238), 1.00f },
    { 16.0f, RGB(58, 118, 202), RGB(202, 216, 230), 1.00f },
    { 18.2f, RGB(62, 52, 116),  RGB(252, 126, 72),  0.70f },
    { 19.8f, RGB(15, 18, 52),   RGB(78, 52, 98),    0.47f },
    { 21.5f, RGB(7, 11, 32),    RGB(34, 48, 92),    0.42f },
    { 24.0f, RGB(7, 11, 32),    RGB(34, 48, 92),    0.42f },
};

static int    W, H, shore;              /* shore: first row of the lake when it is full */
static int    water;                    /* and as it is now */
static float  held_mem;
static Boat   boat[MAX_BOATS];
static float  boat_due;
static float  scroll[NLAYERS], cloud_x, clock_, bird_due;
static int   *crest[NLAYERS];           /* top row of each layer in every column */
static Rgb   *land[NLAYERS];            /* picture of each layer, W x shore */
static int    land_at[NLAYERS];         /* scroll position of that picture */
static uint8_t *cloud;                  /* cover, 0..8, for pairs of pixels */
static int    deck;                     /* rows that can hold clouds */
static Rgb   *sky;                      /* finished sky, kept while nothing moves */
static struct { int cloud, aurora, body; bool flash; } shown_sky;  /* what it shows */
static float  held_heat, held_hour;     /* values the colours are based on */
static Rgb   *sky_row;
static Star  *star;
static int    nstar;
static Drop  *drop;
static int    ndrop;
static Bird   bird[MAX_BIRDS];
static struct { int x, y; } bolt[MAX_BOLT];
static int    bolt_len;
static float  bolt_age;

static void mountains_init(int w, int h, const Stats *s)
{
    (void)s;
    gfx_init(w, h);
    W = gfx.w;
    H = gfx.h;
    shore = H - clampi(H * 2 / 9, 1, 28);        /* at least 1, even in a one-line window */

    for (int l = 0; l < NLAYERS; l++) {
        crest[l] = renew(crest[l], (size_t)W, sizeof **crest);
        land[l] = renew(land[l], (size_t)(W * shore), sizeof **land);
        if (scroll[l] == 0)
            scroll[l] = rndf(1, 20000);
    }
    sky_row = renew(sky_row, (size_t)H, sizeof *sky_row);
    deck = shore * 55 / 100;
    sky = renew(sky, (size_t)(W * shore), sizeof *sky);
    cloud = renew(cloud, (size_t)(w * (deck + 1)), sizeof *cloud);
    held_mem = held_heat = held_hour = -9;                 /* forces everything to be drawn */

    nstar = W * H / 160;
    star = renew(star, (size_t)nstar, sizeof *star);
    for (int i = 0; i < nstar; i++) {
        float v = rndf(0.4f, 1);
        star[i] = (Star){ rndi(W), rndi(2 * H), rndf(0, 30),
                          mix(0, rndi(4) ? RGB(214, 222, 255) : RGB(255, 222, 190), v) };
    }
    ndrop = W * H / 26;
    drop = renew(drop, (size_t)ndrop, sizeof *drop);
    for (int i = 0; i < ndrop; i++)
        drop[i] = (Drop){ rndf(0, (float)W), rndf(0, 2 * (float)H), rndf(0.6f, 1.4f), rndf(0, 1) };
    for (int i = 0; i < MAX_BIRDS; i++)
        bird[i].alive = false;
    for (int i = 0; i < MAX_BOATS; i++)
        boat[i].alive = false;
    bolt_len = 0;
}

/* ---- Sky ----------------------------------------------------------------- */

static float daylight(float hour, float heat, Rgb *top, Rgb *horizon)
{
    int k = 0;
    while (hour >= sky_key[k + 1].hour && k < (int)(sizeof sky_key / sizeof *sky_key) - 2)
        k++;
    float t = (hour - sky_key[k].hour) / (sky_key[k + 1].hour - sky_key[k].hour);
    float light = lerpf(sky_key[k].light, sky_key[k + 1].light, t);

    *top = mix(sky_key[k].top, sky_key[k + 1].top, t);
    *horizon = mix(sky_key[k].horizon, sky_key[k + 1].horizon, t);
    *top = mix(*top, dim(RGB(62, 68, 80), light), heat * 0.85f);
    *horizon = mix(*horizon, dim(RGB(112, 118, 128), light), heat * 0.75f);
    return light;
}

static void make_clouds(float heat, int shift)
{
    for (int row = 0; row < deck; row++)
        for (int col = 0; col < W / 2; col++) {
            float x = (float)(2 * col - shift), y = (float)row;
            float n = 0.62f * noise2(x / 34, y / 7, 1000)
                    + 0.26f * noise2(x / 13, y / 3.2f, 3000)
                    + 0.12f * noise2(x / 5, y / 1.6f, 5000);
            float a = (n - lerpf(0.66f, 0.18f, heat) - 0.3f * y / (float)deck) * 3.6f;
            cloud[row * W / 2 + col] = (uint8_t)(clampf(a, 0, 1) * 8);
        }
}

static void draw_stars(float light)
{
    float night = clampf((0.60f - light) / 0.14f, 0, 1);

    for (int i = 0; i < nstar && night > 0; i++) {
        int x = wrap(star[i].x - (int)(clock_ * 0.4f), W), y = star[i].y / 2;
        if (y >= shore || y >= crest[0][x] - 1 || (y < deck && cloud[y * W / 2 + x / 2]))
            continue;
        float p = fmodf(clock_ + star[i].phase, 30);
        dot(x, star[i].y, mix(sky_row[y], star[i].colour, p < 0.4f ? 1 : 0.75f * night));
    }
}

/* ox: where the sun or moon is. It crosses in a few minutes; following the real
 * time would leave it standing still. */
static void paint_sky(float hour, float heat, float light, int aurora_step, int ox, float flash)
{
    float night = clampf((0.60f - light) / 0.14f, 0, 1);
    float clear = 1 - clampf(heat * 1.3f, 0, 1);
    bool  day = hour > 6 && hour < 19;
    float t = clampf((float)ox / (float)W, 0, 1);
    int   oy = (int)((float)shore * (0.62f - 0.50f * sinf(3.14159f * t)));
    float r = clampf((float)H / 18, 2, 6);

    for (int y = 0; y < shore; y++) {
        Rgb c = flash > 0 ? mix(sky_row[y], RGB(200, 210, 255), flash) : sky_row[y];
        for (int x = 0; x < W; x++)
            gfx.px[y * W + x] = c;
    }

    /* Northern lights on quiet nights. */
    float aurora = night * clampf((0.24f - heat) * 5, 0, 1);
    if (aurora > 0) {
        float now = (float)aurora_step / 3;
        for (int x = 0; x < W; x++) {
            float fx = (float)x;
            float band = smooth(clampf(noise1(fx / 46 - now * 0.09f, 62) * 1.9f - 0.45f, 0, 1));
            float ray = band * (0.45f + 0.55f * noise1(fx / 5 + now * 0.5f, 61));
            int   low = (int)((float)shore * (0.20f + 0.22f * noise1(fx / 38 + now * 0.05f, 63)));
            int   tall = 8 + (int)(ray * 16);
            for (int y = low - tall; y <= low + 2; y++) {
                float up = (float)(low - y) / (float)tall;
                float a = up < 0 ? 0.4f : (1 - up);
                a = floorf(a * ray * aurora * 9) / 9;
                if (a > 0)
                    px_add(x, y, mix(RGB(50, 220, 140), RGB(140, 70, 210), up), a * 0.7f);
            }
        }
    }

    if (day) {
        float up = clampf((light - 0.5f) * 2, 0, 1);
        Rgb   c = mix(RGB(255, 170, 90), RGB(255, 246, 214), up);
        glow(ox, oy, r * 3.2f, c, 0.5f * (0.3f + 0.7f * clear));
        for (int y = (int)-r; y <= (int)r; y++)
            for (int x = (int)(-2 * r); x <= (int)(2 * r); x++)
                if ((float)(x * x) / 4 + (float)(y * y) <= r * r)
                    px_mix(ox + x, oy + y, c, 0.25f + 0.75f * clear);
    } else {
        moon(ox, oy, r, 0.3f + 0.7f * clear);
    }

    Rgb bright = mix(dim(RGB(250, 250, 255), 0.25f + 0.75f * light), sky_row[shore - 1], 0.25f);
    Rgb dark = dim(RGB(74, 78, 90), 0.3f + 0.7f * light);
    for (int y = 0; y < deck; y++)
        for (int x = 0; x < W; x += 2) {
            float a = (float)cloud[y * W / 2 + x / 2] / 8;
            if (a <= 0)
                continue;
            /* Shade: thick parts are darker, more so in bad weather. */
            Rgb c = mix(bright, dark, clampf(a * 0.35f + heat * 0.75f - 0.1f, 0, 1));
            if (flash > 0)
                c = mix(c, RGB(230, 235, 255), flash);
            px_mix(x, y, c, a * 0.92f);
            px_mix(x + 1, y, c, a * 0.92f);
        }
}

/* ---- Land ---------------------------------------------------------------- */

/* Peaks and valleys take turns, joined by straight slopes. */
static float peaks(float x, int seed)
{
    int   i = cell(x);
    float a = hash(i, seed), b = hash(i + 1, seed);
    a = i & 1 ? 0.55f + 0.45f * a : 0.35f * a;
    b = i & 1 ? 0.35f * b : 0.55f + 0.45f * b;
    return lerpf(a, b, x - (float)i);
}

static int ridge(int l, int world)
{
    const Layer *m = &layer[l];
    float x = (float)world / (m->scale * (float)(H + 8));
    x += 0.12f * noise1(x * 3, 400 + l);        /* uneven spacing */
    float n = 0.70f * peaks(x * 3, 100 + l) + 0.21f * noise1(x * 7.3f, 200 + l)
            + 0.09f * noise1(x * 19, 300 + l);
    return shore - 2 - (int)((m->base + m->relief * n) * (float)shore);
}

/* Paint columns first .. W-1 of a layer's picture. */
static void paint_land(int l, int first, float light, float heat)
{
    const Layer *m = &layer[l];
    float grain = l < 2 ? 9.0f : 6.0f;
    float snowline = (float)shore * (l == 0 ? 0.50f : 0.44f);
    Rgb   haze = sky_row[shore - 1];
    Rgb   tone = mix(RGB(60, 80, 150), RGB(255, 255, 255), clampf(light * 1.1f, 0, 1));

    for (int x = first; x < W; x++) {
        int wx = land_at[l] + x;
        crest[l][x] = clampi(ridge(l, wx), 0, shore);

        for (int y = crest[l][x]; y < shore; y++) {
            float d = (float)(y - crest[l][x]);
            /* Two sets of slanting folds give facets that catch the light. */
            float a = noise1(((float)wx + d * 1.7f) / grain, 700 + l);
            float b = noise1(((float)wx - d * 1.7f) / grain, 800 + l);
            float lit = a > b ? 1.0f : 0.66f;
            Rgb   c;

            if (m->snow && (float)y < snowline + noise1((float)wx / 4, 900 + l) * 14 - 7) {
                c = a > b ? RGB(238, 242, 250) : RGB(158, 174, 208);
            } else if (l < 2) {
                c = dim(m->rock, lit);
            } else {
                float tuft = hash(wx, y * 31 + l);
                c = mix(dim(m->rock, lit), RGB(120, 128, 60), tuft * tuft * 0.45f);
            }
            c = mix(c, haze, (m->haze + 0.12f * heat) * 0.8f);
            c = mix(0, c, light * 0.9f + 0.1f);
            /* Tint towards blue in the dark. */
            land[l][y * W + x] = RGB((c >> 16 & 0xff) * (tone >> 16 & 0xff) / 255,
                                     (c >> 8 & 0xff) * (tone >> 8 & 0xff) / 255, c & 0xff);
        }
    }
}

/* The land only slides past, so keep its picture and paint just the new columns. */
static void scroll_land(int l, bool repaint, float light, float heat)
{
    int to = cell(scroll[l]), step = to - land_at[l];

    if (repaint || step < 0 || step >= W) {
        land_at[l] = to;
        paint_land(l, 0, light, heat);
    } else if (step > 0) {
        size_t keep = (size_t)(W - step);
        for (int y = 0; y < shore; y++)
            memmove(land[l] + y * W, land[l] + y * W + step, keep * sizeof(Rgb));
        memmove(crest[l], crest[l] + step, keep * sizeof(int));
        land_at[l] = to;
        paint_land(l, W - step, light, heat);
    }
}

static void draw_land(int l, float flash)
{
    for (int x = 0; x < W; x++) {
        int end = l + 1 < NLAYERS ? crest[l + 1][x] : shore;    /* hidden below this */
        for (int y = crest[l][x]; y < end; y++) {
            Rgb c = land[l][y * W + x];
            gfx.px[y * W + x] = flash > 0 ? mix(c, RGB(210, 220, 255), flash * 0.5f) : c;
        }
    }
}

static void draw_tree(int x, int base, int id, float light)
{
    int   kind = (int)(hash(id, 41) * 10);
    int   tall = 4 + (int)(hash(id, 42) * 6);
    Rgb   trunk = dim(RGB(92, 66, 46), light);

    if (kind < 6) {                             /* fir */
        Rgb dark = dim(mix(RGB(22, 62, 44), RGB(38, 84, 46), hash(id, 43)), light);
        for (int k = 0; k < tall; k++) {
            int half = (k + 1) / 2 - (k % 3 == 0 && k > 0);
            for (int i = -half; i <= half; i++)
                px(x + i, base - tall + k, i > 0 ? dim(dark, 0.72f) : dark);
        }
        px(x, base, trunk);
    } else if (kind < 9) {                      /* broadleaf, some turning */
        static const Rgb leaf[] = { RGB(70, 118, 52), RGB(98, 124, 48),
                                    RGB(178, 116, 44), RGB(160, 72, 44) };
        Rgb c = dim(leaf[(int)(hash(id, 44) * 3.99f)], light);
        tall = 3 + tall / 3;
        for (int k = 0; k < tall; k++) {
            int half = k == 0 || k == tall - 1 ? 1 : 2;
            for (int i = -half; i <= half; i++)
                px(x + i, base - tall - 1 + k, i > 0 ? dim(c, 0.75f) : c);
        }
        px(x, base - 1, trunk);
        px(x, base, trunk);
    } else {                                    /* bare trunk */
        for (int k = 0; k < tall - 1; k++)
            px(x, base - k, trunk);
        px(x + 1, base - tall / 2, trunk);
        px(x - 1, base - tall / 2 - 1, trunk);
    }
}

/* A cabin; its chimney smokes more when the CPU is busy. */
static void draw_cabin(int x, int base, float light, float heat)
{
    Rgb wood = dim(RGB(128, 84, 54), light), roof = dim(RGB(96, 50, 44), light);

    box(x, base - 3, 10, 4, wood);
    for (int k = 0; k < 3; k++)
        box(x - 1 + 2 * k, base - 4 - k, 12 - 4 * k, 1, roof);
    box(x + 8, base - 7, 1, 3, dim(RGB(110, 100, 100), light));
    bool lamp = light < 0.8f;
    box(x + 2, base - 2, 2, 1, lamp ? RGB(255, 206, 110) : RGB(70, 90, 110));
    box(x + 6, base - 2, 2, 3, dim(wood, 0.5f));
    if (lamp)
        glow(x + 3, base - 2, 3, RGB(255, 170, 70), 0.3f);
    for (int k = 0; k < 7; k++) {
        float p = fmodf(clock_ * 0.22f + (float)k / 7, 1);
        int   sx = x + 8 + (int)(p * p * (4 + 16 * heat) + sinf(p * 8 + (float)k) * p);
        px_mix(sx, base - 8 - (int)(p * 9), dim(RGB(190, 190, 200), 0.4f + 0.6f * light),
               (1 - p) * (0.35f + 0.55f * heat));
    }
}

static void draw_shore_line(float light, float heat)
{
    int offset = cell(scroll[NLAYERS - 1]);
    const int *top = crest[NLAYERS - 1];

    for (int x = -8; x < W + 8; x++) {
        int wx = offset + x;
        int edge = clampi(x, 0, W - 1);
        /* A few trees stand a little lower on the bank, for depth. */
        if (hash(wx, 77) < 0.17f)
            draw_tree(x, top[edge] + (int)(hash(wx, 78) * 3), wx, light * 0.95f + 0.05f);
    }
    for (int plot = cell((float)(offset - 16) / 150); plot <= (offset + W) / 150; plot++) {
        if (hash(plot, 90) > 0.6f)
            continue;
        int x = plot * 150 + (int)(hash(plot, 91) * 120) - offset;
        draw_cabin(x, clampi(ridge(NLAYERS - 1, x + offset + 5) + 2, 0, shore - 1), light, heat);
    }
}

/* The bank that a low lake leaves dry. */
static void draw_meadow(float light)
{
    int offset = cell(scroll[NLAYERS - 1]);

    for (int y = shore; y < water; y++)
        for (int x = 0; x < W; x++) {
            Rgb c = mix(RGB(40, 72, 42), RGB(74, 96, 50), hash(offset + x, y * 31));
            if (hash((offset + x) / 2, y * 17) > 0.985f)
                c = RGB(150, 146, 140);                         /* a stone */
            px(x, y, dim(c, light * 0.9f + 0.05f));
        }
}

static void draw_lake(float light, float heat, float down)
{
    Rgb   deep = mix(dim(RGB(38, 84, 118), light), dim(RGB(70, 78, 88), light), heat);
    float choppy = 0.8f + 2.4f * heat;
    float now = floorf(clock_ * 5) / 5;

    for (int y = water; y < H; y++) {
        int   d = y - water, from = water - 1 - d * 3 / 2;
        float wave = choppy * (0.4f + (float)d * 0.12f);
        for (int x = 0; x < W; x++) {
            int sx = x + (int)(wave * sinf((float)y * 1.9f + now * 2.1f + (float)x * 0.09f));
            sx = clampi(sx, 0, W - 1);
            Rgb c = from >= 0 ? gfx.px[from * W + sx] : deep;
            c = mix(c, deep, 0.38f + 0.02f * (float)d);
            /* Glints, and rings from falling drops. */
            float g = hash(x / 3 + (int)(now * 1.5f), y * 7 + (int)(now * 2));
            if (g > 0.985f - 0.03f * down)
                c = add(c, RGB(150, 170, 190), 0.30f * (0.3f + light));
            gfx.px[y * W + x] = c;
        }
    }
}

/* Spits of land reach into the lake, so that the shore is never a fixed line. */
static void draw_banks(float light)
{
    int offset = cell(scroll[NLAYERS - 1]), depth = clampi((H - water) * 2 / 3, 1, 9);

    for (int x = 0; x < W; x++) {
        float wx = (float)(offset + x);
        int   reach = (int)((noise1(wx / 19, 950) * 1.3f + noise1(wx / 5, 951) * 0.3f - 0.6f) * (float)depth);
        for (int d = 0; d <= reach; d++) {
            Rgb c = d == reach ? RGB(134, 118, 84)
                               : mix(RGB(40, 72, 42), RGB(74, 96, 50), hash(offset + x, d + 60));
            px(x, water + d, dim(c, light * 0.9f + 0.05f));
        }
    }
}

/* ---- Boats --------------------------------------------------------------- */

typedef struct { const char *const *art; int w, h; } BoatKind;
typedef struct { int id; float light; } BoatLook;

static const char *const dinghy[] = {           /* facing right */
    ".....s......", "....ss......", "...sssS.....", "..ssssSS....", ".sssssSSS...", "......m.....",
    "bbbbbbbbbbb.", ".bbbbbbbbb..",
};
static const char *const barge[] = {
    "...cccccddddd.......", "...cccccdddddccccc..", "ww.cccccdddddccccc..", "ww.cccccdddddccccc.b",
    "bbbbbbbbbbbbbbbbbbbb", ".kkkkkkkkkkkkkkkkkk.",
};
static const char *const steamer[] = {
    ".....rr.....rr......", ".....kk.....kk......", "..wlwlwlwlwlwlww....", "..wwwwwwwwwwwwwww...",
    "bbbbbbbbbbbbbbbbbbbb", ".bbbbbbbbbbbbbbbbb..",
};
static const BoatKind boat_kind[] = { { dinghy, 12, 8 }, { steamer, 20, 6 }, { barge, 20, 6 } };

static Rgb boat_key(char ch, const void *ctx)
{
    static const Rgb hull[] = { RGB(140, 84, 52), RGB(56, 84, 130), RGB(150, 54, 48), RGB(60, 110, 90) };
    static const Rgb crate[] = { RGB(200, 110, 50), RGB(70, 130, 180), RGB(190, 170, 80), RGB(150, 70, 90) };
    const BoatLook *b = ctx;
    Rgb c;
    switch (ch) {
    case 's': c = RGB(246, 240, 226); break;
    case 'S': c = b->id % 3 ? RGB(214, 206, 196) : RGB(226, 120, 80); break;
    case 'm': c = RGB(110, 80, 56); break;
    case 'b': c = hull[b->id % 4]; break;
    case 'k': c = RGB(44, 44, 52); break;
    case 'c': c = crate[b->id / 4 % 4]; break;
    case 'd': c = crate[(b->id / 4 + 1) % 4]; break;
    case 'r': c = RGB(200, 60, 50); break;
    case 'w': c = RGB(230, 230, 226); break;
    case 'l': return b->light < 0.8f ? RGB(255, 214, 120) : dim(RGB(80, 100, 120), b->light);
    default: return NO_COLOUR;
    }
    return dim(c, 0.25f + 0.75f * b->light);
}

static void draw_boats(float level, float light, float dt)
{
    boat_due -= dt;
    if (level > 0 && boat_due <= 0) {
        for (int i = 0; i < MAX_BOATS; i++) {
            if (boat[i].alive)
                continue;
            float speed = rndf(5, 8) * (1 + 1.5f * level) * (rndi(2) ? 1 : -1);
            int   type = rndf(0, 1) > 0.2f + level ? 0 : 1 + rndi(2);
            boat[i] = (Boat){ speed > 0 ? -20 : (float)W, speed, rndf(0, 1), type, rndi(1000), true };
            break;
        }
        boat_due = lerpf(20, 2, sqrtf(level)) * rndf(0.6f, 1.4f);
    }
    for (int pass = 0; pass < 4; pass++)        /* the far ones first */
        for (int i = 0; i < MAX_BOATS; i++) {
            Boat *b = &boat[i];
            if (!b->alive || (int)(b->deep * 3.99f) != pass)
                continue;
            b->x += b->speed * dt;
            b->alive = b->x >= -20 && b->x <= (float)W;
            const BoatKind *k = &boat_kind[b->type];
            BoatLook look = { b->id, light };
            int  bob = fmodf(clock_ * 0.7f + b->deep * 9, 2) < 1;
            int  low = water + (int)((0.25f + 0.75f * b->deep) * (float)(H - 1 - water));
            for (int x = 0; x < k->w; x += 2)   /* wake */
                px_mix(cell(b->x) - (b->speed > 0 ? x : -x - k->w), low, RGB(210, 224, 236), 0.35f * light + 0.05f);
            sprite(cell(b->x), low - k->h + bob, k->art, k->w, k->h, b->speed < 0, boat_key, &look);
        }
}

/* ---- Weather and birds ---------------------------------------------------- */

static void draw_drops(const Stats *s, float dt, float wind, float light)
{
    int   active = (int)((float)ndrop * s->down);
    float rain = clampf((s->heat - 0.3f) / 0.3f, 0, 1), limit = 2 * (float)H;
    Rgb   snow = dim(RGB(255, 255, 255), 0.55f + 0.45f * light);
    Rgb   wet_far = dim(RGB(120, 150, 190), 0.5f + 0.5f * light);
    Rgb   wet_near = dim(RGB(176, 204, 236), 0.6f + 0.4f * light);

    for (int i = 0; i < active; i++) {
        Drop *d = &drop[i];
        bool  wet = d->kind < rain, near = d->speed > 1;
        float vy = d->speed * (wet ? 105 : 13);
        float vx = wet ? wind * 42 : wind * 13 + 4 * sinf(clock_ * 1.3f + d->kind * 40);

        d->y += vy * dt;
        d->x += vx * dt;
        if (d->y >= limit) {
            d->y = fmodf(d->y, limit);
            d->x = rndf(0, (float)W);
        }
        d->x = d->x >= (float)W ? d->x - (float)W : d->x < 0 ? d->x + (float)W : d->x;

        int x = clampi((int)d->x, 0, W - 1), y = (int)d->y;
        if (y / 2 > (near ? water + 2 : crest[NLAYERS - 1][x]))
            continue;                           /* landed */
        if (wet) {
            for (int k = 0; k < (near ? 5 : 3); k++)
                dot(x + (int)(wind * 0.4f * (float)k + 0.5f), y + k, near ? wet_near : wet_far);
        } else {
            dot(x, y, snow);
            if (d->speed > 1.15f) {
                dot(x + 1, y, snow);
                dot(x, y + 1, snow);
                dot(x + 1, y + 1, snow);
            }
        }
    }
}

static void add_bird(float x, float y, float vx, float vy)
{
    for (int i = 0; i < MAX_BIRDS; i++)
        if (!bird[i].alive) {
            bird[i] = (Bird){ x, y, vx, vy, rndf(0, 1), true };
            return;
        }
}

static void draw_birds(float level, float light, float dt)
{
    bird_due -= dt;
    if (level > 0 && bird_due <= 0) {
        int   x = rndi(W), way = rndi(2) ? 1 : -1;
        float y = 2 * (float)crest[NLAYERS - 1][x] - 8;
        float vx = rndf(6, 15) * (float)way, vy = rndf(-9, -5);
        int   flock = rndf(0, 1) < level * 0.6f ? 2 + rndi(3) : 0;

        add_bird((float)x, y, vx, vy);
        for (int k = 1; k <= flock; k++) {      /* V formation */
            add_bird((float)(x - way * 4 * k), y - 4 * (float)k, vx, vy);
            add_bird((float)(x - way * 4 * k), y + 4 * (float)k, vx, vy);
        }
        bird_due = lerpf(7, 0.35f, sqrtf(level)) * rndf(0.6f, 1.4f) * (float)(1 + flock);
    }

    Rgb c = light > 0.5f ? RGB(26, 28, 36) : RGB(206, 200, 190);
    for (int i = 0; i < MAX_BIRDS; i++) {
        Bird *b = &bird[i];
        if (!b->alive)
            continue;
        b->x += b->vx * dt;
        b->y += b->vy * dt;
        if (b->y < -4 || b->x < -4 || b->x > (float)W + 4) {
            b->alive = false;
            continue;
        }
        int  x = (int)b->x, y = (int)b->y;
        bool up = fmodf(clock_ * 2.2f + b->phase, 1) < 0.5f;
        dot(x, y, c);
        dot(x - 1, up ? y - 1 : y, c), dot(x + 1, up ? y - 1 : y, c);
        dot(x - 2, up ? y - 2 : y + 1, c), dot(x + 2, up ? y - 2 : y + 1, c);
    }
}

static void strike(int x, int y, int branches)
{
    while (y < shore && bolt_len < MAX_BOLT) {
        if (x < 0 || x >= W || y >= crest[1][x])
            return;
        bolt[bolt_len].x = x;
        bolt[bolt_len++].y = y;
        if (branches > 0 && rndi(9) == 0)
            strike(x + (rndi(2) ? 2 : -2), y + 1, 0);
        if (branches == 0 && rndi(12) == 0)
            return;
        x += rndi(5) - 2;
        y += 1;
    }
}

static void mountains_frame(Canvas *c, const Stats *s, float dt)
{
    float wind = 0.12f + 0.88f * s->heat;
    float heat = settle(held_heat, s->heat, 0.04f), hour = settle(held_hour, s->hour, 0.05f);
    bool  repaint = heat != held_heat || hour != held_hour;
    Rgb   top, horizon;

    held_heat = heat;
    held_hour = hour;
    hour = clampf(hour, 0, 24);
    float light = daylight(hour, heat, &top, &horizon);
    for (int y = 0; y < shore && repaint; y++) {
        float t = (float)y / (float)shore;
        sky_row[y] = mix(top, horizon, t * t * 0.55f + t * 0.45f);
    }

    clock_ += dt;
    cloud_x += dt * lerpf(1.2f, 14, s->heat * s->heat);
    for (int l = 0; l < NLAYERS; l++) {
        scroll[l] += layer[l].speed * dt;
        scroll_land(l, repaint, light, heat);
    }

    bolt_age += dt;
    if (bolt_len && bolt_age > 0.4f)
        bolt_len = 0;
    if (!bolt_len && s->heat > 0.75f && rndf(0, 1) < (s->heat - 0.7f) * 2.5f * dt) {
        strike(W / 10 + rndi(W * 4 / 5 + 1), shore / 6, 1);
        bolt_age = 0;
    }
    float flash = bolt_len && bolt_age < 0.2f ? 0.45f * (1 - bolt_age * 5) : 0;

    int  shift = cell(cloud_x), aurora = cell(clock_ * 3);
    int  room = clampi(H / 2, 8, 60);           /* off screen, for the glow */
    int  body = wrap((int)(clock_ * 0.9f) + W / 3, W + 2 * room) - room;
    bool quiet_night = light < 0.60f && heat < 0.24f;
    if (repaint || shift != shown_sky.cloud)
        make_clouds(heat, shift);
    if (repaint || shift != shown_sky.cloud || flash > 0 || shown_sky.flash ||
        body != shown_sky.body ||
        (quiet_night && aurora != shown_sky.aurora)) {
        paint_sky(hour, heat, light, aurora, body, flash);
        memcpy(sky, gfx.px, (size_t)(W * shore) * sizeof *sky);
        shown_sky.cloud = shift;
        shown_sky.body = body;
        shown_sky.aurora = aurora;
        shown_sky.flash = flash > 0;
    } else {
        memcpy(gfx.px, sky, (size_t)(W * shore) * sizeof *sky);
    }
    draw_stars(light);
    for (int i = 0; i < bolt_len; i++) {
        for (int k = -3; k <= 3; k++)
            px_add(bolt[i].x + k, bolt[i].y, RGB(150, 160, 255), 0.30f / (float)(1 + abs(k)));
        px(bolt[i].x, bolt[i].y, RGB(255, 252, 230));
    }
    for (int l = 0; l < NLAYERS; l++)
        draw_land(l, flash);
    draw_shore_line(light, heat);
    held_mem = settle(held_mem, s->full, 0.03f);
    water = clampi(shore + (int)((1 - held_mem) * 0.6f * (float)(H - shore)), 0, H - 1);
    draw_meadow(light);
    draw_lake(light, heat, s->down);
    draw_banks(light);
    draw_boats(s->disk, light, dt);
    draw_drops(s, dt, wind, light);
    draw_birds(s->up, light, dt);
    gfx_present(c);
}

static void mountains_release(void)
{
    for (int l = 0; l < NLAYERS; l++)
        FREE(crest[l]), FREE(land[l]);
    FREE(cloud);
    FREE(sky);
    FREE(sky_row);
    FREE(star);
    FREE(drop);
    gfx_release();
}

const Theme uni_mountains = { 10, mountains_init, mountains_frame, mountains_release };
