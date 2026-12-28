/* Unicode dungeon: seen from above and a little from the front, by torchlight. See
 * dungeon.h for what drives it. */
#include <stdio.h>
#include <string.h>

#include "dungeon.h"
#include "gfx.h"
#include "noise.h"

#define TW 12                   /* size of a tile in pixels; looks square */
#define TH 6

static const struct { Rgb brick, floor, pool, glint; } look[NLOOKS] = {
    { RGB(168, 128, 92),  RGB(126, 106, 88),  RGB(30, 92, 120),  RGB(120, 200, 220) },     /* stone */
    { RGB(130, 112, 156), RGB(96, 88, 112),   RGB(56, 120, 60),  RGB(150, 230, 120) },     /* crypt */
    { RGB(104, 130, 84),  RGB(98, 96, 70),    RGB(28, 90, 90),   RGB(130, 210, 190) },     /* moss */
    { RGB(132, 170, 196), RGB(120, 142, 160), RGB(40, 110, 170), RGB(210, 240, 255) },     /* ice */
    { RGB(140, 78, 62),   RGB(92, 66, 60),    RGB(210, 70, 16),  RGB(255, 210, 80) },      /* embers */
    { RGB(150, 104, 58),  RGB(138, 72, 62),   RGB(40, 60, 110),  RGB(150, 170, 230) },     /* library */
};

typedef struct { int w, h; const char *row[11]; } Art;

/* A coat, B dark coat, C metal, D dark metal, S skin, H hair, W white, K black, R red,
 * G green, g dark green, P purple, Y gold, O orange, N brown, n dark brown, E eyes */
static const Art hero_art[2] = {
    { 12, 9, { "....CCCC....", "...CCCCCD...", "...HSSKS....", "....SSSS....", ".NNAAAAA..C.",
               ".NNAAAAAS.C.", ".NNYYYYY.CCC", "...BB.BB..N.", "...NN.NN...." } },
    { 12, 9, { "....CCCC....", "...CCCCCD...", "...HSSKS....", "....SSSS..C.", ".NNAAAAA..C.",
               ".NNAAAAAS.C.", ".NNYYYYY.CCC", "....BBB...N.", "....NNN....." } },
};
static const Art grave_art = { 10, 6, { "..DCCCD...", ".DCCCCCD..", ".CDDCDDC..", ".DCCCCCD..", ".CDDDDDC..", "GGgCCCgGG." } };

