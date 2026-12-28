/* ASCII volcano island. See volcano.h for what drives it. */
#include <string.h>

#include "noise.h"
#include "volcano.h"

static void ascii_volcano_init(int w, int h, const Stats *s)
{
    (void)s;
    volcano_init((float)w, 2 * (float)h);
}

static int sx(float x) { return cell(volcano.cx + x); }
static int sy(float height) { return cell((volcano.foot - height) / 2); }

static void draw_sky(Canvas *c, float hour)
{
    int sea = sy(volcano.sea);
    if (volcano.day < 0.5f)
        for (int i = 0; i < c->w * c->h / 40; i++)
            put(c, wrap((int)(hash(i, 1) * (float)c->w) - cell(volcano.clock * 0.15f), c->w), (int)(hash(i, 2) * (float)sea), i % 8 ? '.' : '+', (uint8_t)(238 + i % 12));

    float sun = (hour - 5.7f) / 14, night = fmodf(hour + 24 - 19.2f, 24) / 11, at = sun > 0 && sun < 1 ? sun : night;
    static const char *const disc[2][3] = { { " \\|/ ", "--O--", " /|\\ " }, { " _.. ", "(  _)", " `-' " } };
    if (at < 1) {
        bool day = sun > 0 && sun < 1;
        int  x = (int)(at * (float)(c->w - 5)) + cell(volcano.cx - volcano.w / 2 + 3 * sinf(volcano.clock * 0.11f));
        int  y = (int)((float)sea * (1 - 0.85f * sinf(at * 3.1416f))) + cell((volcano.foot - 0.8f * volcano.h) / 2);
        for (int k = 0; k < 3; k++)
            put_str(c, x, y - 1 + k, disc[!day][k], day ? 226 : 253);
    }
    for (int i = 0; i < c->w / 22; i++) {                           /* clouds */
        static const char *const cloud[3] = { "   .--.   ", " .(    ). ", "(___.__)__)" };
        int x = wrap(cell(hash(i, 9) * 3 * (float)c->w + volcano.clock * (0.5f + 0.5f * hash(i, 10))), c->w + 14) - 12, y = 1 + (int)(hash(i, 11) * (float)sea * 0.4f);
        for (int k = 0; k < 3; k++)
            put_str(c, x, y + k, cloud[k], volcano.day > 0.5f ? 250 : 240);
    }
}

static void draw_puffs(Canvas *c, int kind)
{
    for (int i = 0; i < MAX_PUFFS; i++) {
        const Puff *p = &volcano.puff[i];
        if (!p->alive || p->kind != kind)
            continue;
        float grow = p->age / p->life, r = p->r * (1 + 2.6f * sqrtf(grow));
        for (int y = -(int)(r / 2) - 1; y <= (int)(r / 2) + 1; y++)
            for (int x = -(int)r - 1; x <= (int)r + 1; x++) {
                float d = ((float)(x * x) + 4 * (float)(y * y)) / (r * r + 0.1f);
                if (d > 1 || hash(x + 31 * i, y + (int)(p->age * 2)) < 0.25f + 0.6f * grow)
                    continue;
                bool hot = kind == SMOKE && p->age < 1.6f && volcano.heat > 0.3f;
                put(c, sx(p->x) + x, sy(p->y) + y, grow < 0.25f ? '@' : grow < 0.5f ? '%' : grow < 0.75f ? 'o' : '.', hot ? 167 : kind == STEAM ? 253 : (uint8_t)(volcano.heat > 0.5f ? 240 + (i & 3) : 246 + (i & 3)));
            }
    }
}

