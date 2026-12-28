/* Unicode volcano island. See volcano.h for what drives it. */
#include <string.h>

#include "gfx.h"
#include "noise.h"
#include "volcano.h"

static Rgb  *sky;                       /* refreshed now and then */
static Rgb  *rock;                      /* colours of the island in daylight, once per size */
static int   rock_w, rock_h;
static float sky_due, heat_shown;

static void uni_volcano_init(int w, int h, const Stats *s)
{
    (void)s;
    gfx_init(w, h);
    volcano_init((float)w, 2 * (float)h);
    FREE(sky);
    rock_w = 2 * (int)(2.8f * volcano.half) + 2;
    rock_h = (int)(1.5f * volcano.tall) + 2;
    rock = renew(rock, (size_t)(rock_w * rock_h), sizeof *rock);
    for (int y = 0; y < rock_h; y++)
        for (int x = 0; x < rock_w; x++) {
            float u = ((float)x - (float)rock_w / 2) / 2, high = ((float)y - 0.25f * (float)rock_h) / volcano.tall;
            float side = u / volcano.half, n = noise2((float)x * 0.09f, (float)y * 0.26f + (float)x * 0.05f, 9), g = hash(x, y);
            float ridge = noise2(u / (0.12f * volcano.half * (1.25f - clampf(high, 0, 1))) + 30, high * 2.5f, 77);
            float light = clampf(0.62f - 0.42f * side + 0.7f * (ridge - 0.5f) + 0.25f * (n - 0.5f), 0, 1);
            Rgb   c = mix(RGB(52, 38, 44), RGB(138, 100, 86), light);
            float woods = 0.50f + 0.20f * (n - 0.5f) + 0.10f * ridge;
            if (high < woods)
                c = mix(c, mix(RGB(26, 72, 44), RGB(96, 156, 66), clampf(light + 0.5f * (g - 0.5f), 0, 1)), clampf((woods - high) * 14, 0, 1));
            if (high < WOODS - 0.03f + 0.015f * n)
                c = mix(RGB(196, 160, 106), RGB(232, 204, 146), clampf(0.7f * light + 0.4f * g, 0, 1));
            rock[y * rock_w + x] = c;
        }
}

static int sx(float x) { return cell(2 * (volcano.cx + x)); }
static int sy(float height) { return cell(volcano.foot - height); }

/* ---- Sky ------------------------------------------------------------------------- */

static Rgb by_day(Rgb night, Rgb dusk, Rgb day)
{
    return mix(mix(night, day, volcano.day), dusk, 0.75f * volcano.dusk);
}