static const Art monster_art[NMONSTERS][2] = {
    [RAT] = { { 12, 4, { "........N.N.", "n..NNNNNNNN.", ".nNNNNNNNENS", "...n..n..n.." } },
              { 12, 4, { "........N.N.", ".n.NNNNNNNN.", "n.NNNNNNNENS", "..n..n..n..." } } },
    [BAT] = { { 14, 5, { "P...........P.", "PPP..P.P..PPP.", ".PPPPPPPPPPP..", "...PPRPRPP....", ".....PPP......" } },
              { 14, 5, { ".....P.P......", "...PPPPPPP....", ".PPPPRPRPPPP..", "PPP..PPP..PPP.", "P...........P." } } },
    [SLIME] = { { 12, 5, { "............", "...GGGGGG...", "..GWGGGGWG..", ".GGKGGGGKGG.", "ggGGGGGGGGgg" } },
                { 12, 5, { "....GGGG....", "..GGGGGGGG..", "..GWGGGGWG..", "..GKGGGGKG..", ".ggGGGGGGgg." } } },
    [SPIDER] = { { 14, 5, { "K..K......K..K", ".K..KKKKKK..K.", "..KKKRKKRKKK..", ".K..KKKKKK..K.", "K..K......K..K" } },
                 { 14, 5, { ".K..K....K..K.", "K...KKKKKK...K", "..KKKRKKRKKK..", "K...KKKKKK...K", ".K..K....K..K." } } },
    [SKELETON] = { { 12, 9, { "....WWWW....", "...WWWWWW...", "...WKWWKW...", "....WWWW....", "..W.WKKW.W..",
                              ".W..WWWW..WC", "....WKKW...C", "...W....W..C", "...W....W..." } },
                   { 12, 9, { "....WWWW....", "...WWWWWW...", "...WKWWKW...", "....WWWW...C", "..W.WKKW.W.C",
                              ".W..WWWW.W.C", "....WKKW....", "....W..W....", "...W....W..." } } },
    [GOBLIN] = { { 12, 8, { "............", "G..GGGGGG..G", ".GGGYGGYGGG.", "...GGGGGG...", "..NNNNNNNN..",
                            ".G.NNNNNN.GC", "...NN..NN..C", "...GG..GG..." } },
                 { 12, 8, { "G..GGGGGG..G", ".GGGYGGYGGG.", "...GGGGGG..C", "..NNNNNNNNGC", ".G.NNNNNN..C",
                            "...NNNNNN...", "....NN.NN...", "....GG.GG..." } } },
    [GHOST] = { { 12, 8, { "....WWWW....", "..WWWWWWWW..", "..WKKWWKKW..", "..WKKWWKKW..", ".WWWWKKWWWW.",
                           ".WWWWWWWWWW.", ".WWWWWWWWWW.", ".W..WW..WW.." } },
                { 12, 8, { "....WWWW....", "..WWWWWWWW..", "..WKKWWKKW..", "..WKKWWKKW..", ".WWWWWWWWWW.",
                           ".WWWWKKWWWW.", ".WWWWWWWWWW.", "..WW..WW..W." } } },
    [OGRE] = { { 18, 11, { "......OOOOOO......", ".....OOOOOOOO.....", ".....OYYOOYYO.....", ".....OOOOOOOO..NN.",
                           "...OOOWOOOOWOOO.NN", "..OOONNNNNNNNOOONN", "..OO.NNNNNNNN.OONN", ".....NNNNNNNN..NN.",
                           ".....nnnnnnnn.....", ".....OO....OO.....", "....OOO....OOO...." } },
               { 18, 11, { "..................", "......OOOOOO...NN.", ".....OOOOOOOO..NNN", ".....OYYOOYYO..NNN",
                           ".....OOOOOOOO..NN.", "...OOOWOOOOWOOOOO.", "..OOONNNNNNNNOOO..", "..OO.NNNNNNNN.....",
                           ".....nnnnnnnn.....", "......OO..OO......", ".....OOO..OOO....." } } },
};
static const Art item_art[NITEMS] = {
    [COINS] = { 8, 3, { "...YY...", ".YYOYYY.", "YYOYYOYY" } },
    [GEM] = { 6, 4, { ".CWWC.", "CCWCCC", ".CCCC.", "..CC.." } },
    [POTION] = { 6, 5, { "..NN..", "..WW..", ".WRRW.", "WRRRRW", ".WWWW." } },
    [SCROLL] = { 8, 4, { "WWWWWWWN", ".WNNNWW.", ".WWNNNW.", "NWWWWWWW" } },
    [CHEST] = { 10, 5, { ".NNNNNNNN.", "NNNNYYNNNN", "YYYYKKYYYY", "NNNNYYNNNN", "nnnnnnnnnn" } },
};
static const Rgb magic[NSPELLS][2] = {
    { RGB(255, 130, 40), RGB(255, 236, 160) }, { RGB(80, 180, 255), RGB(230, 250, 255) },
    { RGB(200, 120, 255), RGB(255, 240, 255) },
};

static int    left, top;        /* map pixel in the corner of the screen */
static float *glows;            /* light per tile of the screen, for a smooth picture */
static int    gw, gh, gx, gy;

/* ---- Light ---------------------------------------------------------------------- */

static void take_light(void)
{
    gx = cell((float)left / TW) - 1;
    gy = cell((float)top / TH) - 1;
    for (int y = 0; y < gh; y++)
        for (int x = 0; x < gw; x++)
            glows[y * gw + x] = dungeon_spot(gx + x, gy + y)->light;
}

