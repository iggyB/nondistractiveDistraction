/* Unicode world. See world.h for what makes history go. Buildings are drawn by code
 * from their id and the style of the people, so that no two towns look the same. */
#include <stdio.h>

#include "gfx.h"
#include "noise.h"
#include "world.h"

static float light;             /* 0 = night, 1 = day */
static float now;               /* clock of the lamps, smoke and so on */
static float haste;             /* CPU load */

/* ---- Style ---------------------------------------------------------------- */

static const Rgb walls[] = { RGB(214, 190, 150), RGB(196, 120, 92), RGB(222, 216, 204), RGB(170, 150, 128),
                             RGB(150, 160, 170), RGB(226, 200, 120) };
static const Rgb roofs[] = { RGB(176, 72, 52), RGB(70, 110, 150), RGB(90, 130, 80), RGB(130, 84, 130),
                             RGB(200, 140, 50), RGB(60, 130, 130) };
#define COUNT(a) ((int)(sizeof(a) / sizeof *(a)))

static Rgb wall_colour(int id)
{
    return walls[(world.seed + (id % 4 == 0)) % COUNT(walls)];
}

static Rgb roof_colour(int id)
{
    return roofs[(world.seed / 7 + (id % 5 == 0)) % COUNT(roofs)];
}

static Rgb shade(Rgb c)         /* daylight on a colour */
{
    return mix(dim(c, 0.42f + 0.58f * light), RGB(24, 32, 84), 0.25f * (1 - light));
}

/* ---- Drawing on a plot ---------------------------------------------------- */

static struct {
    int   x, base;              /* middle, and the lowest row */
    int   top;                  /* nothing is built above this yet */
    int   highest;              /* row reached so far, for the scaffold */
    int   id;
    float ruin;
} site;

/* One pixel, `up` rows above the ground. */
static void set(int x, int up, Rgb c, bool lamp)
{
    if (up >= site.top)
        return;
    if (site.ruin > 0) {
        /* Crumbles from the top, and is overgrown. */
        if (hash(x + site.id, up) < site.ruin * (0.8f + 0.09f * (float)up))
            return;
        c = mix(c, hash(x + site.id, up + 90) < 0.5f ? RGB(86, 110, 66) : RGB(120, 116, 108), 0.35f + 0.5f * site.ruin);
        lamp = false;
    }
    if (up > site.highest)
        site.highest = up;
    px(site.x + x, site.base - up, lamp ? c : shade(c));
}

static void slab(int x, int up, int w, int h, Rgb c)
{
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++)
            set(x + i, up + j, i == w - 1 && w > 2 ? dim(c, 0.75f) : c, false);
}

static void gable(int x, int up, int w, int step, Rgb c)     /* a pointed roof */
{
    for (int j = 0; j * step * 2 < w; j++)
        slab(x + j * step, up + j, w - 2 * j * step, 1, j % 2 ? dim(c, 0.88f) : c);
}

/* A window: dark by day, and mostly lit at night. */
static void window(int x, int up, int w, int h)
{
    bool on = light < 0.65f && hash(x + site.id, up + 30) < 0.72f;
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++)
            set(x + i, up + j, on ? RGB(255, 214, 120) : RGB(56, 70, 90), on);
}

static void smoke(int x, int up, float amount)
{
    if (site.ruin > 0 || up >= site.top)
        return;
    for (int k = 0; k < 6; k++) {
        float rise = fmodf(now * 0.3f + (float)k / 6 + (float)(site.id % 10) / 10, 1);
        int   half = (int)(rise * 2);
        for (int i = -half; i <= half; i++)
            px_mix(site.x + x + i + (int)(rise * rise * 7), site.base - up - (int)(rise * 10),
                   shade(RGB(186, 186, 192)), (1 - rise) * amount);
    }
}

static void fire(int x, int up)
{
    if (site.ruin > 0 || up >= site.top)
        return;
    float flicker = 0.7f + 0.3f * sinf(now * 9 + (float)site.id);
    glow(site.x + x, site.base - up - 1, 4, RGB(255, 140, 50), (0.3f + 0.6f * (1 - light)) * flicker);
    set(x, up, RGB(255, 120, 40), true), set(x + 1, up, RGB(255, 170, 60), true);
    set(x + (fmodf(now * 5, 2) < 1), up + 1, RGB(255, 226, 120), true);
}

/* ---- What each age builds -------------------------------------------------- */

static void build_fires(int id)
{
    static const Rgb hide[] = { RGB(170, 126, 84), RGB(196, 160, 112), RGB(140, 96, 70) };
    for (int k = 0; k < 2 + id % 2; k++) {
        int x = -11 + 8 * k + (k > 0) * 2, w = 8;
        gable(x, 0, w, 1, hide[(id / 3 + k) % 3]);
        set(x + 3, 0, RGB(50, 34, 30), false), set(x + 4, 0, RGB(50, 34, 30), false);
        set(x + 3, 1, RGB(50, 34, 30), false);
        set(x + 3, 4, RGB(90, 60, 40), false), set(x + 5, 4, RGB(90, 60, 40), false);
    }
    fire(-2, 0);
    smoke(-1, 3, 0.35f + 0.3f * haste);
}

