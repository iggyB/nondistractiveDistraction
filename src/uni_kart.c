/* Unicode kart race. See kart.h for what the CPU and the network do. */
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "gfx.h"
#include "kart.h"
#include "noise.h"

/* ---- Courses ------------------------------------------------------------- */

enum { ROUND_HILLS, MESAS, SHARP, BLOCKS };
enum { TREE, FIR, TOADSTOOL, CACTUS, PALM, PARASOL, CRYSTAL, SNOWMAN, TOWER, LAMP, SPIRE, STAR, BUSH };

static const struct {
    Rgb  sky_top, sky_low, hill_far, hill_near;
    Rgb  ground1, ground2, road1, road2, kerb1, kerb2, line;
    int  hills;
    bool stars, clouds;
    Rgb  disc;                          /* sun, moon or planet */
    int  scenery[4];
} look[NCOURSES] = {
    [MEADOW] = { RGB(58, 132, 222), RGB(186, 226, 250), RGB(112, 172, 160), RGB(66, 140, 84),
                 RGB(74, 166, 66), RGB(64, 150, 58), RGB(104, 106, 116), RGB(98, 100, 110),
                 RGB(222, 52, 48), RGB(246, 246, 246), RGB(240, 240, 240),
                 ROUND_HILLS, false, true, RGB(255, 246, 200), { TREE, TOADSTOOL, BUSH, TREE } },
    [DESERT] = { RGB(74, 120, 190), RGB(250, 206, 142), RGB(200, 126, 92), RGB(172, 90, 60),
                 RGB(222, 174, 104), RGB(212, 162, 92), RGB(134, 112, 98), RGB(126, 104, 92),
                 RGB(214, 96, 40), RGB(250, 226, 170), RGB(250, 232, 190),
                 MESAS, false, false, RGB(255, 236, 170), { CACTUS, CACTUS, SPIRE, BUSH } },
    [SNOW]   = { RGB(104, 140, 196), RGB(220, 232, 246), RGB(170, 190, 220), RGB(206, 220, 238),
                 RGB(236, 242, 250), RGB(222, 232, 244), RGB(134, 154, 182), RGB(126, 146, 174),
                 RGB(52, 110, 206), RGB(250, 250, 255), RGB(250, 250, 255),
                 SHARP, false, true, RGB(255, 252, 240), { FIR, FIR, SNOWMAN, CRYSTAL } },
    [CITY]   = { RGB(10, 8, 34), RGB(92, 40, 116), RGB(44, 30, 84), RGB(26, 20, 54),
                 RGB(40, 40, 60), RGB(36, 36, 54), RGB(54, 54, 72), RGB(48, 48, 66),
                 RGB(250, 60, 190), RGB(60, 230, 250), RGB(250, 226, 110),
                 BLOCKS, true, false, RGB(236, 232, 214), { TOWER, LAMP, TOWER, LAMP } },
    [BEACH]  = { RGB(46, 160, 226), RGB(196, 240, 246), RGB(70, 176, 206), RGB(40, 146, 186),
                 RGB(244, 222, 162), RGB(236, 212, 150), RGB(150, 132, 116), RGB(142, 124, 110),
                 RGB(250, 140, 50), RGB(250, 250, 244), RGB(250, 246, 230),
                 ROUND_HILLS, false, true, RGB(255, 250, 214), { PALM, PALM, PARASOL, BUSH } },
    [LAVA]   = { RGB(30, 6, 12), RGB(176, 52, 22), RGB(78, 26, 28), RGB(48, 16, 22),
                 RGB(66, 40, 42), RGB(58, 34, 38), RGB(88, 78, 84), RGB(80, 70, 78),
                 RGB(250, 150, 30), RGB(170, 30, 20), RGB(250, 200, 90),
                 SHARP, false, false, RGB(250, 120, 50), { SPIRE, SPIRE, CRYSTAL, SPIRE } },
    [STARS]  = { RGB(6, 4, 26), RGB(40, 18, 84), RGB(58, 28, 110), RGB(34, 18, 76),
                 RGB(14, 10, 42), RGB(12, 8, 36), RGB(90, 70, 170), RGB(80, 60, 160),
                 RGB(255, 240, 140), RGB(250, 250, 255), RGB(255, 255, 255),
                 ROUND_HILLS, true, false, RGB(150, 200, 255), { STAR, STAR, CRYSTAL, STAR } },
};

/* ---- Pixel art: square pixels, scaled to any size ------------------------- */