/* Between the middles of tiles. */
static float light_at(int px_x, int px_y)
{
    float x = ((float)(left + px_x) + 0.5f) / TW - 0.5f - (float)gx, y = ((float)(top + px_y) + 0.5f) / TH - 0.5f - (float)gy;
    int   i = clampi((int)x, 0, gw - 2), j = clampi((int)y, 0, gh - 2);
    float u = clampf(x - (float)i, 0, 1), v = clampf(y - (float)j, 0, 1);
    const float *g = glows + j * gw + i;
    return lerpf(lerpf(g[0], g[1], u), lerpf(g[gw], g[gw + 1], u), v);
}

static Rgb tint(Rgb c, float light, bool seen)
{
    /* Remembered places are dim and blue, lit ones have the warmth of the torch. */
    Rgb dark = seen ? mix(RGB(6, 7, 14), RGB((c >> 16 & 255) / 3, (c >> 8 & 255) / 3, (c & 255) / 2), 0.42f) : RGB(5, 5, 9);
    if (light <= 0)
        return dark;
    Rgb warm = RGB((c >> 16 & 255), (c >> 8 & 255) * 235 / 255, (c & 255) * 196 / 255);
    return mix(dark, warm, light);
}

/* ---- Tiles ----------------------------------------------------------------------- */

static Rgb bricks(int x, int u, int v, int seed)        /* u, v: pixel in the tile */
{
    int  course = v / 2, at = u + (course % 2) * 3 + x * TW;
    bool joint = at % 6 == 0;
    Rgb  c = dim(look[dungeon.look].brick, 0.72f + 0.28f * hash(at / 6, course + 7 * seed));
    return joint ? dim(c, 0.62f) : v % 2 ? dim(c, 0.86f) : c;
}

static Rgb tile_pixel(const Spot *p, int x, int y, int u, int v)
{
    Rgb   floor = look[dungeon.look].floor;
    float grain = hash(x * TW + u, y * TH + v);
    int   under = dungeon_spot(x, y + 1)->tile;

    switch (p->tile) {
    case WALL:
        if (under > WALL)                       /* its front, with a rim on top */
            return v == 0 ? mix(look[dungeon.look].brick, RGB(255, 240, 220), 0.30f) : bricks(x, u, v - 1, y);
        return dim(look[dungeon.look].brick, 0.34f + 0.08f * grain);
    case POOL: {
        float wave = noise2((float)(x * TW + u) / 5 + dungeon.clock * 0.5f, (float)(y * TH + v) / 1.6f - dungeon.clock * 0.3f, 33);
        if (v == 0 && dungeon_spot(x, y - 1)->tile != POOL)
            return dim(floor, 0.4f);
        return mix(look[dungeon.look].pool, look[dungeon.look].glint, wave > 0.72f ? 0.7f : wave * 0.25f);
    }
    case STAIRS:
        return dim(RGB(190, 180, 170), v % 2 ? 0.30f + 0.10f * (float)(TH - v) : 0.45f + 0.10f * (float)(TH - v));
    default: break;
    }

    /* Flagstones, and now and then something lying about. */
    float stone = hash(x, y);
    bool  joint = v == TH - 1 || u == (y % 2 ? 3 : 9);
    Rgb   c = dim(floor, (joint ? 0.66f : 0.86f) + 0.14f * stone + 0.08f * grain);
    if (dungeon.look == 5 && v != TH - 1)       /* carpets in the library */
        c = mix(c, u % 6 == v % 3 ? RGB(200, 160, 80) : RGB(140, 40, 44), 0.5f);
    if (stone > 0.965f && v > 1 && v < 5 && u > 2 && u < 9)     /* bones */
        c = (u + v) % 3 == 0 || v == 3 ? RGB(214, 206, 184) : c;
    else if (stone > 0.93f && grain < 0.4f)     /* moss, frost, ash */
        c = mix(c, look[dungeon.look].glint, 0.35f);
    if (dungeon_spot(x, y - 1)->tile == WALL && v == 0)
        c = dim(c, 0.6f);                       /* shadow of the wall */
    return c;
}