static void hut(int x, int w, int id)
{
    slab(x + 1, 0, w - 2, 3, wall_colour(id));
    gable(x, 3, w, 1, id % 3 ? RGB(190, 150, 80) : roof_colour(id));
    set(x + w / 2, 0, RGB(60, 40, 30), false), set(x + w / 2, 1, RGB(60, 40, 30), false);
    window(x + 2, 1, 1, 1);
}

static void build_village(int id)
{
    if (id % 3 == 0) {                          /* fields around a farm */
        for (int i = -11; i < 11; i++)
            for (int j = 0; j < 2; j++)
                set(i, j, i % 3 ? RGB(214, 180, 70) : RGB(130, 150, 60), false);
        hut(-4, 9, id);
        smoke(0, 8, 0.2f + 0.3f * haste);
        return;
    }
    hut(-11, 8, id), hut(-2, 6, id + 1), hut(4, 8, id + 2);
    smoke(-7, 7, 0.2f + 0.3f * haste);
}

static void build_temple(int id)
{
    Rgb stone = mix(RGB(232, 220, 190), wall_colour(id), 0.25f);

    switch (id % 4) {
    case 0:                                     /* pyramid */
        for (int j = 0; j < 10; j++)
            slab(-10 + j, j, 20 - 2 * j, 1, j % 2 ? stone : dim(stone, 0.86f));
        set(0, 10, RGB(255, 220, 110), false), set(-1, 10, RGB(255, 220, 110), false);
        window(-1, 0, 2, 2);
        break;
    case 1:                                     /* columns */
        slab(-10, 0, 20, 1, dim(stone, 0.8f)), slab(-9, 1, 18, 1, stone);
        for (int k = 0; k < 6; k++)
            slab(-8 + 3 * k, 2, 1, 5, stone);
        slab(-2, 2, 3, 3, RGB(70, 50, 50));
        slab(-9, 7, 18, 1, stone);
        gable(-9, 8, 18, 3, roof_colour(id));
        fire(-1, 2);
        break;
    case 2:                                     /* stepped tower */
        for (int j = 0; j < 4; j++)
            slab(-9 + 2 * j, 3 * j, 18 - 4 * j, 3, j % 2 ? dim(wall_colour(id), 0.9f) : wall_colour(id));
        slab(-1, 0, 2, 12, dim(stone, 0.7f));
        fire(-1, 12);
        break;
    default:                                    /* a great statue, and houses */
        slab(-3, 0, 6, 2, dim(stone, 0.8f)), slab(-2, 2, 4, 5, stone), slab(-1, 7, 2, 2, stone);
        slab(-4, 5, 2, 1, stone), slab(2, 6, 1, 4, stone);
        set(2, 10, RGB(255, 210, 90), true);
        slab(-11, 0, 6, 4, wall_colour(id)), window(-9, 2, 1, 1), window(-7, 2, 1, 1);
        slab(5, 0, 6, 5, wall_colour(id + 1)), window(7, 3, 1, 1), window(9, 1, 1, 1);
    }
}

static void build_castle(int id)
{
    Rgb stone = RGB(150, 146, 144), roof = roof_colour(id);

    if (id % 3 == 0) {                          /* castle */
        slab(-10, 0, 20, 5, stone);
        for (int k = 0; k < 7; k++)
            slab(-10 + 3 * k, 5, 2, 1, stone);
        for (int side = 0; side < 2; side++) {
            int x = side ? 6 : -11;
            slab(x, 0, 5, 9, dim(stone, 1.0f)), gable(x - 1, 9, 7, 1, roof), window(x + 2, 6, 1, 2);
        }
        slab(-3, 5, 6, 6, stone), gable(-4, 11, 8, 1, roof), window(-1, 8, 2, 2);
        slab(-1, 0, 3, 3, RGB(60, 42, 34));
        for (int k = 0; k < 3; k++)             /* its flag */
            set(1 + k, 16 + (fmodf(now * 2 + (float)k * 0.4f, 2) < 1), RGB(230, 70, 70), false);
        slab(0, 14, 1, 4, RGB(90, 80, 70));
    } else if (id % 3 == 1) {                   /* church and houses */
        slab(-9, 0, 5, 10, wall_colour(id)), gable(-10, 10, 7, 1, roof);
        set(-7, 14, RGB(250, 220, 120), false), window(-7, 6, 1, 2);
        slab(-4, 0, 8, 5, wall_colour(id)), gable(-5, 5, 9, 1, roof);
        window(-2, 2, 1, 2), window(1, 2, 1, 2);
        hut(4, 8, id + 1);
        smoke(8, 7, 0.2f + 0.3f * haste);
    } else {                                    /* windmill */
        for (int j = 0; j < 9; j++)
            slab(-4 + j / 4, j, 7 - 2 * (j / 4), 1, wall_colour(id));
        gable(-3, 9, 5, 1, roof), window(-1, 5, 1, 1);
        float turn = now * (0.6f + 1.6f * haste);
        for (int arm = 0; arm < 4 && site.ruin < 0.3f; arm++)
            for (int k = 1; k < 7; k++) {
                float a = turn + (float)arm * 1.5708f;
                int   x = -1 + cell(1.7f * (float)k * cosf(a) + 0.5f), up = 9 + cell((float)k * sinf(a) + 0.5f);
                set(x, up, RGB(236, 226, 206), false), set(x + 1, up, RGB(200, 180, 150), false);
            }
        hut(4, 7, id), slab(-12, 0, 5, 2, RGB(210, 176, 70));
    }
}

