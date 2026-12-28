/* Unicode aquarium. See aqua.h for what lives in it, and why. The light follows the
 * local time of day. */
#include "aqua.h"
#include "gfx.h"
#include "noise.h"

/* A body, B pattern, W belly, F fin, T tail, K eye, S spine. Facing right. */
#define MAX_ART 11
typedef struct { int w, h; const char *row[MAX_ART]; } Art;

static const Art fish_art[NSPECIES] = {
    { 16, 6, { "......AAAFF.....", "T..AAWAAAWAAA...", "TTAAAWAAAWAAKA..",
               "TTAAAWAAAWAAAAA.", "T..AAWAAAWAAA...", "......FFF......." } },
    { 14, 7, { "......FFFF....", "T...AAAAAAA...", "TT.AABBBAAKA..", "TTAABBBBBAAAA.",
               "TT.AAABBAAAA..", "T...AAAAAAA...", "......FFFF...." } },
    { 12, 11, { "......F.....", ".....FF.....", "....FBA.....", "T...ABAA....", "TT.AABAABK..",
                "TTAAABAABAA.", "TT.AABAABA..", "T...ABAA....", "....FBA.....", ".....FF.....",
                "......F....." } },
    { 10, 3, { "T..BBBBB..", "TTAAAAAKA.", "T..WWWW..." } },
    { 14, 8, { ".....S.S.S....", "....AAAAAAA...", "T..AASAASAKA..", "TTAAAAAAAAAAA.",
               "TTWWWWWWWWWWA.", "T..WWWWWWWWW..", "....WWWWWWW...", ".....S.S.S...." } },
    { 20, 5, { "......FF...FF.......", "T...AAAAAAAAAAAA....", "TTAAAABAABAABAAKAA..",
               "TTAWWWWWWWWWWWWWAAA.", "T...WWWWWWWWWWW....." } },
    { 14, 7, { "TT...FFFF.....", "TTT.AAAAAAA...", ".TTAAAAAAAKA..", "..TAAAAAAAAAA.",
               ".TTAAAAAAAAA..", "TTT.AAAAAAA...", "TT....FF......" } },
    { 12, 5, { "....FFFF....", "T.AABABABA..", "TTAABABABAK.", "T.AABABABA..", ".....FF....." } },
};
static const Rgb fish_paint[][3] = {            /* body, pattern, fins */
    { RGB(250, 120, 30), RGB(40, 30, 40), RGB(255, 170, 60) },
    { RGB(40, 90, 230), RGB(16, 24, 70), RGB(250, 220, 60) },
    { RGB(240, 226, 150), RGB(60, 50, 70), RGB(250, 200, 90) },
    { RGB(220, 50, 90), RGB(70, 230, 250), RGB(250, 130, 160) },
    { RGB(220, 170, 90), RGB(120, 80, 50), RGB(240, 200, 120) },
    { RGB(90, 190, 170), RGB(30, 90, 100), RGB(150, 230, 200) },
    { RGB(255, 90, 60), RGB(255, 200, 80), RGB(255, 140, 90) },
    { RGB(180, 110, 230), RGB(80, 40, 140), RGB(230, 170, 255) },
    { RGB(250, 210, 50), RGB(40, 60, 120), RGB(255, 235, 140) },
};
#define NPAINTS ((int)(sizeof fish_paint / sizeof *fish_paint))

static const Art visitor_art[NVISITORS] = {
    { 30, 9, { "........AAAAAAAAA.............", ".....AABABBBABBBAAA...........",
               "...AABBBABBBABBBABBA..WWWW....", "..AAABBBABBBABBBABBAAWWWWKWW..",
               ".TAAAAAAAAAAAAAAAAAAAWWWWWWW..", "TT.WWWWWWWWWWWWWWWWW.WWWWW....",
               "...FFF...........FFFFF........", "..FFF.............FFFFF.......",
               "....................FFF......." } },
    { 44, 10, { "...................AA.......................", "..................AAA.......................",
                "T................AAAA.......................", "TT.........AAAAAAAAAAAAAAAAA................",
                "TTT....AAAAAAAAAAAAAAAAAAAAAAAAAAA..........", ".TTAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAKAA.....",
                "TTTAAAAAAAAAAAAAAAAAAAAAAAASASASAAAAAAAAAA..", "TT.....WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWS....",
                "T..............WWWWWWWWWWWWWWWWWWWWW........", "....................FFFF...................." } },
    { 36, 11, { "................S...................", "................SSSS................",
                "................S...................", "..............AAAAAAA...............",
                "..............AAAAAAA...............", "S....AAAAAAAAAAAAAAAAAAAAAAAAA......",
                "SF.AAAAAAAAAAAAAAAAAAAAAAAAAAAAAA...", ".FFAABBAAAABBAAAABBAAAABBAAAABBAAA..",
                "SF.AABBAAAABBAAAABBAAAABBAAAABBAAA..", "S...AWWWWWWWWWWWWWWWWWWWWWWWWWWWW...",
                "......WWWWWWWWWWWWWWWWWWWWWWWW......" } },
};
static const Rgb visitor_paint[NVISITORS][3] = {
    { RGB(96, 120, 60), RGB(140, 160, 80), RGB(130, 150, 90) },
    { RGB(92, 108, 128), RGB(70, 84, 104), RGB(84, 98, 118) },
    { RGB(220, 120, 50), RGB(255, 240, 170), RGB(150, 150, 160) },
};