static void draw_map(void)
{
    for (int y = 0; y < gfx.h; y++)
        for (int x = 0; x < gfx.w; x++) {
            int   mx = left + x, my = top + y, tx = cell((float)mx / TW), ty = cell((float)my / TH);
            const Spot *p = dungeon_spot(tx, ty);
            if (p->tile == ROCK || !p->seen) {
                gfx.px[y * gfx.w + x] = RGB(5, 5, 9);
                continue;
            }
            /* The light flickers a little, in steps so that little is redrawn. */
            float l = light_at(x, y) * (0.95f + 0.05f * sinf(floorf(dungeon.clock * 3) * 1.7f));
            l = floorf(clampf(l * 1.25f, 0, 1) * 14 + 0.5f) / 14;
            Rgb c = tile_pixel(p, tx, ty, mx - tx * TW, my - ty * TH);
            if (p->tile == POOL && dungeon.look == 4)
                l = clampf(l, 0.35f, 1);        /* lava shines by itself */
            gfx.px[y * gfx.w + x] = tint(c, l, true);
        }
}

/* ---- Things that stand up --------------------------------------------------------- */

/* x: middle, y: feet, in screen pixels. */
static void draw_art(const Art *art, int x, int y, bool flip, float light, bool hurt, Rgb coat, float solid)
{
    for (int j = 0; j < art->h; j++)
        for (int i = 0; i < art->w; i++) {
            Rgb c;
            switch (art->row[j][i]) {
            case 'A': c = coat; break;
            case 'B': c = dim(coat, 0.6f); break;
            case 'C': c = RGB(200, 210, 224); break;
            case 'D': c = RGB(120, 128, 144); break;
            case 'S': c = RGB(236, 190, 150); break;
            case 'H': c = RGB(150, 84, 40); break;
            case 'W': c = RGB(236, 234, 224); break;
            case 'K': c = RGB(22, 20, 28); break;
            case 'R': c = RGB(230, 50, 60); break;
            case 'G': c = RGB(104, 186, 78); break;
            case 'g': c = RGB(56, 110, 50); break;
            case 'P': c = RGB(140, 96, 168); break;
            case 'Y': c = RGB(250, 208, 70); break;
            case 'O': c = RGB(196, 122, 74); break;
            case 'N': c = RGB(140, 96, 58); break;
            case 'n': c = RGB(92, 62, 42); break;
            case 'E': c = RGB(255, 70, 50); break;
            default: continue;
            }
            if (hurt)
                c = mix(c, RGB(255, 90, 70), 0.65f);
            px_mix(x - art->w / 2 + (flip ? art->w - 1 - i : i), y - art->h + 1 + j, tint(c, light, false), solid);
        }
}

static int to_x(float tile)     /* middle of a tile, and its lower edge */
{
    return cell((tile + 0.5f) * TW) - left;
}

static int to_y(float tile)
{
    return cell((tile + 1) * TH) - 2 - top;
}

static float bright(float x, float y)
{
    return clampf(1.3f * dungeon_spot((int)(x + 0.5f), (int)(y + 0.5f))->light, 0, 1);
}