static void build_steam(int id)
{
    Rgb brick = mix(RGB(150, 74, 58), wall_colour(id), 0.25f);

    if (id % 3 == 0) {                          /* mill */
        slab(-11, 0, 18, 8, brick);
        for (int k = 0; k < 3; k++)
            gable(-11 + 6 * k, 8, 6, 1, RGB(90, 92, 104));
        for (int k = 0; k < 8; k++)
            window(-10 + 2 * k + k / 4, 5, 1, 2), window(-10 + 2 * k + k / 4, 1, 1, 2);
        slab(8, 0, 2, 17, dim(brick, 0.85f)), slab(5, 0, 2, 14, dim(brick, 0.9f));
        smoke(9, 18, 0.35f + 0.55f * haste), smoke(6, 15, 0.3f + 0.5f * haste);
    } else if (id % 3 == 1) {                   /* terraced houses */
        for (int k = 0; k < 4; k++) {
            int x = -12 + 6 * k;
            slab(x, 0, 6, 7, k % 2 ? brick : dim(brick, 1.0f)), gable(x, 7, 6, 1, RGB(80, 80, 96));
            slab(x + 4, 8, 1, 3, dim(brick, 0.8f));
            window(x + 1, 4, 1, 2), window(x + 3, 4, 1, 2), window(x + 3, 1, 1, 2);
            set(x + 1, 0, RGB(50, 60, 50), false), set(x + 1, 1, RGB(50, 60, 50), false);
        }
        smoke(-8, 12, 0.2f + 0.5f * haste), smoke(4, 12, 0.2f + 0.5f * haste);
    } else {                                    /* station with a clock tower */
        slab(-11, 0, 22, 5, wall_colour(id)), slab(-12, 5, 24, 1, roof_colour(id));
        for (int k = 0; k < 6; k++)
            window(-10 + 4 * k - (k > 2) * 1, 1, 2, 3);
        slab(-3, 5, 6, 10, brick), gable(-4, 15, 8, 1, roof_colour(id));
        slab(-2, 10, 4, 3, RGB(240, 236, 220));
        set(0, 11, RGB(30, 30, 40), false), set(fmodf(now, 4) < 2 ? 1 : 0, 12, RGB(30, 30, 40), false);
    }
}

static void tower(int x, int w, int h, Rgb c, int style)
{
    slab(x, 0, w, h, c);
    for (int j = 2; j < h - 1; j += style ? 2 : 3)
        for (int i = 1; i < w - 1; i += style ? 2 : 3)
            window(x + i, j, style ? 1 : (i + 2 < w ? 2 : 1), style ? 1 : 2);
}

static void build_modern(int id)
{
    static const Rgb glass[] = { RGB(70, 96, 130), RGB(90, 104, 116), RGB(60, 110, 120), RGB(116, 100, 96) };
    Rgb a = glass[id % 4], b = mix(glass[(id / 4 + 1) % 4], wall_colour(id), 0.3f);

    if (id % 4 == 3) {                          /* television tower and flats */
        slab(-6, 0, 2, 18, RGB(180, 180, 188)), slab(-8, 13, 6, 3, RGB(200, 204, 212));
        window(-7, 14, 4, 1);
        slab(-5, 18, 1, 6, RGB(200, 70, 60));
        if (fmodf(now, 1.6f) < 0.8f)
            set(-5, 24, RGB(255, 80, 70), true);
        tower(1, 10, 11, b, 0);
        return;
    }
    tower(-11, 7, 12 + id % 7, b, 1);
    tower(-4, 8, 18 + id / 7 % 8, a, id / 3 % 2);
    tower(4, 7, 9 + id / 11 % 9, mix(a, b, 0.5f), 0);
    slab(-1, 18 + id / 7 % 8, 1, 4, RGB(170, 174, 186));
    if (fmodf(now + (float)(id % 10) / 10, 1.4f) < 0.7f)
        set(-1, 22 + id / 7 % 8, RGB(255, 70, 60), true);
}