typedef struct { const char *const *row; int w, h; float width; } Art;  /* width: units */
#define ART(name, w, h, width) { name, w, h, width }

/* A paint, B darker paint, H helmet, h its stripe, E ears, K tyre, k its shine,
 * S suit, M metal, F flame or exhaust, V visor. The first row belongs to the driver. */
static const char *const kart_rear[] = {
    "..................",
    "......HHHHHH......",
    ".....HHHhhHHH.....",
    ".....HHHhhHHH.....",
    ".....HHHhhHHH.....",
    "......HHHHHH......",
    ".....SSSSSSSS.....",
    "....SSSSSSSSSS....",
    "..BAAAAAAAAAAAAB..",
    "KKkAAMMMMMMMMAAkKK",
    "KKkAAAAAAAAAAAAkKK",
    "KKkBAAAAAAAAAABkKK",
    "KKkBBMFMBBMFMBBkKK",
    "KKK............KKK",
};
static const char *const kart_side[] = {
    "..................",
    "......HHHHHH......",
    ".....HHHHHVVV.....",
    ".....HHHHHVVV.....",
    ".....HHHHHHVV.....",
    "......HHHHHH......",
    ".....SSSSSSS......",
    "....SSSSSSSSS.....",
    "MBBAAAAAAAAAAAA...",
    "MBAAAAAAAAAAAAAAB.",
    "FBKKKKAAAAAKKKKAAB",
    "..KkkKBBBBBKkkKBB.",
    "..KkkK.....KkkK...",
    "..KKKK.....KKKK...",
};
static const char *const ears[4] = {        /* cat, frog, rabbit, robot */
    ".....EE....EE.....",
    "....EEE....EEE....",
    "......EE..EE......",
    "........EE........",
};
static const char *const tree[] = {
    "...GGGGG...", "..GGGGGGG..", ".GGLGGGGGG.", "GGLLGGGGGGD", "GGGGGGLGGDD",
    "GGGGGLLGGDD", ".GGGGGGGDD.", "..GGGGDDD..", "....TT.....", "....TT.....", "....TT.....",
};
static const char *const fir[] = {
    ".....W.....", "....WGD....", "....GGD....", "...WWGGD...", "...GGGGD...", "..WWWGGGD..",
    "..GGGGGGD..", ".WWWGGGGGD.", ".GGGGGGGGD.", "WWGGGGGGGGD", ".....T.....", ".....T.....",
};
static const char *const toadstool[] = {
    "...CCCCC...", ".CCCWWCCCC.", "CCCCWWCCCWC", "CWCCCCCCCWC", "CWWCCWWCCCC", ".CCCCWWCCC.",
    "...PPPPP...", "...PPPPp...", "...PPPPp...", "..PPPPPpp..",
};
static const char *const cactus[] = {
    "....GG....", "...GGLD...", "...GGLD...", "G..GGLD..G", "GL.GGLD.GD", "GL.GGLDGGD",
    "GGGGGLDGD.", ".GGGGLD...", "...GGLD...", "...GGLD...", "...GGLD...",
};
static const char *const palm[] = {
    "..GG...GGG...", ".GGGG.GGGGG..", "GG.GGGGG..GG.", "G..GGGGGG..G.", "..GG.TT.GG...", ".GG..TT..GG..",
    ".G...TT...G..", "....TT.......", "....TT.......", "....TT.......", "...TT........", "...TT........",
};
static const char *const parasol[] = {
    "......W......", "...CCWWWCC...", ".CCCCWWWCCCC.", "CCCWWWWWWWCCC", "......T......", "......T......",
    "......T......", "...YYYTYYY...", "..YYYYYYYYY..",
};
static const char *const crystal[] = {
    "...LL....", "..LLCC...", "..LLCC.L.", ".LLLCCLLC", ".LLLCCLLC", ".LLCCDLCC", "LLLCCDLCD", "LLCCDDCCD", "LCCCDDCDD",
};
static const char *const snowman[] = {
    "..KKKK..", "..KKKK..", ".KKKKKK.", "..WWWW..", "..WKWK..", "..WWOO..", ".RRRRRR.", ".WWWWWw.", "WWWKWWww", "WWWKWWww", ".WWWWww.",
};
static const char *const lamp[] = {
    ".YYYY...", "YYYYYY..", ".MMMM...", "...MM...", "....M...", "....M...", "....M...", "....M...", "....M...",
    "....M...", "....M...", "....M...", "...MMM..",
};
static const char *const spire[] = {
    "....F....", "...FF....", "...LFD...", "..LLFDD..", "..LRFDD..", "..LRRFD..", ".LLRRFDD.", ".LRRRDFD.", "LLRRRDDDD", "LRRRRRDDD",
};
static const char *const star[] = {
    ".....Y.....", ".....Y.....", "....YYY....", "YYYYYYYYYYY", ".YYYWYYYYO.", "..YWYYYYO..",
    "..YYYYYYO..", ".YYYO.YYYO.", ".YO.....YO.",
};
static const char *const bush[] = { "...GGG.....", ".GGLGGGGG..", "GGLLGGGGGGD", "GGGGGGLGGDD", "GGGGGGGGDDD" };