static void draw_sky(float dt, float hour)
{
    float t = volcano.clock, sea = volcano.foot - volcano.sea;

    if (sky && (sky_due -= dt) > 0) {
        gfx_load(sky);
        return;
    }
    sky_due = 0.5f;
    float gloom = clampf(heat_shown * 1.1f - 0.1f, 0, 0.9f);
    Rgb top = by_day(RGB(8, 10, 34), RGB(44, 36, 92), RGB(46, 112, 204)), low = by_day(RGB(36, 34, 74), RGB(244, 136, 84), RGB(176, 220, 242));
    top = mix(top, by_day(RGB(24, 10, 26), RGB(60, 20, 36), RGB(92, 62, 78)), gloom);
    low = mix(low, by_day(RGB(112, 34, 34), RGB(210, 80, 50), RGB(196, 130, 104)), gloom);

    float cx = 2 * volcano.cx, cy = volcano.foot - volcano.tall, wide = 0.75f * volcano.tall * (0.4f + heat_shown);
    for (int y = 0; y < gfx.h; y++)
        for (int x = 0; x < gfx.w; x++) {
            Rgb   c = mix(top, low, floorf(clampf((float)y / sea, 0, 1) * 24) / 24);
            float u = ((float)x - cx) / 2, v = (float)y - cy, d = sqrtf(u * u + v * v) / wide;
            if (d < 1)
                c = add(c, RGB(255, 96, 34), floorf((1 - d) * (1 - d) * 16) / 16 * (0.10f + 0.75f * heat_shown) * (1 - 0.45f * volcano.day));
            float cloud = noise2((float)x * 0.020f - t * 0.05f, (float)y * 0.10f, 60) * 0.65f + noise2((float)x * 0.06f - t * 0.09f, (float)y * 0.24f, 61) * 0.35f;
            cloud = clampf((cloud - 0.60f + 0.12f * volcano.rain) * 5, 0, 1) * clampf(1.2f - (float)y / sea, 0, 1);
            c = mix(c, by_day(RGB(40, 42, 70), RGB(226, 150, 130), RGB(246, 248, 252)), floorf(cloud * 6) / 6 * 0.7f);
            gfx.px[y * gfx.w + x] = c;
        }

    /* Sun and moon rise on the left and set on the right, and sway with the boat. */
    float sun = (hour - 5.7f) / 14, night = fmodf(hour + 24 - 19.2f, 24) / 11;
    int   sway = cell(volcano.cx - volcano.w / 2) * 2 + cell(6 * sinf(t * 0.11f)), bob = cell(volcano.foot - 0.8f * volcano.h);
    if (sun > 0 && sun < 1) {
        int x = (int)(sun * (float)gfx.w) + sway, y = (int)(sea - (0.85f * sinf(sun * 3.1416f)) * sea) + bob;
        float r = clampf(0.07f * volcano.h, 1.5f, 9);
        glow(x, y, 4 * r, RGB(255, 220, 160), 0.45f);
        for (int j = -(int)r; j <= (int)r; j++)
            for (int i = -(int)(2 * r); i <= (int)(2 * r); i++)
                if ((float)(i * i) / 4 + (float)(j * j) < r * r)
                    px(x + i, y + j, mix(RGB(255, 244, 204), RGB(255, 150, 80), volcano.dusk));
    }
    if (night < 1)
        moon((int)(night * (float)gfx.w) + sway, (int)(sea - 0.8f * sinf(night * 3.1416f) * sea) + bob, clampf(0.06f * volcano.h, 1.5f, 8), 1 - 0.7f * volcano.day);
    gfx_save(&sky);
}

static void draw_stars(void)
{
    float dark = clampf(1 - 1.6f * volcano.day - 0.5f * volcano.dusk - 0.7f * heat_shown, 0, 1);
    int   limit = sy(volcano.sea);

    for (int i = 0; dark > 0.1f && i < gfx.w * gfx.h / 120; i++) {
        int   x = wrap((int)(hash(i, 1) * (float)gfx.w) - cell(volcano.clock * 0.2f), gfx.w), y = (int)(hash(i, 2) * 0.8f * (float)gfx.h);
        float u = (float)x / 2 - volcano.cx;
        if (y < limit && volcano.foot - (float)y > volcano_ground(u) + 2)
            dot(x, 2 * y, dim(RGB(214, 222, 255), dark * (0.3f + 0.7f * hash(i, 3))));
    }
}

static void draw_puffs(int kind)
{
    for (int i = 0; i < MAX_PUFFS; i++) {
        const Puff *p = &volcano.puff[i];
        if (!p->alive || p->kind != kind)
            continue;
        float grow = p->age / p->life, r = p->r * (1 + 3.4f * sqrtf(grow));
        float thick = (kind == SMOKE ? lerpf(0.30f, 0.62f, volcano.heat) : 0.42f) * (1 - grow) * clampf(p->age * 4, 0, 1);
        float glowing = kind == SMOKE ? clampf(1 - p->age / 2.4f, 0, 1) * clampf(volcano.heat * 1.6f - 0.2f, 0, 1) : 0;
        Rgb   base = kind == STEAM ? by_day(RGB(150, 144, 166), RGB(240, 200, 184), RGB(250, 250, 252))
                                   : mix(by_day(RGB(84, 78, 98), RGB(170, 130, 128), RGB(206, 204, 208)), by_day(RGB(44, 34, 44), RGB(84, 56, 62), RGB(86, 78, 84)), clampf(volcano.heat * 1.4f, 0, 1));
        int   x = sx(p->x), y = sy(p->y), ry = (int)r + 1;
        for (int j = -ry; j <= ry; j++)
            for (int k = -2 * ry; k <= 2 * ry; k++) {
                float d = ((float)(k * k) / 4 + (float)(j * j)) / (r * r) + 0.35f * (hash(k + 40 * i, j) - 0.5f);
                if (d > 1)
                    continue;
                Rgb c = mix(base, (float)j < -0.2f * r ? RGB(255, 255, 255) : 0, 0.12f);
                px_mix(x + k, y + j, mix(c, RGB(255, 110, 40), 0.6f * glowing), thick * (1.2f - 0.6f * d));
            }
    }
}