static void build_future(int id)
{
    static const Rgb beam[] = { RGB(90, 240, 255), RGB(255, 110, 220), RGB(150, 255, 140), RGB(255, 200, 90) };
    Rgb white = RGB(226, 232, 240), glowing = beam[(world.seed / 3 + id % 2) % 4];
    float pulse = 0.6f + 0.4f * sinf(now * 2 + (float)id);

    if (id % 3 == 0) {                          /* a garden under glass */
        for (int j = 0; j < 9; j++) {
            int half = (int)(11.5f * sqrtf(1 - (float)(j * j) / 81));
            for (int i = -half; i < half; i++) {
                bool rim = i <= -half + 1 || i >= half - 2 || j == 8;
                float leaf = hash(i / 2 + id, j / 2);
                set(i, j, rim ? RGB(190, 230, 240) : (float)j < 2 + 5 * leaf ? mix(RGB(40, 120, 60), RGB(110, 180, 70), leaf)
                                                                          : RGB(120, 176, 196), rim && light < 0.5f);
            }
        }
        slab(-1, 0, 2, 2, white);
    } else if (id % 3 == 1) {                   /* spire with rings */
        int tall = 22 + id / 5 % 7;
        for (int j = 0; j < tall; j++) {
            int half = (int)(4.5f * (1 - (float)j / (float)tall) + 0.7f * sinf((float)j * 0.6f)) + 1;
            slab(-half, j, 2 * half, 1, white);
            if (j % 3 == 1)
                set(-half + 1 + j % (2 * half), j, glowing, true);
        }
        for (int ring = 0; ring < 2; ring++) {
            int up = tall / 3 + ring * tall / 4 + (int)(1.5f * sinf(now + (float)ring * 2));
            for (int i = -8 + ring * 2; i < 8 - ring * 2; i++)
                set(i, up, mix(white, glowing, pulse), true);
        }
        for (int k = 0; k < 2; k++)
            slab(k ? 7 : -11, 0, 4, 5 + k * 2, dim(white, 0.9f)), window(k ? 8 : -10, 2, 2, 1);
    } else {                                    /* a rocket on its pad */
        slab(-8, 0, 16, 2, RGB(110, 116, 130)), slab(5, 2, 2, 14, RGB(160, 90, 70));
        for (int k = 0; k < 4; k++)
            slab(2, 4 + 3 * k, 3, 1, RGB(160, 90, 70));
        slab(-4, 3, 6, 11, white), slab(-3, 14, 4, 2, roof_colour(id)), slab(-2, 16, 2, 2, roof_colour(id));
        slab(-6, 2, 2, 4, roof_colour(id)), slab(2, 2, 2, 4, roof_colour(id));
        window(-2, 11, 2, 1);
        if (fmodf(now, 2) < 1)
            set(5, 16, RGB(255, 80, 60), true);
        smoke(-6, 1, 0.4f), smoke(1, 1, 0.4f);
    }
}

/* ---- Trade ------------------------------------------------------------------ */

typedef struct { int w, h; const char *row[8]; } Art;

/* w wood, W dark wood, s sail or white, r red, b blue, g grey, d dark grey, k black,
 * y yellow, l lamp, h hide, G goods in changing colours, n skin */
static const Art over_land[NERAS] = {
    { 12, 6, { "........h.h.", "........hhh.", ".hhhhhhhhhkh", ".hhhhhhhhh..", ".h.h...h.h..", ".h.h...h.h.." } },
    { 8, 5, { ".GG..n..", ".GG..h..", "..wwwhn.", ".....h..", "....h.h." } },
    { 16, 5, { ".GGGG...........", "wwwwwww..hh...hh", "wwwwwwwwwhhhhhkh", ".kk.kk...hhhhh..", ".kk.kk...h...h.." } },
    { 18, 6, { "..ssssss..........", ".ssssssss.....h.h.", ".ssssssss.....hhh.", ".wwwwwwwwwwhhhhhkh", "..kk..kk...hhhhh..", "..kk..kk...h...h.." } },
    { 18, 6, { "..rrrrrr..........", ".rrrrrrrr.....h.h.", ".wlwwlwwl.....hhh.", ".wwwwwwwwwwhhhhhkh", "..kk..kk...hhhhh..", "..kk..kk...h...h.." } },
    { 30, 5, { "..................kk....rr....", "GGGGGG.GGGGGG.....dd....rrrr..", "GGGGGG.GGGGGG.dddddddddddrlr..",
               "WWWWWW-WWWWWW-ddddddddddddrrrl", ".kk.kk..kk.kk..kk.kk.kk.kkk..." } },
    { 18, 5, { "GGGGGGGGGGGG......", "GGGGGGGGGGGG.bbbb.", "GGGGGGGGGGGG.bbllb", "dddddddddddddbbbbl", ".kk.kk....kk..kk.." } },
    { 18, 4, { "....ssssssssss....", "..sslllllllllsss..", ".ssssssssssssssssl", "..b..b..b..b..b..." } },
};
static const Art over_water[NERAS] = {
    { 18, 5, { "............s.s...", ".............s....", "bb.....bbbbbbbbb..", ".bbb.bbbbbbbbbbkb.", "..bbbbbbbbbbbbbbb." } },
    { 10, 5, { "....n.....", "....h.w...", ".GG.hw....", "wwwwwwwwww", "WWWWWWWWWW" } },
    { 12, 7, { "....W.......", "....Wss.....", "....Wsss....", "....Wssss...", ".GG.W.......", "wwwwwwwwwwww", ".WWWWWWWWWW." } },
    { 16, 8, { ".....W....W.....", "...rrrrr.sssss..", "...sssss.rrrrr..", "...rrrrr.sssss..", ".....W....W....w",
               "wGGwwwwwwwwwwwww", ".wwwwwwwwwwwwww.", "..W.W.W.W.W.W..." } },
    { 20, 8, { "....W....W....W.....", "..sssss.sssss.sss...", ".ssssss.ssssss.ssss.", ".ssssss.ssssss.ssss.",
               "www.W....W....W...ww", "wwwwwwwwwwwwwwwwwww.", ".WyWyWyWyWyWyWyWWW..", "..WWWWWWWWWWWWWW...." } },
    { 24, 7, { "........rr...rr.........", "........kk...kk.........", "....ssssssssssssss......",
               "....slslslslslslss......", "kkkkkkkkkkkkkkkkkkkkkkkk", ".kkkkkkkkkkkkkkkkkkkkkk.", "..rrrrrrrrrrrrrrrrrrr..." } },
    { 28, 7, { ".ss.........................", ".ssGGGGGGGGGGGGGGGGGGGG.....", "sllGGGGGGGGGGGGGGGGGGGGGG...",
               "sssGGGGGGGGGGGGGGGGGGGGGG..b", "bbbbbbbbbbbbbbbbbbbbbbbbbbbb", ".bbbbbbbbbbbbbbbbbbbbbbbbb..",
               "..rrrrrrrrrrrrrrrrrrrrrr...." } },
    { 20, 6, { "......ssssssss......", "....sslllllllsss....", ".sssssssssssssssssl.", "...ssssssssssssss...",
               "....g........g......", "...ggg......ggg....." } },
};