static const Art scenery[] = {
    [TREE] = ART(tree, 11, 11, 4.4f),       [FIR] = ART(fir, 11, 12, 4.0f),
    [TOADSTOOL] = ART(toadstool, 11, 10, 3.8f), [CACTUS] = ART(cactus, 10, 11, 2.8f),
    [PALM] = ART(palm, 13, 12, 5.2f),       [PARASOL] = ART(parasol, 13, 9, 3.8f),
    [CRYSTAL] = ART(crystal, 9, 9, 2.8f),   [SNOWMAN] = ART(snowman, 8, 11, 2.2f),
    [LAMP] = ART(lamp, 8, 13, 2.6f),        [SPIRE] = ART(spire, 9, 10, 3.4f),
    [STAR] = ART(star, 11, 9, 2.6f),        [BUSH] = ART(bush, 11, 5, 2.8f),
};

static const char *const coin[] = { ".YYYY.", "YYWWOO", "YWYYOO", "YWYYOO", "YYYYOO", ".YOOO." };
static const char *const gift[] = {
    ".RR...RR.", "..RR.RR..", "CCCCRCCCC", "CCCCRCCCC", "CCCCRCCCC", "RRRRRRRRR", "CCCCRCCCD", "CCCCRCCCD", "CCCCRCDDD",
};
static const char *const peel[] = { "...T...", "...YY..", "..YYYO.", ".YYOYYO", "YY..O.Y" };

/* ---- Drawing ------------------------------------------------------------- */

static float haze_of(float z)
{
    return clampf((z - 45) / VIEW, 0, 0.7f);
}

/* Draw art with its feet at (x, y), `wide` pixels across, fading into the haze. */
static void draw_art(const Art *art, float x, float y, float wide, float squeeze, float lean, float fade,
                     Rgb haze, Rgb (*key)(char ch, const void *ctx), const void *ctx)
{
    /* A pixel is half as wide as it is tall. */
    int w = (int)(wide * squeeze + 0.5f), h = (int)(wide / 2 * (float)art->h / (float)art->w + 0.5f);
    int bottom = cell(y);

    w = w > 0 ? w : 1;
    h = h > 0 ? h : 1;
    for (int j = 0; j < h; j++) {
        const char *row = art->row[j * art->h / h];
        int left = cell(x - (float)w / 2 + lean * (float)(h - j) / (float)h);
        int sy = bottom - h + 1 + j;
        if (sy < 0 || sy >= gfx.h)
            continue;
        for (int i = 0; i < w; i++) {
            char ch = row[i * art->w / w];
            if (ch == '.')
                continue;
            Rgb c = key(ch, ctx);
            if (c != NO_COLOUR)
                px(left + i, sy, mix(c, haze, fade));
        }
    }
}

static const Rgb paint[8][3] = {            /* kart, helmet, ears */
    { RGB(226, 48, 52),  RGB(250, 250, 250), RGB(240, 150, 60) },
    { RGB(52, 176, 84),  RGB(120, 210, 90),  RGB(120, 210, 90) },
    { RGB(246, 196, 44), RGB(250, 240, 230), RGB(250, 200, 210) },
    { RGB(60, 120, 230), RGB(180, 190, 206), RGB(250, 90, 70) },
    { RGB(250, 130, 40), RGB(70, 70, 86),    RGB(70, 70, 86) },
    { RGB(166, 84, 214), RGB(250, 160, 200), RGB(250, 160, 200) },
    { RGB(50, 200, 206), RGB(160, 110, 74),  RGB(160, 110, 74) },
    { RGB(244, 110, 170), RGB(250, 220, 90), RGB(200, 120, 240) },
};