static void draw_bolt(void)
{
    if (volcano.flash <= 0)
        return;
    int x = sx(volcano.bolt_x), y = cell(volcano.foot - 1.25f * volcano.tall);
    glow(x, y + 6, 14, RGB(180, 180, 255), 0.5f * volcano.flash);
    for (int k = 0; k < (int)(0.7f * volcano.tall) && volcano.flash > 0.35f; k++) {
        int step = (int)(5 * (hash(k / 3, volcano.bolt) - 0.5f));
        x += step;
        px(x, y + k, RGB(255, 252, 230)), px(x + 1, y + k, RGB(214, 210, 255));
        if (hash(k, volcano.bolt + 9) < 0.10f)
            for (int b = 1; b < 7; b++)
                px(x + 2 * b * (step < 0 ? -1 : 1), y + k + b, RGB(170, 168, 230));
    }
}

/* ---- The island --------------------------------------------------------------------- */

static void draw_island(void)
{
    float lit = floorf((0.26f + 0.74f * volcano.day + 0.10f * volcano.dusk + 0.5f * volcano.flash) * 14 + 0.5f) / 14;
    Rgb   tint = by_day(RGB(120, 136, 210), RGB(255, 190, 150), RGB(255, 255, 255));
    int   left = sx(0) - rock_w / 2, sea = sy(volcano.sea);

    for (int x = clampi(left, 0, gfx.w); x < clampi(left + rock_w, 0, gfx.w); x++) {
        float u = ((float)x - 2 * volcano.cx) / 2, ground = volcano_ground(u);
        for (int y = clampi(sy(ground), 0, gfx.h); y < sea && y < gfx.h; y++) {
            float high = volcano.foot - (float)y;
            int   row = (int)(high + 0.25f * (float)rock_h);
            if (row < 0 || row >= rock_h)
                continue;
            Rgb c = rock[row * rock_w + x - left];
            if (volcano.land > 0.05f && u > 0.62f * volcano.half && high < 0.16f * volcano.tall)
                c = mix(c, RGB(44, 38, 46), clampf(volcano.land * 1.5f, 0, 0.9f) * (0.6f + 0.4f * hash(x - left, row)));      /* new land */
            c = mix(c, RGB(110, 104, 108), volcano.ash * 0.55f);
            c = RGB((c >> 16 & 255) * (tint >> 16 & 255) / 255, (c >> 8 & 255) * (tint >> 8 & 255) / 255, (c & 255) * (tint & 255) / 255);
            c = dim(c, lit);
            float near = sqrtf(u * u + (high - volcano.tall) * (high - volcano.tall)) / (0.7f * volcano.tall);
            if (near < 1)
                c = add(c, RGB(255, 90, 30), floorf((1 - near) * 10) / 10 * 0.5f * heat_shown);
            px(x, y, c);
        }
    }
}

static void draw_lava(int k)
{
    const Stream *s = &volcano.stream[k];
    float end = k == TO_SEA ? fminf(s->len, volcano_shore()) : s->len, load = clampf(s->load, 0, 1);
    int   last = -1, n = (int)(volcano.tall * 1.6f);

    if (s->len <= 0.01f)
        return;
    for (int i = 0; i <= n; i++) {
        float r = end * (float)i / (float)n, x, y;
        volcano_path(k, r, &x, &y);
        int row = sy(y), mid = sx(x);
        if (row == last)
            continue;
        last = row;
        float run = noise1(r * 22 - volcano.clock * (0.8f + 1.6f * load), 60 + k), cool = clampf(1.15f - r / (end + 0.01f) * 0.55f, 0, 1);
        int   wide = 1 + (int)(run * 1.6f + 2.2f * load * (0.5f + r));
        for (int j = -wide - 1; j <= wide + 1; j++) {
            float edge = fabsf((float)j) / (float)(wide + 1), hot = clampf((1 - edge) * 1.3f * cool + 0.35f * (run - 0.5f), 0, 1);
            px_mix(mid + j, row, hot > 0.6f ? mix(RGB(255, 150, 40), RGB(255, 244, 170), (hot - 0.6f) * 2.5f) : mix(RGB(120, 24, 16), RGB(255, 150, 40), hot * 1.6f), edge > 0.9f ? 0.5f : 1);
        }
        if (i % 4 == 0)
            glow(mid, row, 4, RGB(255, 80, 20), 0.22f);
    }
}