static void draw_art(const Art *art, int x, int y, int id, bool flip)
{
    static const Rgb goods[] = { RGB(206, 100, 50), RGB(70, 130, 180), RGB(200, 176, 80), RGB(110, 150, 90),
                                 RGB(170, 80, 110) };
    for (int j = 0; j < art->h; j++)
        for (int i = 0; i < art->w; i++) {
            Rgb  c;
            bool lamp = false;
            switch (art->row[j][i]) {
            case 'w': c = RGB(156, 104, 62); break;
            case 'W': c = RGB(104, 66, 42); break;
            case 's': c = RGB(240, 236, 224); break;
            case 'r': c = RGB(196, 62, 50); break;
            case 'b': c = RGB(64, 104, 156); break;
            case 'g': c = RGB(130, 134, 142); break;
            case 'd': c = RGB(76, 80, 92); break;
            case '-': c = RGB(60, 60, 68); break;
            case 'k': c = RGB(26, 26, 32); break;
            case 'y': c = RGB(230, 190, 80); break;
            case 'h': c = id % 3 ? RGB(150, 108, 74) : RGB(110, 84, 66); break;
            case 'n': c = RGB(230, 184, 144); break;
            case 'l': c = light < 0.65f ? RGB(255, 226, 140) : RGB(90, 120, 150); lamp = light < 0.65f; break;
            case 'G': c = dim(goods[(id + i / 4) % 5], i % 4 == 3 ? 0.75f : 1); break;
            default: continue;
            }
            px(x + (flip ? art->w - 1 - i : i), y + j, lamp ? c : shade(c));
        }
}

/* ---- Explorers --------------------------------------------------------------- */

static void draw_explorer(const Explorer *e)
{
    static const Art plane = { 14, 5, { "r....rrrrrr...", "rr...d..d.....", "rrrrrrrrrrrrd.", ".....d..d...d.", "....rrrrrr...." } };
    static const Art jet = { 16, 4, { "ss..............", "sssssssssssssss.", "..slslslslslsssl", "......gggg......" } };
    int x = cell(2 * e->x), y = cell(2 * e->y);
    Rgb hue = roofs[e->id % COUNT(roofs)];

    switch (e->era) {
    case WILD: case FIRES: case VILLAGES: {         /* birds */
        Rgb  c = light > 0.5f ? RGB(40, 40, 52) : RGB(210, 206, 196);
        bool up = fmodf(now * 2.4f + (float)e->id * 0.1f, 1) < 0.5f;
        dot(x, 2 * y, c);
        for (int k = 1; k < 3; k++)
            dot(x - k, 2 * y + (up ? -k : k / 2), c), dot(x + k, 2 * y + (up ? -k : k / 2), c);
        break;
    }
    case TEMPLES: case CASTLES: {                   /* balloons */
        for (int j = -5; j <= 4; j++) {
            float v = j < 0 ? (float)j / 5.5f : (float)j / 6.5f;
            int   half = (int)(8 * sqrtf(1 - v * v));
            for (int i = -half; i <= half; i++)
                px(x + i, y - 5 + j, shade((i + 9) / 3 % 2 ? hue : RGB(244, 234, 210)));
        }
        box(x - 1, y + 1, 3, 2, shade(RGB(140, 96, 56)));
        if (fmodf(now + (float)e->id * 0.1f, 2.5f) < 0.6f)
            glow(x, y - 1, 3, RGB(255, 170, 60), 0.9f);
        break;
    }
    case STEAM:
        draw_art(&plane, x - 7, y - 2, e->id, e->vx < 0);
        break;
    case MODERN:
        draw_art(&jet, x - 8, y - 2, e->id, e->vx < 0);
        for (int k = 0; k < 14; k++)
            px_mix(x + (e->vx < 0 ? 9 + k : -9 - k), y - 1 + k / 5, RGB(240, 244, 250), 0.5f - 0.035f * (float)k);
        break;
    default:                                        /* rockets */
        box(x - 1, y - 8, 3, 1, shade(hue)), box(x - 2, y - 7, 4, 5, shade(RGB(236, 240, 246)));
        px(x, y - 9, shade(hue)), box(x - 3, y - 3, 6, 1, shade(hue));
        px(x - 1, y - 5, RGB(90, 200, 250));
        glow(x, y, 4, RGB(255, 160, 60), 0.9f);
        for (int k = 0; k < 7; k++)
            px_mix(x - 1 + rndi(3), y - 2 + k, k < 3 ? RGB(255, 246, 190) : RGB(255, 150, 60), 1 - 0.12f * (float)k);
    }
}