static const Art crab_art[2] = {
    { 12, 5, { "A..........A", "AA.K....K.AA", "..AAAAAAAA..", ".AAABAABAAA.", ".B.B.BB.B.B." } },
    { 12, 5, { ".A........A.", "AA.K....K.AA", "..AAAAAAAA..", ".AAABAABAAA.", "B.B.B..B.B.B" } },
};

static Rgb  *water;                     /* colour of the water, per row */
static float light;

/* Colours fade towards the water: far > 0 is further away. */
static void draw_art(const Art *art, int x, int y, bool flip, const Rgb *paint, float far, bool tail_in)
{
    for (int j = 0; j < art->h; j++) {
        if (y + j < 0 || y + j >= gfx.h)
            continue;
        for (int i = 0; i < art->w; i++) {
            Rgb c;
            switch (art->row[j][i]) {
            case 'A': c = dim(paint[0], 1.05f - 0.35f * (float)j / (float)art->h); break;
            case 'B': c = paint[1]; break;
            case 'F': c = paint[2]; break;
            case 'T':
                if (i == 0 && tail_in)          /* the tail bends away */
                    continue;
                c = paint[2];
                break;
            case 'W': c = mix(paint[0], RGB(255, 252, 244), 0.75f); break;
            case 'K': c = RGB(12, 12, 20); break;
            case 'S': c = RGB(236, 226, 200); break;
            default: continue;
            }
            px(x + (flip ? art->w - 1 - i : i), y + j, mix(dim(c, 0.35f + 0.65f * light), water[y + j], far));
        }
    }
}

static void aquarium_init(int w, int h, const Stats *s)
{
    gfx_init(w, h);
    aqua_init(w, h, s);
    water = renew(water, (size_t)gfx.h, sizeof *water);
}

static void draw_water(float hour)
{
    /* Brightest at one o'clock, and never quite dark. */
    light = 0.62f + 0.38f * clampf(1.5f * cosf((hour - 13) / 24 * 6.2831853f) + 0.2f, -1, 1);
    Rgb top = mix(RGB(16, 52, 104), RGB(72, 190, 220), light), low = mix(RGB(3, 10, 34), RGB(8, 56, 110), light);

    for (int y = 0; y < gfx.h; y++)
        water[y] = mix(top, low, sqrtf((float)y / (float)gfx.h));

    /* Shafts of light. They move in small steps, so that little has to be redrawn. */
    float now = floorf(aqua.clock * 4) / 4;
    for (int y = 0; y < gfx.h; y++) {
        float fade = 1 - (float)y / ((float)gfx.h * 0.9f);
        for (int x = 0; x < gfx.w; x += 2) {
            Rgb c = water[y];
            if (fade > 0) {
                float slant = (float)x + (float)y * 1.3f;
                float ray = noise1(slant / 17 + now * 0.16f, 71) * noise1(slant / 7 - now * 0.12f + 90, 72);
                ray = floorf(clampf((ray - 0.28f) * 5 * fade, 0, 1) * 4) / 4;
                if (ray > 0)
                    c = add(c, RGB(150, 200, 190), 0.22f * ray * light);
            }
            gfx.px[y * gfx.w + x] = gfx.px[y * gfx.w + x + 1] = c;
        }
    }
    for (int x = 0; x < gfx.w; x++) {           /* the surface, from below */
        int wave = (int)(1.6f + sinf((float)x * 0.11f + aqua.clock * 1.3f) + 0.6f * sinf((float)x * 0.27f - aqua.clock * 1.9f));
        for (int y = 0; y < wave; y++)
            px(x, y, mix(top, RGB(226, 250, 250), 0.35f + 0.4f * light));
    }
}