static void draw_fountain(void)
{
    float power = clampf((volcano.heat - 0.12f) / 0.88f, 0, 1);
    int   x = sx(0), y = sy(0.96f * volcano.tall);

    glow(x, y, (0.10f + 0.10f * volcano.heat) * volcano.tall + 1, RGB(255, 110, 40), 0.35f + 0.6f * volcano.heat);
    for (int k = 0; power > 0 && k < (int)(power * 0.42f * volcano.tall); k++) {
        float beat = 0.7f + 0.3f * sinf(volcano.clock * 9 - (float)k), thin = 1 - (float)k / (power * 0.42f * volcano.tall + 1);
        for (int j = -(int)(3.4f * thin * beat); j <= (int)(3.4f * thin * beat); j++)
            px_mix(x + j + (int)(1.4f * sinf((float)k * 0.7f + volcano.clock * 5)), y - k, mix(RGB(255, 246, 190), RGB(255, 120, 30), fabsf((float)j) / 4 + 0.5f * (1 - thin)), 0.85f);
    }
    for (int i = 0; i < MAX_BOMBS; i++) {
        const Bomb *b = &volcano.bomb[i];
        if (!b->alive)
            continue;
        Rgb c = mix(RGB(255, 244, 160), RGB(214, 44, 20), clampf(b->age / 2.2f, 0, 1));
        if (i % 3)
            dot(sx(b->x), cell(2 * (volcano.foot - b->y)), c);
        else {
            px(sx(b->x), sy(b->y), c);
            dot(sx(b->x - 0.05f * b->vx), cell(2 * (volcano.foot - b->y + 0.05f * b->vy)), dim(c, 0.6f));
        }
    }
}

static void draw_life(float hour)
{
    static const char *const hut[] = { "....nnnnnn....", "..nnNNnNNnnn..", "nnnNnnNNnnNnnn", ".wWwWwwwwWwWw.", ".wLLwwKKwwLLw.", ".wwwwwKKwwwww.", ".n...n..n...n." };
    float shade = 0.34f + 0.66f * volcano.day, t = volcano.clock, wind = 0.6f + 1.2f * volcano.rain;
    bool  evening = hour < 6.5f || hour > 18.5f;

    if (volcano.tall < 14)
        return;
    static const float palm[] = { -0.86f, -0.70f, -0.53f, 0.58f, 0.66f, -0.60f };
    for (int k = 0; k < 6; k++) {
        float u = palm[k] * 0.70f * volcano.half * 1.05f;
        int   x = sx(u), y = sy(fmaxf(volcano_ground(u) - 1, volcano.sea)), tall = 8 + (k * 5) % 5, lean = (int)(1.6f * sinf(t * 0.9f + (float)k) * wind);
        for (int j = 0; j < tall; j++)
            px(x + j / 4 + lean * j / tall, y - j, dim(RGB(126, 84, 54), shade)), px(x + 1 + j / 4 + lean * j / tall, y - j, dim(RGB(90, 58, 40), shade));
        for (int a = 0; a < 7; a++)
            for (int i = 1; i < 9; i++) {
                float s = (float)i / 8, turn = (float)a * 0.9f + 0.2f;
                px(x + 2 + lean + (int)(10 * s * cosf(turn) + lean * s), y - tall + (int)(-2.2f * s * sinf(turn) + 3.6f * s * s), dim(i % 3 ? RGB(60, 146, 66) : RGB(104, 184, 82), shade));
            }
    }

    float at = -0.52f * volcano.half;                   /* a hut on stilts, a fire and dancers */
    int   x = sx(at), y = sy(fmaxf(volcano_ground(at) - 1, volcano.sea + 1));
    for (int j = 0; j < 7; j++)
        for (int i = 0; i < 14; i++) {
            char ch = hut[j][i];
            if (ch == '.')
                continue;
            Rgb c = ch == 'n' ? RGB(120, 78, 44) : ch == 'N' ? RGB(168, 116, 62) : ch == 'K' ? RGB(44, 30, 28) : ch == 'W' ? RGB(214, 176, 112) : ch == 'L' ? RGB(120, 160, 190) : RGB(190, 148, 90);
            px(x - 7 + i, y - 6 + j, ch == 'L' && evening ? RGB(255, 214, 110) : dim(c, shade));
        }
    if (evening)
        glow(x, y - 2, 5, RGB(255, 180, 80), 0.25f);
    at -= 0.17f * volcano.half;
    x = sx(at), y = sy(fmaxf(volcano_ground(at) - 1, volcano.sea));
    if (volcano_ground(at) - 1 > volcano.sea && volcano.rain < 0.5f) {
        if (evening) {
            glow(x, y - 1, 5, RGB(255, 130, 40), 0.5f + 0.2f * hash((int)(t * 8), 3));
            px(x, y, RGB(255, 120, 40)), px(x + 1, y, RGB(255, 170, 60)), px(x + (int)(t * 6) % 2, y - 1, RGB(255, 230, 130));
        }
        for (int k = -2; k <= 2; k++) {
            if (!k)
                continue;
            int hop = volcano.heat < 0.5f ? sinf(t * 5 + (float)k * 1.7f) > 0 : (int)(t * 6 + (float)k) % 2, px_x = x + 5 * k;
            float ground = volcano_ground(at + 2.5f * (float)k) - 1;
            if (ground < volcano.sea)
                continue;                       /* the tide is in */
            y = sy(ground) + 1;
            px(px_x, y - 3 - hop, dim(RGB(160, 104, 70), 0.5f + 0.5f * shade));
            px(px_x, y - 2 - hop, dim(k % 2 ? RGB(230, 90, 70) : RGB(240, 200, 80), 0.4f + 0.6f * shade)), px(px_x, y - 1 - hop, dim(RGB(150, 96, 64), 0.4f + 0.6f * shade));
            if (hop)
                px(px_x - 1, y - 4, dim(RGB(160, 104, 70), 0.6f)), px(px_x + 1, y - 4, dim(RGB(160, 104, 70), 0.6f));
        }
    }
}