/* ---- Sky and planet ------------------------------------------------------------ */

static void draw_sky(void)
{
    bool  up = world.day < 0.6f;
    float t = up ? world.day / 0.6f : (world.day - 0.6f) / 0.4f, low = sinf(t * 3.1416f);
    float dusk = up ? clampf(1 - low * 2.2f, 0, 1) : clampf(0.6f - low * 3, 0, 1);
    int   last = (int)((float)gfx.h * 0.72f);

    /* A thin layer of air: space is black even by day. */
    float bright = floorf(light * 24) / 24;
    Rgb   space = mix(RGB(3, 4, 14), RGB(16, 34, 84), bright);
    Rgb   air = mix(mix(RGB(20, 28, 66), RGB(118, 186, 232), bright), RGB(250, 140, 90), 0.6f * floorf(dusk * 12) / 12);
    for (int y = 0; y < gfx.h; y++) {
        float f = clampf((float)y / (float)last, 0, 1);
        Rgb   c = mix(space, air, f * f);
        for (int x = 0; x < gfx.w; x++)
            gfx.px[y * gfx.w + x] = c;
    }
    for (int i = 0; i < gfx.w * gfx.h / 150; i++) {
        int   x = wrap((int)(hash(i, 1) * 5000) - (int)(world.clock * 0.7f), gfx.w);
        float down = hash(i, 2), a = clampf(1.1f - bright - down * 0.6f, 0, 1) * (0.5f + 0.5f * hash(i, 3));
        if (a > 0.1f)
            dot(x, (int)(down * 1.4f * (float)gfx.h), dim(fmodf(world.clock + (float)i, 40) < 0.4f ? RGB(255, 255, 255) : RGB(200, 206, 236), a));
    }

    float r = clampf((float)gfx.h / 15, 2, 6);
    int   x = (int)(t * ((float)gfx.w + 50)) - 25, y = (int)((float)gfx.h * (0.50f - 0.40f * low));
    if (up) {
        glow(x, y, r * 2.8f, RGB(255, 210, 130), 0.55f);
        for (int j = (int)-r; j <= (int)r; j++)
            for (int i = (int)(-2 * r); i <= (int)(2 * r); i++)
                if ((float)(i * i) / 4 + (float)(j * j) <= r * r)
                    px(x + i, y + j, mix(RGB(255, 250, 214), RGB(255, 170, 90), dusk));
    } else {
        moon(x, y, r, 1);
    }

    int drift = cell(world.clock * 2);
    for (int row = 0; row < gfx.h * 2 / 5; row++)       /* clouds */
        for (int i = 0; i < gfx.w; i += 2) {
            float fx = (float)(i + drift + 9000), edge = fabsf((float)row / ((float)gfx.h * 0.4f) - 0.55f);
            float n = 0.7f * noise2(fx / 32, (float)row / 5, 53) + 0.3f * noise2(fx / 10, (float)row / 2.5f, 54) - 0.35f * edge;
            float a = floorf(clampf((n - 0.52f) * 6, 0, 1) * 4) / 4 * (0.35f + 0.45f * bright);
            if (a > 0)
                px_mix(i, row, mix(RGB(70, 78, 120), RGB(255, 255, 255), bright), a),
                px_mix(i + 1, row, mix(RGB(70, 78, 120), RGB(255, 255, 255), bright), a);
        }
}