static void draw_island(Canvas *c)
{
    int sea = sy(volcano.sea);
    for (int x = 0; x < c->w; x++) {
        float u = (float)x + 0.5f - volcano.cx, ground = volcano_ground(u);
        int   at = cell(u), top = sy(ground);
        for (int y = clampi(top, 0, c->h); y < sea && y < c->h; y++) {
            float high = (volcano.foot - 2 * (float)y) / volcano.tall, g = hash(at, y - sy(0));
            float woods = 0.50f + 0.16f * (noise1(u * 0.2f, 4) - 0.5f);
            char  ch;
            int   colour;
            if (volcano.land > 0.1f && u > 0.62f * volcano.half && high < 0.15f)
                ch = "#%n"[(int)(g * 2.99f)], colour = 238;
            else if (high < WOODS - 0.02f)
                ch = ".:. ,"[(int)(g * 4.99f)], colour = 180;
            else if (high < woods)
                ch = "&%Yf@"[(int)(g * 4.99f)], colour = volcano.ash > 0.5f ? (g < 0.5f ? 65 : 101) : volcano.day > 0.4f ? (g < 0.5f ? 34 : 70) : (g < 0.5f ? 22 : 28);
            else
                ch = "^.:n "[(int)(g * 4.99f)], colour = volcano.day > 0.4f ? 137 : 95;
            if (y == top && high > 0.3f)
                ch = fabsf(u) < 0.11f * volcano.half ? "vVw"[wrap(at, 3)] : wrap(at, 3) == 0 ? ';' : u < 0 ? '/' : '\\', colour = volcano.heat > 0.4f && high > 0.75f ? 209 : 144;
            put(c, x, y, ch, (uint8_t)colour);
        }
    }
}

static void draw_lava(Canvas *c)
{
    for (int k = 0; k <= STREAMS; k++) {
        const Stream *s = &volcano.stream[k];
        float end = k == TO_SEA ? fminf(s->len, volcano_shore()) : s->len;
        for (int i = 0; s->len > 0.01f && i <= (int)volcano.tall; i++) {
            float r = end * (float)i / volcano.tall, x, y;
            volcano_path(k, r, &x, &y);
            float run = noise1(r * 20 - volcano.clock * (0.8f + 1.6f * s->load), 60 + k);
            int   wide = s->load > 0.5f && r > 0.15f;
            for (int j = -wide; j <= wide; j++)
                put(c, sx(x) + j, sy(y), run > 0.62f ? '#' : run > 0.35f ? '%' : '*', j ? 160 : run > 0.62f ? 227 : run > 0.35f ? 214 : 202);
        }
    }
    int high = (int)(clampf(volcano.heat - 0.12f, 0, 1) * 0.24f * volcano.tall);
    for (int k = 0; k < high; k++)
        for (int j = -(high - k) / 2; j <= (high - k) / 2; j++)
            put(c, sx(0) + j, sy(0.96f * volcano.tall) - k, "|!#"[rndi(3)], j ? 208 : 228);
    for (int i = 0; i < MAX_BOMBS; i++) {
        const Bomb *b = &volcano.bomb[i];
        if (b->alive)
            put(c, sx(b->x), sy(b->y), b->age < 0.6f ? '*' : b->age < 1.4f ? 'o' : '.', b->age < 0.6f ? 228 : b->age < 1.4f ? 208 : 160);
    }
}

static void draw_life(Canvas *c, float hour)
{
    static const char *const hut[] = { "  _/^\\_  ", " /_____\\ ", " |o|_|o| " };
    static const float palm[] = { -0.63f, -0.42f, 0.44f, 0.52f };
    bool evening = hour < 6.5f || hour > 18.5f;

    if (volcano.tall < 14)
        return;
    for (int k = 0; k < 4; k++) {
        float u = palm[k] * volcano.half;
        int   x = sx(u), y = sy(fmaxf(volcano_ground(u) - 2, volcano.sea + 1)), lean = sinf(volcano.clock * 0.9f + (float)k) > 0.3f;
        put(c, x, y, '|', 137), put(c, x, y - 1, '|', 137);
        put_str(c, x - 2 + lean, y - 3, " _\\/_", 77), put_str(c, x - 2 + lean, y - 2, "/ || \\", 71);
    }
    float at = -0.52f * volcano.half;
    int   x = sx(at) - 4, y = sy(fmaxf(volcano_ground(at) - 2, volcano.sea + 1));
    for (int k = 0; k < 3; k++)
        put_str(c, x, y - 2 + k, hut[k], 179);
    if (evening)
        put(c, x + 2, y, 'o', 227), put(c, x + 6, y, 'o', 227);
    at -= 0.17f * volcano.half;
    x = sx(at), y = sy(volcano_ground(at) - 2);
    if (volcano_ground(at) - 1 > volcano.sea && volcano.rain < 0.5f) {
        if (evening)
            put(c, x, y, "^*"[(int)(volcano.clock * 5) % 2], 208);
        for (int k = -1; k <= 1; k += 2)
            put(c, x + 2 * k, sy(fmaxf(volcano_ground(at + 2 * (float)k) - 2, volcano.sea + 1)), "YiT"[(int)(volcano.clock * 3 + (float)k + 3) % 3], 223);
    }
}