/* ---- The sea -------------------------------------------------------------------------- */

static void draw_sea(void)
{
    float t = floorf(volcano.clock * 5) / 5, hot = clampf(heat_shown * 1.2f, 0, 1);
    int   top = sy(volcano.sea), mid = sx(0), x1;
    float shore, sh_y, flow = volcano.stream[TO_SEA].len >= volcano_shore() - 0.03f ? volcano.stream[TO_SEA].load : 0;
    Rgb   far = by_day(RGB(34, 40, 84), RGB(150, 96, 116), RGB(70, 160, 206)), near = by_day(RGB(8, 14, 42), RGB(34, 34, 76), RGB(12, 70, 134));

    volcano_path(TO_SEA, volcano_shore(), &shore, &sh_y);
    x1 = sx(shore);
    for (int y = clampi(top, 0, gfx.h); y < gfx.h; y++) {
        float d = (float)(y - top) / ((float)gfx.h - (float)top + 1);
        for (int x = 0; x < gfx.w; x++) {
            float n = noise2((float)x * lerpf(0.11f, 0.05f, d) + (float)y * 0.35f + t * 0.35f - 0.2f * volcano.cx, (float)y * lerpf(1.1f, 0.6f, d) - t * 0.5f, 40);
            Rgb   c = mix(far, near, floorf(d * 9) / 9);
            if (n > 0.64f)
                c = mix(c, by_day(RGB(90, 100, 150), RGB(250, 180, 150), RGB(200, 234, 246)), n > 0.78f ? 0.55f : 0.25f);
            float side = fabsf((float)(x - mid)) / (12 + 60 * d);
            if (side < 1 && n > 0.35f)
                c = mix(c, RGB(255, 116, 44), (1 - side) * 0.75f * hot * (1 - 0.5f * volcano.day));
            float by = fabsf((float)(x - x1)) / (6 + 26 * d);
            if (flow > 0 && by < 1 && n > 0.40f)
                c = mix(c, RGB(255, 140, 60), (1 - by) * 0.7f * (1 - d) * clampf(0.3f + flow, 0, 1));
            if (y == top && fabsf((float)(x - mid)) < 2.4f * volcano.half && volcano_ground(((float)x - 2 * volcano.cx) / 2) > volcano.sea - 1)
                c = mix(c, RGB(255, 255, 255), (0.22f + 0.35f * volcano.day) * (0.5f + n));      /* surf */
            gfx.px[y * gfx.w + x] = c;
        }
    }
    if (flow > 0)
        glow(x1, top, 6, RGB(255, 110, 40), 0.7f * clampf(0.3f + flow, 0, 1));

    static const char *const boat[] = { ".......w......", "......wwn.....", ".....wwwnr....", "....wwwwnrr...", "...wwwwwnrrr..", "........n.....", "NNNNNNNNNNNNN.", ".nnnnnnnnnnn.." };
    int bx = sx(volcano.boat_x), by = top + (int)(0.42f * (float)(gfx.h - top)) + (int)(1.2f * sinf(volcano.clock * 1.1f));
    float shade = 0.36f + 0.64f * volcano.day;
    for (int j = 0; j < 8; j++)
        for (int i = 0; i < 14; i++) {
            char ch = boat[j][i];
            if (ch != '.')
                px(bx + i, by - 7 + j, dim(ch == 'w' ? RGB(246, 242, 230) : ch == 'r' ? RGB(226, 84, 70) : ch == 'N' ? RGB(170, 104, 58) : RGB(116, 70, 44), shade));
        }
    if (volcano.dolphin > 0)
        for (int k = 0; k < 9; k++) {
            float u = (volcano.dolphin - 0.05f * (float)k) / 1.7f;
            int   dx = sx(volcano.dolphin_x + 14 * u), dy = top + (int)(0.75f * (float)(gfx.h - top)) - (int)(9 * 4 * u * (1 - u));
            if (u > 0 && u < 1) {
                px(dx, dy, dim(RGB(112, 140, 176), shade)), px(dx + 1, dy, dim(RGB(112, 140, 176), shade));
                if (k > 1 && k < 7)
                    px(dx, dy + 1, dim(RGB(206, 218, 232), shade));
                if (k == 4)
                    px(dx, dy - 1, dim(RGB(86, 110, 146), shade));
            } else if (u >= 1 && k < 3)
                for (int q = 0; q < 6; q++)
                    dot(dx + rndi(7) - 3, 2 * dy - rndi(5), RGB(230, 240, 250));
        }
}