static void draw_reef(void)                     /* rocks far behind */
{
    int pan = cell(aqua.pan);
    for (int x = 0; x < gfx.w; x++) {
        float n = 0.7f * noise1((float)(x + pan) / 37, 81) + 0.3f * noise1((float)(x + pan) / 9, 82);
        for (int y = gfx.h - (int)(n * n * (float)gfx.h * 0.75f); y < gfx.h; y++)
            if (y >= 0)
                px(x, y, mix(water[y], RGB(6, 24, 48), 0.42f));
    }
}

static Rgb lit(Rgb c, int y, float far)
{
    return mix(dim(c, 0.35f + 0.65f * light), water[clampi(y, 0, gfx.h - 1)], far);
}

static int floor_px(int x)
{
    return (int)(2 * aqua_floor((float)x / 2));
}

/* front: only the few plants that stand before the fish, or only the others. */
#define SLOT 8
static void draw_garden(float full, bool front)
{
    static const Rgb pink[] = { RGB(236, 92, 120), RGB(250, 150, 70), RGB(190, 90, 210), RGB(240, 200, 80) };
    int pan = cell(2 * aqua.pan);

    for (int n = pan / SLOT - 2; n <= (pan + gfx.w) / SLOT + 2; n++) {
        if (hash(n, 11) > 0.12f + 0.88f * full || (hash(n, 15) < 0.2f) != front)
            continue;
        int   x = n * SLOT + (int)(hash(n, 12) * SLOT) - pan;
        int   y = floor_px(x) + (front ? 3 : 0);
        float kind = hash(n, 13), size = (0.35f + 0.65f * full) * (0.5f + 0.5f * hash(n, 14));
        float far = front ? 0 : 0.25f * hash(n, 16);
        Rgb   hue = pink[(int)(hash(n, 17) * 3.99f)];

        if (kind < 0.42f) {                     /* kelp */
            int tall = 3 + (int)(size * (float)gfx.h * 0.5f);
            Rgb leaf = kind < 0.2f ? RGB(56, 140, 60) : RGB(120, 140, 40);
            for (int k = 0; k < tall; k++) {
                float bend = sinf(aqua.clock * 0.8f + (float)k * 0.16f + (float)n) * 3.5f * (float)k / (float)tall;
                int   at = x + (int)(bend + 20) - 20;
                Rgb   c = lit(dim(leaf, 0.6f + 0.4f * (float)k / (float)tall), y - k, far);
                px(at, y - k, c), px(at + 1, y - k, c);
                if (k % 4 == 1)
                    px(at + 2, y - k, c), px(at + 3, y - k - 1, c);
                else if (k % 4 == 3)
                    px(at - 1, y - k, c), px(at - 2, y - k - 1, c);
            }
        } else if (kind < 0.60f) {              /* fan coral */
            int tall = 3 + (int)(size * 11);
            for (int k = 0; k < tall; k++) {
                int half = (int)(1.7f * sqrtf((float)(k * (tall + 2 - k))));
                for (int i = -half; i <= half; i++)
                    if (k < 2 ? abs(i) < 2 : hash(i + 50 * n, k) < 0.62f)
                        px(x + i, y - k, lit(dim(hue, 0.65f + 0.35f * (float)k / (float)tall), y - k, far));
            }
        } else if (kind < 0.74f) {              /* brain coral */
            int r = 2 + (int)(size * 4);
            for (int k = 0; k <= r; k++) {
                int half = (int)(2.2f * sqrtf((float)(r * r - k * k)));
                for (int i = -half; i <= half; i++) {
                    bool fold = (int)(noise2((float)(i + 40) / 3, (float)k / 1.5f, n) * 6) % 2;
                    px(x + i, y - k, lit(dim(hue, (fold ? 0.65f : 0.95f) * (0.6f + 0.4f * (float)k / (float)r)), y - k, far));
                }
            }
        } else if (kind < 0.88f) {              /* tube sponges */
            for (int t = 0; t < 3; t++) {
                int tall = 2 + (int)(size * 9 * (0.5f + 0.5f * hash(n, 20 + t)));
                for (int k = 0; k <= tall; k++)
                    for (int i = 0; i < 3; i++)
                        px(x + 4 * t + i, y - k, lit(dim(hue, k == tall ? (i == 1 ? 0.3f : 1) : 0.8f - 0.18f * (float)i), y - k, far));
            }
        } else {                                /* anemone */
            for (int t = -3; t <= 3; t++) {
                int tall = 2 + (int)(size * 6) - abs(t) / 2;
                for (int k = 0; k <= tall; k++) {
                    float bend = (float)(t * k) * 0.35f + sinf(aqua.clock * 1.4f + (float)(t + n) + (float)k * 0.4f) * (float)k * 0.3f;
                    px(x + 2 * t + cell(bend), y - k, lit(k == tall ? RGB(255, 230, 240) : hue, y - k, far));
                }
            }
        }
    }
}