static Rgb kart_key(char ch, const void *ctx)
{
    int id = *(const int *)ctx % 8;
    switch (ch) {
    case 'A': return paint[id][0];
    case 'B': return dim(paint[id][0], 0.62f);
    case 'H': return paint[id][1];
    case 'h': return paint[id][0];
    case 'E': return paint[id][2];
    case 'S': return dim(paint[(id + 3) % 8][0], 0.7f);
    case 'K': return RGB(24, 24, 30);
    case 'k': return RGB(62, 62, 74);
    case 'M': return RGB(176, 182, 196);
    case 'V': return RGB(40, 60, 90);
    case 'F': return RGB(50, 48, 54);
    }
    return NO_COLOUR;
}

static void draw_kart(float x, float y, float scale, int id, float spin, float lean, float fade, Rgb haze)
{
    float wide = 2.7f * scale;
    float turn = spin > 0 ? spin * 7 : 0;               /* quarter turns */
    bool  sideways = spin > 0 && (int)turn % 2;
    const char *rows[14];

    memcpy(rows, sideways ? kart_side : kart_rear, sizeof rows);
    rows[0] = ears[id % 4];
    Art art = { rows, 18, 14, 2.7f };

    for (int j = 0; j < 2; j++)                          /* shadow */
        for (int i = (int)(-wide * 0.5f); i <= (int)(wide * 0.5f); i++)
            px_mix(cell(x) + i, cell(y) + j, RGB(10, 10, 20), 0.35f * (1 - fade));
    draw_art(&art, x, y, wide, 1, lean * wide * 0.09f, fade, haze, kart_key, &id);
}

typedef struct { int kind, id, course; } Plant;

static Rgb plant_key(char ch, const void *ctx)
{
    const Plant *p = ctx;
    float v = (float)(p->id % 97) / 97;
    static const Rgb caps[] = { RGB(150, 70, 200), RGB(40, 160, 190), RGB(230, 120, 60), RGB(210, 70, 140) };
    static const Rgb gems[] = { RGB(110, 200, 250), RGB(250, 130, 60), RGB(200, 130, 250), RGB(120, 240, 200) };
    Rgb green = p->kind == FIR || p->kind == CACTUS ? mix(RGB(28, 110, 66), RGB(60, 136, 76), v)
              : mix(RGB(48, 146, 54), RGB(132, 170, 52), v);
    Rgb gem = gems[p->course == LAVA ? 1 : p->id % 4];

    switch (ch) {
    case 'G': return green;
    case 'L': return p->kind == CRYSTAL ? mix(gem, RGB(255, 255, 255), 0.45f)
                   : p->kind == SPIRE ? RGB(134, 104, 96) : mix(green, RGB(220, 240, 140), 0.35f);
    case 'D': return p->kind == CRYSTAL ? dim(gem, 0.6f)
                   : p->kind == SPIRE ? RGB(66, 46, 50) : dim(green, 0.7f);
    case 'T': return RGB(130, 90, 56);
    case 'W': return RGB(250, 250, 252);
    case 'w': return RGB(196, 208, 230);
    case 'C': return p->kind == CRYSTAL ? gem : caps[p->id % 4];
    case 'P': return RGB(244, 230, 204);
    case 'p': return RGB(206, 188, 160);
    case 'Y': return p->kind == PARASOL ? RGB(90, 170, 220) : RGB(255, 226, 90);
    case 'O': return RGB(240, 160, 50);
    case 'K': return RGB(40, 36, 60);
    case 'R': return p->kind == SPIRE ? RGB(100, 74, 72) : RGB(220, 60, 60);
    case 'F': return p->course == LAVA ? mix(RGB(255, 90, 20), RGB(255, 220, 90), 0.5f + 0.5f * sinf(kart.clock * 4 + (float)p->id))
                                       : RGB(150, 116, 100);
    case 'M': return RGB(130, 136, 156);
    }
    return NO_COLOUR;
}

static Rgb item_key(char ch, const void *ctx)
{
    const Visible *v = ctx;
    float t = kart.clock * 0.8f + v->x * 0.13f;
    switch (ch) {
    case 'Y': return RGB(255, 214, 50);
    case 'O': return RGB(224, 150, 24);
    case 'W': return RGB(255, 250, 200);
    case 'T': return RGB(110, 80, 30);
    case 'R': return RGB(255, 250, 235);
    case 'C': case 'D': {                       /* gift paper runs through the rainbow */
        Rgb c = RGB((int)(150 + 105 * sinf(6.28f * t)), (int)(150 + 105 * sinf(6.28f * t + 2.1f)),
                    (int)(150 + 105 * sinf(6.28f * t + 4.2f)));
        return ch == 'D' ? dim(c, 0.7f) : c;
    }
    }
    return NO_COLOUR;
}