static void draw_weather(void)
{
    Rgb tone = by_day(RGB(226, 228, 240), RGB(60, 40, 60), RGB(50, 56, 76));

    for (int i = 0; i < MAX_BIRDS; i++) {
        const Bird *b = &volcano.bird[i];
        if (!b->alive)
            continue;
        int x = sx(b->x), y = cell(2 * (volcano.foot - b->y)), up = (int)(1.9f * sinf(b->beat * 9));
        dot(x, y, tone);
        for (int k = 1; k < 4; k++)
            dot(x - k, y - (k == 3 ? up : up * k / 2), tone), dot(x + k, y - (k == 3 ? up : up * k / 2), tone);
    }
    int n = (int)(volcano.rain * (float)(gfx.w * gfx.h) / 34);
    for (int i = 0; i < n; i++) {
        float fall = hash(i, 32) * 2 * (float)gfx.h + volcano.clock * (60 + 30 * hash(i, 33));
        int   y = (int)fmodf(fall, 2 * (float)gfx.h), x = wrap((int)(hash(i, 31 + (int)(fall / (2 * (float)gfx.h))) * (float)gfx.w) + y / 4, gfx.w);
        Rgb   c = by_day(RGB(106, 124, 176), RGB(190, 160, 180), RGB(196, 218, 240));
        dot(x, y, c), dot(x, y + 1, c), dot(x + 1, y + 2, c);
    }
}

static void uni_volcano_frame(Canvas *c, const Stats *s, float dt)
{
    volcano_step(s, dt);
    heat_shown = settle(heat_shown, volcano.heat, 0.05f);
    draw_sky(dt, s->hour);
    draw_stars();
    draw_puffs(SMOKE);
    draw_bolt();
    draw_island();
    for (int k = 0; k <= STREAMS; k++)
        draw_lava(k);
    draw_fountain();
    draw_life(s->hour);
    draw_sea();
    draw_puffs(STEAM);
    draw_weather();
    gfx_present(c);
}

static void uni_volcano_release(void)
{
    FREE(sky);
    FREE(rock);
    gfx_release();
}

const Theme uni_volcano = { 12, uni_volcano_init, uni_volcano_frame, uni_volcano_release };