static void draw_sea(Canvas *c)
{
    int   top = sy(volcano.sea);
    float flow = volcano.stream[TO_SEA].len >= volcano_shore() - 0.03f ? volcano.stream[TO_SEA].load : 0, shore, y1;

    volcano_path(TO_SEA, volcano_shore(), &shore, &y1);
    for (int y = clampi(top, 0, c->h); y < c->h; y++)
        for (int x = 0; x < c->w; x++) {
            float n = noise2((float)x * 0.22f + (float)y * 0.7f + volcano.clock * 0.6f, (float)y * 1.3f - volcano.clock * 0.35f, 40), d = (float)(y - top) / (float)(c->h - top + 1);
            int   colour = volcano.day > 0.4f ? (n > 0.6f ? 117 : 32) : n > 0.6f ? 67 : 24;
            float side = fabsf((float)(x - sx(0))) / (6 + 26 * d), by = fabsf((float)(x - sx(shore))) / (3 + 9 * d);
            if (side < 1 && n > 0.45f && volcano.heat > 0.25f && hash(x, y + (int)(volcano.clock * 2)) < volcano.heat)
                colour = side < 0.5f ? 209 : 131;
            if (flow > 0 && by < 1 && n > 0.45f)
                colour = 208;
            put(c, x, y, n > 0.72f ? '^' : n > 0.55f ? '~' : n > 0.38f ? '-' : ' ', (uint8_t)colour);
        }
    int x = sx(volcano.boat_x), y = top + (c->h - top) / 3;
    put_str(c, x, y - 1, "  /|\\", 254), put_str(c, x, y, " /_|_\\", 254), put_str(c, x, y + 1, "\\_____/", 173);
    if (volcano.dolphin > 0) {
        float u = volcano.dolphin / 1.7f;
        if (u < 1)
            put_str(c, sx(volcano.dolphin_x + 14 * u), top + (c->h - top) * 3 / 4 - (int)(5 * 4 * u * (1 - u) / 2), u < 0.4f ? "_/>" : u < 0.65f ? "=^>" : "~\\_", 146);
        else
            put_str(c, sx(volcano.dolphin_x + 14), top + (c->h - top) * 3 / 4, "'*'", 195);
    }
}

static void volcano_frame(Canvas *c, const Stats *s, float dt)
{
    volcano_step(s, dt);
    draw_sky(c, s->hour);
    draw_puffs(c, SMOKE);
    if (volcano.flash > 0.3f) {
        int x = sx(volcano.bolt_x), y = clampi(sy(1.25f * volcano.tall), 0, c->h);
        for (int k = 0; k < (int)(0.33f * volcano.tall); k++) {
            int step = (int)(hash(k, volcano.bolt) * 2.99f) - 1;
            put(c, x, y + k, "/|\\"[step + 1], 231);
            x += step;
        }
    }
    draw_island(c);
    draw_lava(c);
    draw_life(c, s->hour);
    draw_sea(c);
    draw_puffs(c, STEAM);

    for (int i = 0; i < MAX_BIRDS; i++) {
        const Bird *b = &volcano.bird[i];
        if (b->alive)
            put(c, sx(b->x), sy(b->y), sinf(b->beat * 7) > 0 ? 'v' : '~', volcano.day > 0.4f ? 253 : 247);
    }
    for (int i = 0; i < (int)(volcano.rain * (float)(c->w * c->h) / 16); i++) {
        float fall = hash(i, 32) * (float)c->h + volcano.clock * (15 + 8 * hash(i, 33));
        int   y = (int)fmodf(fall, (float)c->h);
        put(c, wrap((int)(hash(i, 31 + (int)(fall / (float)c->h)) * (float)c->w) + y / 2, c->w), y, i % 3 ? '\'' : '\\', i % 2 ? 67 : 110);
    }
}

static void volcano_release(void)
{
}

const Theme theme_volcano = { 12, ascii_volcano_init, volcano_frame, volcano_release };