static void draw_floor(void)
{
    int pan = cell(2 * aqua.pan);

    for (int x = 0; x < gfx.w; x++) {
        int top = floor_px(x);
        for (int y = top > 0 ? top : 0; y < gfx.h; y++) {
            float grain = hash(x + pan, y - top), ripple = noise2((float)(x + pan) / 9, (float)(y - top) * 0.7f, 90);
            Rgb   c = mix(RGB(178, 146, 98), RGB(240, 218, 166), 0.7f * ripple + 0.3f * grain);
            if (grain > 0.985f)
                c = RGB(250, 246, 236);         /* a shell */
            px(x, y, lit(c, y, 0.12f));
        }
    }
}

static void aquarium_frame(Canvas *c, const Stats *s, float dt)
{
    static const Rgb crab_paint[2][3] = { { RGB(226, 74, 48), RGB(160, 44, 36), 0 },
                                          { RGB(230, 130, 60), RGB(150, 76, 40), 0 } };
    aqua_step(s, dt);
    draw_water(s->hour);
    draw_reef();

    if (aqua.visitor.alive) {
        const Art *art = &visitor_art[aqua.visitor.kind];
        draw_art(art, cell(2 * aqua.visitor.x) - art->w / 2, cell(2 * aqua.visitor.y), aqua.visitor.way < 0,
                 visitor_paint[aqua.visitor.kind], 0.42f, fmodf(aqua.clock, 1.6f) < 0.8f);
    }
    draw_floor();
    draw_garden(s->full, false);

    for (int i = 0; i < MAX_FLAKES; i++)
        if (aqua.flake[i].alive) {
            int x = cell(2 * aqua.flake[i].x), y = cell(2 * aqua.flake[i].y);
            px(x, y, i % 2 ? RGB(250, 170, 60) : RGB(236, 110, 60));
            if (i % 3 == 0)
                px(x + 1, y, RGB(255, 210, 110));
        }
    for (int pass = 0; pass < 3; pass++)        /* far fish first */
        for (int i = 0; i < aqua.nfish; i++) {
            const Fish *f = &aqua.fish[i];
            if (f->id % 3 != pass)
                continue;
            const Art *art = &fish_art[f->species];
            /* Most fish have the colours of their kind. */
            int paint = f->id % 5 ? f->species : f->id / 5 % NPAINTS;
            draw_art(art, cell(2 * f->x) - art->w / 2, cell(2 * f->y) - art->h / 2, f->way < 0, fish_paint[paint],
                     0.30f - 0.15f * (float)pass, fmodf(f->stroke, 1) < 0.5f);
        }
    for (int i = 0; i < MAX_CRABS; i++) {
        const Crab *k = &aqua.crab[i];
        if (k->alive)
            draw_art(&crab_art[fmodf(aqua.clock * 4, 2) < 1], cell(2 * k->x) - 6, floor_px(cell(2 * k->x)) - 3,
                     false, crab_paint[k->id % 2], 0, false);
    }
    for (int i = 0; i < MAX_GRAINS; i++)
        if (aqua.grain[i].life > 0)
            dot(cell(2 * aqua.grain[i].x), cell(4 * aqua.grain[i].y), RGB(240, 216, 160));
    draw_garden(s->full, true);

    for (int i = 0; i < MAX_BUBBLES; i++) {
        const Bubble *b = &aqua.bubble[i];
        if (!b->alive)
            continue;
        int x = cell(2 * b->x), y = cell(2 * b->y);
        if (b->size < 0.45f) {
            dot(x, 2 * y, RGB(210, 244, 255));
            continue;
        }
        int r = b->size > 0.8f ? 3 : 2, tall = r - 1;
        for (int j = -tall; j <= tall; j++)
            for (int i2 = -r; i2 <= r; i2++) {
                bool rim = abs(j) == tall || abs(i2) == r;
                if (!(abs(j) == tall && abs(i2) == r))
                    px_mix(x + i2, y + j, RGB(214, 246, 255), rim ? 0.6f : 0.15f);
            }
        px(x - 1, y - tall + (tall > 1), RGB(255, 255, 255));
    }
    gfx_present(c);
}

static void aquarium_release(void)
{
    FREE(water);
    gfx_release();
}

const Theme uni_aquarium = { 12, aquarium_init, aquarium_frame, aquarium_release };