static const Art relic[NERAS] = {
    { 1, 1, { "." } },
    { 7, 3, { "s.....s", "sssssss", "s.....s" } },                       /* bone */
    { 6, 4, { ".hhhh.", "hhhhhh", "hyyyyh", ".hhhh." } },                 /* pot */
    { 9, 5, { "sssssssss", ".s.s.s.s.", ".s.s.s.s.", ".s.s...s.", "sssssssss" } },     /* temple */
    { 10, 3, { "..w.......", "wwwggggggg", "..w......." } },             /* sword */
    { 7, 5, { "..g.g..", ".ggggg.", "ggg.ggg", ".ggggg.", "..g.g.." } },             /* cog */
    { 12, 4, { "..bbbbb.....", ".bslbslb....", "bbbbbbbbbbb.", ".kk....kk..." } }, /* car */
    { 9, 6, { "....r....", "...sss...", "...sss...", "..ssssG..", "..s.ss...", ".r....r.." } },     /* rocket */
};

static void draw_planet(void)
{
    static const Rgb soil[] = { RGB(122, 82, 52), RGB(104, 68, 48), RGB(88, 62, 56), RGB(72, 54, 58), RGB(58, 46, 56) };
    int half_pan = cell(2 * fmodf(world.pan, RING));
    float beat = floorf(world.clock * 5) / 5;

    for (int x = 0; x < gfx.w; x++) {
        int at = wrap(x + half_pan, 2 * RING);
        int ground = cell(2 * world_ground((float)x / 2)), sea = cell(2 * world_sea((float)x / 2));

        for (int y = sea > 0 ? sea : 0; y < ground && y < gfx.h; y++) {
            float d = (float)(y - sea), glint = hash(at / 3 + (int)(beat * 2), y * 7);
            Rgb   c = mix(RGB(54, 140, 176), RGB(16, 52, 104), clampf(d / 6, 0, 1));
            if (y == sea)
                c = sinf((float)at * 0.4f + beat * 2) > 0.2f ? RGB(170, 220, 236) : RGB(110, 186, 214);
            if (y < sea + 2 && world.frost > 0.4f)
                c = RGB(206, 230, 244);
            else if (glint > 0.97f)
                c = add(c, RGB(120, 150, 160), 0.4f);
            px(x, y, shade(c));
        }
        for (int y = ground > 0 ? ground : 0; y < gfx.h; y++) {
            int   d = y - ground;
            float grain = hash(at, d);
            Rgb   c;
            if (d < 2 && ground <= sea) {
                c = mix(RGB(66, 124, 54), RGB(124, 166, 74), grain);
                if (d == 0 && hash(at, 8) < world.frost)
                    c = RGB(240, 246, 252);
                c = shade(c);
            } else if (d < 3) {
                c = shade(mix(RGB(196, 170, 116), RGB(224, 200, 146), grain));
            } else {
                int band = clampi((d + (int)(3 * noise1((float)at / 15, 91))) / 5, 0, COUNT(soil) - 1);
                c = dim(soil[band], 0.86f + 0.2f * grain);
                if (grain > 0.975f)
                    c = band > 2 && at % 3 == 0 ? RGB(230, 190, 80) : RGB(150, 140, 136);
                /* The core glows with the CPU. */
                float hot = clampf((float)(y - gfx.h) / (3 + 14 * haste) + 1.05f
                                   + 0.35f * (noise2((float)at / 9, (float)y / 4 + beat * 0.7f, 92) - 0.5f), 0, 1);
                if (hot > 0)
                    c = mix(c, mix(RGB(220, 60, 20), RGB(255, 206, 90), hot * haste), hot * (0.4f + 0.6f * haste));
            }
            px(x, y, c);
        }
    }
    for (int k = 0; k < world.npast; k++) {         /* what earlier peoples left */
        const Art *art = &relic[world.past[k].era];
        for (int x = -14; x < gfx.w; x++) {
            int at = wrap(x + half_pan, 2 * RING);
            if (at % 16 != 5 * k % 16 || hash(at, world.past[k].seed) > 0.2f)
                continue;
            int y = cell(2 * world_ground((float)x / 2)) + 4 + 5 * k + (int)(hash(at, 6) * 3);
            float was = light;
            light = 0.62f - 0.05f * (float)k;       /* always in the dark */
            draw_art(art, x, y, world.past[k].seed, hash(at, 7) < 0.5f);
            light = was;
        }
    }
}

static void draw_tree(int x, int base, int id)
{
    int tall = 4 + id % 4;
    Rgb leaf = mix(id % 2 ? RGB(40, 104, 58) : RGB(84, 134, 54), RGB(236, 244, 250), id % 5 ? 0.8f * world.frost : world.frost);

    px(x, base, shade(RGB(100, 72, 48)));
    for (int k = 0; k < tall; k++) {
        int half = id % 2 ? (tall - k) / 2 : k == 0 || k == tall - 1 ? 1 : 2;
        for (int i = -half; i <= half; i++)
            px(x + i, base - 1 - k, shade(i > 0 ? dim(leaf, 0.8f) : leaf));
    }
}