static void draw_tower(float x, float y, float scale, int id, float fade, Rgb haze)
{
    int half = (int)(scale * (1.3f + 0.2f * (float)(id % 4))), high = (int)(scale * (2.6f + 0.5f * (float)(id % 5)));
    static const Rgb neon[] = { RGB(250, 70, 190), RGB(70, 230, 250), RGB(250, 210, 90), RGB(140, 110, 255) };
    Rgb glowing = neon[id % 4];

    for (int j = 0; j < high; j++)
        for (int i = -half; i <= half; i++) {
            int col = (int)((float)(i + half) / scale * 5), row = (int)((float)j / scale * 5);
            bool edge = j >= high - 1 || i == -half || i == half;
            bool lit = col % 2 && row % 2 && hash(col + id, row) < 0.6f;
            Rgb  c = edge ? glowing : lit ? mix(glowing, RGB(255, 240, 200), 0.6f) : RGB(30, 26, 52);
            px(cell(x) + i, cell(y) - j, mix(c, haze, fade));
        }
}

static void draw_gate(float x, float y, float scale, float fade, Rgb haze)
{
    float half = 6.2f * scale;
    int   high = (int)(scale * 2.6f) + 2, band = high / 4 + 1, post = 1 + (int)(scale * 0.35f);

    for (int j = 0; j <= high; j++)
        for (int side = -1; side <= 1; side += 2)
            for (int k = 0; k < post; k++)
                px(cell(x + (float)side * half) + k, cell(y) - j,
                   mix((j / 3) % 2 ? RGB(230, 60, 60) : RGB(245, 245, 245), haze, fade));
    int check = 1 + (int)(scale * 0.5f), tall = check / 2 + 1;
    for (int j = 0; j < band; j++)
        for (int i = cell(x - half); i <= cell(x + half); i++) {
            bool black = (wrap(i - cell(x), 2 * check) / check + j / tall) % 2;
            px(i, cell(y) - high + j, mix(black ? RGB(20, 20, 26) : RGB(250, 250, 250), haze, fade));
        }
}

/* ---- Background and road ------------------------------------------------- */

static Rgb look_mix(size_t field, float t)      /* a colour on the way to the next course */
{
    Rgb a, b;
    memcpy(&a, (const char *)&look[kart.course] + field, sizeof a);
    memcpy(&b, (const char *)&look[kart.next_course] + field, sizeof b);
    return mix(a, b, t);
}
#define LOOK(field, t) look_mix(offsetof(__typeof__(look[0]), field), t)

static float skyline(int course, int x, int seed)
{
    float fx = (float)x;
    switch (look[course].hills) {
    case MESAS:  return floorf(noise1(fx / 26, seed) * 3.4f) / 3.4f * 0.8f + 0.1f * noise1(fx / 6, seed + 1);
    case SHARP:  return 0.75f * noise1(fx / 21, seed) + 0.25f * noise1(fx / 7, seed + 1);
    case BLOCKS: return 0.15f + 0.85f * hash(cell(fx / 9), seed);
    default:     return smooth(noise1(fx / 34, seed)) * 0.8f + 0.1f * smooth(noise1(fx / 15, seed + 1));
    }
}

static int *tops;                       /* first row of the hills, per column */