static void draw_fixture(const Spot *p, int x, int y)
{
    int   sx = to_x((float)x), sy = to_y((float)y) + 1;
    float l = clampf(p->light * 1.25f, 0, 1);

    if (p->tile == PILLAR) {
        for (int j = 0; j < 11; j++)
            for (int i = -3; i <= 2; i++) {
                bool cap = j == 0 || j == 10;
                if (cap || (i > -3 && i < 2))
                    px(sx + i, sy - j, tint(dim(mix(look[dungeon.look].brick, RGB(210, 210, 210), 0.5f), cap ? 1 : 0.95f - 0.12f * (float)(i + 2)), l, true));
            }
    } else if (p->tile == DOOR) {
        bool sideways = dungeon_spot(x - 1, y)->tile > WALL || dungeon_spot(x + 1, y)->tile > WALL;
        int  wide = sideways ? 4 : (int)(10 * (1 - p->open)) + 2, tall = sideways ? 9 - (int)(5 * p->open) : 8;
        for (int j = 0; j < tall; j++)
            for (int i = 0; i < wide; i++)
                px(sx - (sideways ? 2 : 6) + i, sy - j,
                   tint(j == tall / 2 && i == wide - 2 ? RGB(240, 200, 90) : dim(RGB(170, 112, 62), i % 3 == 2 ? 0.6f : j == 1 || j == tall - 2 ? 0.75f : 1), l, true));
        if (p->open > 0.1f && l > 0)
            glow(sx, sy - 2, 5, RGB(255, 190, 100), 0.35f * p->open * l);
    } else if (p->tile == WALL && hash(x, y + 800) < 0.09f && dungeon_spot(x, y + 1)->tile == FLOOR) {
        float beat = 0.8f + 0.2f * sinf(dungeon.clock * 9 + (float)x);        /* a torch on the wall */
        px(sx, sy - 1, RGB(110, 76, 48)), px(sx, sy - 2, RGB(110, 76, 48));
        glow(sx, sy - 3, 5, RGB(255, 140, 50), 0.55f * beat);
        px(sx, sy - 3, RGB(255, 200, 90)), px(sx - 1, sy - 3, RGB(255, 140, 50));
        px(sx - (fmodf(dungeon.clock * 6, 2) < 1), sy - 4, RGB(255, 236, 150));
    }
}

static void draw_hero(void)
{
    static const Rgb coat[] = { RGB(60, 110, 200), RGB(190, 60, 56), RGB(70, 150, 90), RGB(150, 90, 190) };
    const Hero *h = &dungeon.hero;
    int  x = to_x(h->x), y = to_y(h->y);
    bool walking = fabsf(h->x - (float)h->tx) + fabsf(h->y - (float)h->ty) > 0.01f;

    if (h->dead >= 0) {
        draw_art(&grave_art, x, y, false, 0.9f, false, 0, 1);
        return;
    }
    px_mix(x - 3, y + 1, 0, 0.5f), px_mix(x + 2, y + 1, 0, 0.5f);
    draw_art(&hero_art[walking && fmodf(dungeon.clock * 6, 2) < 1], x, y, h->way < 0, 1, h->hurt > 0,
             coat[(h->name[0] + h->name[1]) % 4], 1);
    int full = (int)(dungeon.pack * 4.9f);              /* the backpack swells */
    for (int j = 0; j < 1 + full; j++)
        for (int i = 0; i < 2 + full / 2; i++)
            px(x + (h->way > 0 ? -5 - i : 4 + i), y - 2 - j, tint(j == full ? RGB(190, 140, 84) : RGB(146, 98, 56), 1, false));
    if (h->swing > 0)                                   /* a blow */
        for (int k = 0; k < 9; k++) {
            float a = ((float)k / 8 - 0.5f) * 2 + (h->aim_x ? (h->aim_x > 0 ? 0 : 3.1416f) : h->aim_y > 0 ? 1.5708f : -1.5708f);
            px_mix(x + (int)(11 * cosf(a)), y - 3 + (int)(5.5f * sinf(a)), RGB(255, 255, 240), 0.9f - 0.07f * (float)k);
        }
}

static void uni_dungeon_init(int w, int h, const Stats *s)
{
    (void)s;
    gfx_init(w, h);
    gw = gfx.w / TW + 4;
    gh = gfx.h / TH + 4;
    glows = renew(glows, (size_t)(gw * gh), sizeof *glows);
    dungeon_init();
}