static void draw_plot(const Plot *p, int number, float middle)
{
    static void (*const build[NERAS])(int id) = { NULL, build_fires, build_village, build_temple, build_castle,
                                                  build_steam, build_modern, build_future };
    int x = cell(2 * middle), base = cell(2 * world_ground(middle)) - 1;

    for (int k = 0; k < 4; k++)                     /* trees, until they are felled */
        if (hash(number, 60 + k) < (p->era ? 0.18f : 0.8f)) {
            int tx = x - 10 + 6 * k + (int)(hash(number, 64 + k) * 4);
            draw_tree(tx, cell(2 * world_ground((float)tx / 2)) - 1, (int)(hash(number, 68 + k) * 1000));
        }
    if (p->era == 0)
        return;

    site.x = x, site.base = base, site.id = p->id, site.ruin = p->ruin, site.highest = 0;
    site.top = p->done < 1 ? 1 + (int)(p->done * 30) : 1000;
    build[p->era](p->id);
    if (p->done >= 1)
        return;

    /* Scaffold, and from the age of steam on a crane. */
    int high = site.highest + 2;
    Rgb pole = shade(p->era < STEAM ? RGB(170, 124, 76) : RGB(230, 180, 60));
    for (int k = 0; k <= high; k++)
        for (int side = 0; side < 3; side++)
            if (side != 1 || k % 4 == 3)
                px(x - 12 + 12 * side, base - k, pole);
    if (p->era >= STEAM) {
        int hook = (int)(8 + 6 * sinf(now * 0.8f));
        box(x - 12, base - high - 5, 1, 6, pole), box(x - 16, base - high - 5, 26, 1, pole);
        for (int k = 0; k < 3; k++)
            px(x - 12 + hook, base - high - 4 + k, pole);
        box(x - 13 + hook, base - high - 1, 3, 1, shade(RGB(150, 150, 160)));
    }
    if (rndi(3) == 0)                               /* hammer blows */
        px(x - 11 + rndi(22), base - site.highest - rndi(2), RGB(255, 240, 170));
}

static void uni_world_init(int w, int h, const Stats *s)
{
    gfx_init(w, h);
    world_init(w, h, s);
}

static void uni_world_frame(Canvas *c, const Stats *s, float dt)
{
    world_step(s, dt);
    light = world_light();
    now = world.clock;
    haste = s->heat;

    draw_sky();
    draw_planet();
    for (int again = 0; again <= world.w / RING; again++)
        for (int i = 0; i < NPLOTS; i++) {
            float x = world_middle(i, again);
            if (x >= -PLOT && !world.plot[i].sea)
                draw_plot(&world.plot[i], i, x);
        }

    for (int i = 0; i < world.nwalkers; i++) {
        const Walker *k = &world.walker[i];
        float ground = world_ground(k->x);
        if (ground >= world_sea(k->x))
            continue;
        static const Rgb coat[] = { RGB(220, 80, 70), RGB(80, 130, 210), RGB(230, 200, 90), RGB(240, 240, 240) };
        int x = cell(2 * k->x), y = 2 * cell(2 * ground) - 1;
        dot(x, y - 2, shade(RGB(240, 200, 160)));
        dot(x, y - 1, shade(coat[k->id % 4])), dot(x, y, shade(coat[k->id % 4]));
    }
    for (int i = 0; i < MAX_TRADERS; i++) {
        const Trader *t = &world.trader[i];
        if (!t->alive)
            continue;
        float ground = world_ground(t->x), sea = world_sea(t->x);
        bool  afloat = sea < ground;
        const Art *art = &(afloat ? over_water : over_land)[world.fall >= 0 ? WILD : world.era];
        int bob = afloat && fmodf(now * 0.8f + (float)t->id * 0.1f, 2) < 1;
        draw_art(art, cell(2 * t->x) - art->w / 2, cell(2 * (afloat ? sea : ground)) - art->h + (afloat ? 1 + bob : 0), t->id, false);
    }
    for (int i = 0; i < MAX_EXPLORERS; i++)
        if (world.explorer[i].alive)
            draw_explorer(&world.explorer[i]);

    if (world.fall >= 0 && world.fall < 4 && world.ending == METEOR) {
        float t = world.fall / 4;
        int   x = (int)((float)gfx.w * (0.95f - 0.4f * t)), y = (int)((float)gfx.h * 0.70f * t);
        for (int k = 14; k >= 0; k--)
            glow(x + 3 * k, y - 2 * k, 5 - 0.25f * (float)k, k < 4 ? RGB(255, 240, 200) : RGB(255, 120, 40), 1 - 0.06f * (float)k);
    }
    if (world.flash > 0)
        for (int i = 0; i < gfx.w * gfx.h; i++)
            gfx.px[i] = mix(gfx.px[i], world.flash > 0.5f ? RGB(255, 250, 230) : RGB(255, 170, 90), world.flash);
    gfx_present(c);

    char line[128];
    int  x, y, n = world_caption(line, sizeof line);
    if (n > c->w)
        n = snprintf(line, sizeof line, "%s", world.name);
    roam(world.clock, 1, c->w, c->h, n, &x, &y);
    for (int k = 0; k < n; k++)
        put_bg(c, x + k, y, (unsigned char)line[k], COLOUR_RGB | 0xf0e2bc, COLOUR_RGB | 0x16141f);
}

static void uni_world_release(void)
{
    gfx_release();
}

const Theme uni_world = { 10, uni_world_init, uni_world_frame, uni_world_release };