static void draw_background(float t)
{
    int   w = gfx.w, hor = kart.horizon, course = t < 0.5f ? kart.course : kart.next_course;
    Rgb   top = LOOK(sky_top, t), low = LOOK(sky_low, t);
    Rgb   far = LOOK(hill_far, t), near = LOOK(hill_near, t);
    float sink = fabsf(t - 0.5f) * 2;           /* hills duck while they change shape */
    int   shift = cell(kart.heading), slow = cell(kart.heading / 2);

    for (int y = 0; y < hor; y++) {
        Rgb c = mix(top, low, (float)y / (float)hor);
        for (int x = 0; x < w; x++)
            gfx.px[y * w + x] = c;
    }
    float r = clampf((float)gfx.h / 13, 2, 8);
    int   dx = wrap(w * 3 / 4 - slow, w + 80) - 40, dy = (int)((float)hor * 0.34f);
    glow(dx, dy, r * 2.4f, look[course].disc, 0.35f);
    for (int y = (int)-r; y <= (int)r; y++)
        for (int x = (int)(-2 * r); x <= (int)(2 * r); x++)
            if ((float)(x * x) / 4 + (float)(y * y) <= r * r)
                px_mix(dx + x, dy + y, look[course].disc, sink);

    if (look[course].clouds)
        for (int y = 0; y < hor * 2 / 3; y++)
            for (int x = 0; x < w; x += 2) {
                float fx = (float)(x + slow) + kart.clock * 2.6f;
                float n = 0.7f * noise2(fx / 30, (float)y / 5, 41) + 0.3f * noise2(fx / 9, (float)y / 2.5f, 87);
                float a = floorf(clampf((n - 0.56f) * 5, 0, 1) * 5) / 5 * 0.85f * sink;
                if (a > 0)
                    px_mix(x, y, RGB(255, 255, 255), a), px_mix(x + 1, y, RGB(255, 255, 255), a);
            }

    for (int x = 0; x < w; x++) {
        float a = skyline(course, x + slow + 5000, 710 + course) * 0.62f * sink;
        float b = skyline(course, x + shift, 730 + course) * 0.36f * sink;
        int   ya = hor - (int)(a * (float)hor), yb = hor - (int)(b * (float)hor) - 1;
        tops[x] = ya < yb ? ya : yb;
        for (int y = tops[x] > 0 ? tops[x] : 0; y < hor; y++) {
            bool front = y >= yb;
            Rgb  c = front ? near : far;
            if (look[course].hills == BLOCKS) {
                int bx = x + (front ? shift : slow + 5000);
                if (bx % 9 != 0 && bx % 2 && y % 2 && hash(bx, y + (front ? 0 : 500) + 9000 - hor) < 0.3f)
                    c = mix(c, RGB(255, 220, 130), front ? 0.8f : 0.4f);
            } else if (y - (front ? yb : ya) < 2 && look[course].hills == SHARP) {
                c = mix(c, course == LAVA ? RGB(255, 120, 40) : RGB(255, 255, 255), 0.55f);
            }
            gfx.px[y * w + x] = c;
        }
    }
    if (look[course].stars)
        for (int i = 0; i < w * hor / 90; i++) {
            int x = wrap((int)(hash(i, 1) * (float)w) - slow, w), y = (int)(hash(i, 2) * 2 * (float)hor);
            if (y / 2 < tops[x] - 1)
                dot(x, y, dim(RGB(240, 240, 255), (0.4f + 0.6f * hash(i, 3)) * sink));
        }
}

/* Hot-air balloons, rising from behind the horizon. The road is drawn over them. */
static void draw_balloons(void)
{
    float r = clampf((float)gfx.h / 17, 2, 7);

    for (int i = 0; i < MAX_BALLOONS; i++) {
        const Balloon *b = &kart.balloon[i];
        const Rgb *c = paint[b->id % 8];
        int cx, cy, low = (int)(r * 1.5f);
        if (!b->alive)
            continue;
        kart_balloon(b, &cx, &cy);
        for (int y = (int)-r; y <= low; y++) {
            float v = y < 0 ? (float)y / r : (float)y / (r * 1.6f);     /* longer below */
            int   half = (int)(1.8f * r * sqrtf(clampf(1 - v * v, 0, 1)));
            for (int x = -half; x <= half; x++) {
                float across = (float)x / (float)(half + 1);
                bool  band = (int)((across + 1) * 2.5f + (float)(b->id % 2)) % 2;
                px(cx + x, cy + y, dim(band ? c[0] : RGB(250, 240, 220), 1 - 0.35f * clampf(across, 0, 1)));
            }
        }
        int wide = (int)(r * 0.4f) + 1;
        box(cx - wide / 2, cy + low + 1 + (int)(r / 4), wide + 1, 1 + (int)(r / 4), RGB(120, 80, 48));
        if (fmodf(kart.clock + (float)(b->id % 7), 3) < 0.6f)          /* the burner */
            glow(cx, cy + low, r * 0.6f, RGB(255, 180, 70), 0.9f);
    }
}

static Rgb rainbow(float t)
{
    static const Rgb band[] = { RGB(250, 80, 90), RGB(250, 160, 60), RGB(250, 230, 90),
                                RGB(90, 220, 120), RGB(80, 170, 250), RGB(170, 110, 250) };
    float f = (t - floorf(t)) * 6;
    int   i = clampi((int)f, 0, 5);
    return mix(band[i], band[(i + 1) % 6], f - (float)i);
}