static void uni_dungeon_frame(Canvas *c, const Stats *s, float dt)
{
    float reach = clampf((float)gfx.h / TH * 0.62f, 3.5f, 9);
    dungeon_step(s, dt, reach * 1.15f, reach);
    left = cell((dungeon.cam_x + 0.5f) * TW) - gfx.w / 2;
    top = cell((dungeon.cam_y + 0.5f) * TH) - gfx.h / 2;
    take_light();
    draw_map();

    const Hero *h = &dungeon.hero;
    for (int y = gy; y < gy + gh + 1; y++) {            /* from back to front */
        for (int x = gx; x < gx + gw; x++) {
            const Spot *p = dungeon_spot(x, y);
            if (p->seen)
                draw_fixture(p, x, y);
        }
        for (int i = 0; i < MAX_ITEMS; i++) {
            const Item *k = &dungeon.item[i];
            if (!k->alive || k->y != y || !dungeon.map[y][k->x].seen)
                continue;
            int sx = to_x((float)k->x), drop = k->age < 0.4f ? (int)((0.4f - k->age) * 30) : 0;
            draw_art(&item_art[k->type], sx, to_y((float)y) - drop, false, clampf(bright((float)k->x, (float)y), 0.25f, 1), false, 0, 1);
            if (fmodf(dungeon.clock + (float)i * 0.4f, 1.6f) < 0.25f)
                dot(sx + rndi(7) - 3, 2 * (to_y((float)y) - rndi(5)), RGB(255, 255, 220));
        }
        for (int i = 0; i < MAX_MONSTERS; i++) {
            const Monster *m = &dungeon.monster[i];
            float l = m->alive ? bright(m->x, m->y) : 0;
            if (l <= 0 || (int)(m->y + 0.5f) != y)
                continue;
            int up = m->type == BAT ? 3 + (int)(2 * sinf(dungeon.clock * 5 + (float)m->id)) : m->type == GHOST ? 1 : 0;
            draw_art(&monster_art[m->type][fmodf(dungeon.clock * 4 + (float)m->id * 0.37f, 2) < 1], to_x(m->x), to_y(m->y) - up,
                     m->x > h->x, l, m->hurt > 0, 0, m->type == GHOST ? 0.6f : 1);
        }
        if ((int)(h->y + 0.5f) == y)
            draw_hero();
    }

    for (int i = 0; i < MAX_SPELLS; i++) {
        const Spell *b = &dungeon.spell[i];
        if (!b->alive)
            continue;
        for (int k = 4; k >= 0; k--) {
            int x = to_x(b->x - b->vx * 0.03f * (float)k), y = to_y(b->y - b->vy * 0.03f * (float)k) - 3;
            glow(x, y, 3.5f - 0.5f * (float)k, magic[b->type][0], 0.8f - 0.15f * (float)k);
            if (k < 2)
                px(x, y, magic[b->type][1]), px(x + 1, y, magic[b->type][1]);
        }
    }
    for (int i = 0; i < MAX_BURSTS; i++) {
        const Burst *b = &dungeon.burst[i];
        if (b->age <= 0 || b->age > 0.5f)
            continue;
        Rgb   hue = b->type < NSPELLS ? magic[b->type][0] : b->type == NSPELLS ? RGB(210, 60, 60) : RGB(255, 220, 110);
        int   x = to_x(b->x), y = to_y(b->y) - 2;
        if (b->type != NSPELLS)
            glow(x, y, 5, hue, 1 - 2 * b->age);
        for (int k = 0; k < 14; k++) {
            float a = (float)k * 0.449f, r = b->age * (14 + 10 * hash(k, i));
            dot(x + (int)(2 * r * cosf(a)), 2 * y + (int)(2 * r * sinf(a) + 30 * b->age * b->age), mix(hue, RGB(255, 255, 255), 0.5f - b->age));
        }
    }
    gfx_present(c);

    char line[160];
    int  x, y, n = dungeon_caption(line, sizeof line);
    if (n > c->w)
        n = snprintf(line, sizeof line, " HP %d ", (int)h->hp);
    roam(dungeon.clock, 1, c->w, c->h, n, &x, &y);
    for (int k = 0; k < n; k++) {
        const char *open = strchr(line, '[');
        bool in_pack = open && k > open - line && line[k] != ']' && line[k] != '.' && k < open - line + PACK + 1;
        put_bg(c, x + k, y, (unsigned char)line[k], COLOUR_RGB | (in_pack ? 0xffd060u : 0xe0d0b0u), COLOUR_RGB | 0x1a1410);
    }
}

static void uni_dungeon_release(void)
{
    FREE(glows);
    gfx_release();
}

const Theme uni_dungeon = { 12, uni_dungeon_init, uni_dungeon_frame, uni_dungeon_release };