static void draw_road(void)
{
    for (int y = kart.horizon; y < gfx.h; y++) {
        float z = kart.row_z[y], place, mid = kart.row_mid[y], half = kart.row_half[y];
        int   course = kart_course_at(z < VIEW ? z : VIEW, &place);
        float blur = clampf((z - 60) / 60, 0, 1);       /* far stripes run together */
        bool  stripe = (int)(place / 6) % 2, dash = (int)(place / 4) % 2;
        float fade = haze_of(z);
        Rgb   haze = look[course].sky_low;
        Rgb   ground = mix(stripe ? look[course].ground1 : look[course].ground2,
                           mix(look[course].ground1, look[course].ground2, 0.5f), blur);
        Rgb   road = mix(stripe ? look[course].road1 : look[course].road2, look[course].road1, blur);
        Rgb   kerb = mix(stripe ? look[course].kerb1 : look[course].kerb2,
                         mix(look[course].kerb1, look[course].kerb2, 0.5f), blur);
        float edge = half * 1.13f, line = half * 0.022f + 0.4f;
        int   along = (int)(place * 0.9f);
        bool  finish = place < 3.5f && z < VIEW && kart.pos + z >= LAP;

        ground = mix(ground, haze, fade);
        road = mix(road, haze, fade);
        kerb = mix(kerb, haze, fade);
        Rgb tuft = mix(course == LAVA ? RGB(250, 110, 30) : course == STARS ? RGB(200, 190, 255)
                                      : mix(look[course].ground2, look[course].hill_near, 0.55f), haze, fade);
        Rgb white = mix(look[course].line, haze, fade);

        for (int x = 0; x < gfx.w; x++) {
            float off = (float)x + 0.5f - mid, side = fabsf(off);
            Rgb   c;
            if (side < half) {
                c = road;
                if (course == STARS)
                    c = mix(rainbow(off / half * 0.5f + 0.5f + place / 60), road, 0.35f + 0.4f * fade);
                if (finish)
                    c = ((int)(off / half * 9 + 20) + (int)(place / 0.9f)) % 2 ? RGB(24, 24, 30) : RGB(245, 245, 245);
                else if ((side < line && dash && blur < 1))
                    c = white;
            } else if (side < edge) {
                c = kerb;
            } else {
                /* Tufts, cracks or sparks, fixed to the ground. */
                c = z < 60 && hash(cell(off / half * 16), along + 7000) < (course == STARS ? 0.03f : 0.10f) ? tuft : ground;
            }
            gfx.px[y * gfx.w + x] = c;
        }
    }
}

/* ---- Scene --------------------------------------------------------------- */

static void draw_visible(const Visible *v)
{
    static const Art coin_art = ART(coin, 6, 6, 1.0f), gift_art = ART(gift, 9, 9, 1.5f), peel_art = ART(peel, 7, 5, 1.0f);
    float x, y, scale, fade = haze_of(v->z);
    Rgb   haze = look[v->course].sky_low;

    kart_project(v->z, v->x, &x, &y, &scale);
    switch (v->type) {
    case RIVAL:
        draw_kart(x, y, scale, v->id, v->spin, 0, fade, haze);
        break;
    case SCENERY: {
        Plant plant = { look[v->course].scenery[v->id % 4], v->id, v->course };
        if (plant.kind == TOWER) {
            draw_tower(x, y, scale, v->id, fade, haze);
            break;
        }
        const Art *art = &scenery[plant.kind];
        float up = plant.kind == STAR ? scale * (0.8f + 0.25f * sinf(kart.clock * 2 + (float)v->id)) : 0;
        if (plant.kind == LAMP && scale > 2)
            glow(cell(x - scale * 0.3f), cell(y - scale * 1.9f), scale * 0.7f, RGB(255, 210, 120), 0.6f);
        draw_art(art, x, y - up, art->width * scale * (0.85f + 0.3f * hash(v->id, 8)), 1, 0, fade, haze, plant_key, &plant);
        break;
    }
    case COIN: {
        float turn = fabsf(cosf(kart.clock * 3.2f + v->z * 0.05f));
        draw_art(&coin_art, x, y - scale * 0.15f, scale, 0.25f + 0.75f * turn, 0, fade * 0.5f, haze, item_key, v);
        break;
    }
    case GIFT:
        draw_art(&gift_art, x, y - scale * (0.2f + 0.08f * sinf(kart.clock * 3 + v->x)), 1.5f * scale, 1, 0,
                 fade * 0.5f, haze, item_key, v);
        break;
    case PEEL:
        draw_art(&peel_art, x, y, scale, 1, 0, fade, haze, item_key, v);
        break;
    case PAD:                                   /* arrows of light on the road */
        for (int part = 0; part < 6; part++) {
            float px1, py1, s1;
            kart_project(v->z + (float)part * 0.7f, v->x, &px1, &py1, &s1);
            bool on = (part + (int)(kart.clock * 8)) % 3 == 0;
            for (int i = (int)(-1.4f * s1); i <= (int)(1.4f * s1); i++)
                px(cell(px1) + i, cell(py1), on ? RGB(255, 250, 200) : abs(i) < (int)(s1 * 0.5f) ? RGB(255, 170, 40)
                                                                                               : RGB(40, 200, 250));
        }
        break;
    case SHOT:
        glow(cell(x), cell(y - scale * 0.35f), scale * 0.9f + 1, RGB(90, 255, 130), 0.8f);
        for (int j = 0; j <= (int)(scale * 0.4f); j++)
            for (int i = (int)(-scale * 0.35f); i <= (int)(scale * 0.35f); i++)
                px(cell(x) + i, cell(y) - j, RGB(210, 255, 200));
        break;
    case GATE:
        draw_gate(x, y, scale, fade, haze);
        break;
    }
}

static void draw_player(void)
{
    float x, y, scale;
    kart_project(kart.z, kart.x, &x, &y, &scale);
    y = clampf(y, 0, (float)gfx.h - 1) - (fmodf(kart.clock * 9, 2) < 1 ? 0.6f : 0);    /* rumble */

    if (kart.boost > 0)                         /* flames from both exhausts */
        for (int side = -1; side <= 1; side += 2)
            glow(cell(x + (float)side * scale * 0.6f), cell(y), scale * (0.35f + rndf(0, 0.25f)), RGB(255, 150, 40), 1);
    draw_kart(x, y, scale, 0, kart.spin, kart.lean, 0, 0);
    if (fabsf(kart.curve) > 0.008f && kart.speed > 25)      /* sparks in tight bends */
        for (int i = 0; i < 6; i++)
            dot(cell(x + (kart.curve > 0 ? -1 : 1) * scale * rndf(1.1f, 1.9f)), cell(2 * (y - rndf(0, scale * 0.4f))),
                rndi(2) ? RGB(255, 220, 110) : RGB(120, 200, 255));
    if (kart.sparkle < 0.45f)
        for (int i = 0; i < 12; i++)
            dot(cell(x + rndf(-1.8f, 1.8f) * scale), cell(2 * (y - rndf(0, 1.4f) * scale)), RGB(255, 244, 150));
}

static void uni_kart_init(int w, int h, const Stats *s)
{
    (void)s;
    gfx_init(w, h);
    kart_init(gfx.w, gfx.h);
    tops = renew(tops, (size_t)gfx.w, sizeof *tops);
}

static void uni_kart_frame(Canvas *c, const Stats *s, float dt)
{
    kart_step(s, dt);

    /* The sky changes over while the finish line comes closer and passes. */
    float left = LAP - kart.pos;
    draw_background(clampf((130 - left) / 120, 0, 1));
    draw_balloons();
    draw_road();

    int i = 0;
    for (; i < kart.nseen && kart.seen[i].z >= kart.z; i++)
        draw_visible(&kart.seen[i]);
    draw_player();
    for (; i < kart.nseen; i++)
        draw_visible(&kart.seen[i]);

    char line[64];
    int  x, y, n = snprintf(line, sizeof line, " LAP %d  PLACE %d/8  COINS %d ", kart.lap + 1, kart.place, kart.coins);
    gfx_present(c);
    roam(kart.clock, 1, c->w, c->h, n, &x, &y);
    for (int k = 0; k < n; k++)
        put_bg(c, x + k, y, (unsigned char)line[k], COLOUR_RGB | 0xffe9a0, COLOUR_RGB | 0x18162a);
}

static void uni_kart_release(void)
{
    kart_release();
    gfx_release();
    FREE(tops);
}

const Theme uni_kart = { 15, uni_kart_init, uni_kart_frame, uni_kart_release };
