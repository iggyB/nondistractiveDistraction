/* Unicode space shooter. Download sends enemies (and a boss when it is heavy),
 * upload is the ship's firepower, CPU load is the speed of the game. The asteroid
 * belt is memory in use, and the passing freighters are disk traffic. */
#include <limits.h>
#include <stdio.h>
#include <string.h>

#include "gfx.h"
#include "noise.h"
#include "space.h"

#define MAX_ENEMIES 80
#define MAX_SHOTS   96
#define MAX_SPARKS  500
#define MAX_RINGS   8
#define SHIP_W      18
#define SHIP_H      6

enum { DART, SAUCER, SQUID, CRAB, BOMBER, MINE, BUG, ROCK, BOSS, NKINDS };
enum { STRAIGHT, WAVY, ZIGZAG, SWOOP };
enum { LASER, SPREAD, MISSILE };

typedef struct {
    int  type, move, hp;
    float x, y, home, phase, speed, hurt;
    Rgb  colour;
    bool alive;
} Enemy;
typedef struct { float x, y, vy; int type; bool alive; } Shot;
typedef struct { float x, y, vx, vy, life, span; bool smoke; } Spark;
typedef struct { float x, y, age, size; } Ring;
typedef struct { float x; int y, depth; Rgb colour; } Star;

/* A main colour, B darker, C glowing accent, W window, L blinking light.
 * Two frames where the second differs. Facing left. */
typedef struct { const char *art[2][12]; int w, h, hp, points; Rgb accent; } Kind;

static const Kind kind[NKINDS] = {
    [DART] = { { { "........BBBB",
                   "CCWWAAAAAA..",
                   "CCWWAAAAAA..",
                   "........BBBB" } }, 12, 4, 1, 10, RGB(255, 200, 90) },
    [SAUCER] = { { { "....WWWWWW....",
                     "..AAAAAAAAAA..",
                     "AALLAACCAALLAA",
                     "..BBBBBBBBBB.." },
                   { "....WWWWWW....",
                     "..AAAAAAAAAA..",
                     "AACCAALLAACCAA",
                     "..BBBBBBBBBB.." } }, 14, 4, 2, 25, RGB(255, 240, 120) },
    [SQUID] = { { { "....AAAA....",
                    "..AAAAAAAA..",
                    "AACCAAAACCAA",
                    "AAAAAAAAAAAA",
                    "..AA....AA..",
                    "AA........AA" },
                  { "....AAAA....",
                    "..AAAAAAAA..",
                    "AACCAAAACCAA",
                    "AAAAAAAAAAAA",
                    "..AA....AA..",
                    "....AAAA...." } }, 12, 6, 1, 15, RGB(20, 20, 40) },
    [CRAB] = { { { "AA..........AA",
                   "..AA......AA..",
                   "..AAAAAAAAAA..",
                   "AACCAAAAAACCAA",
                   "AAAAAAAAAAAAAA",
                   "..AA......AA.." },
                 { "..............",
                   "AAAA......AAAA",
                   "AAAAAAAAAAAAAA",
                   "..CCAAAAAACC..",
                   "..AAAAAAAAAA..",
                   "AA..........AA" } }, 14, 6, 2, 20, RGB(255, 80, 80) },
    [BOMBER] = { { { "........AAAABBBBBB..",
                     "....AAAAAAAAAABB....",
                     "CCWWWWAAAAAAAAAABBBB",
                     "CCAAAALLAALLAALLBBBB",
                     "....AAAAAAAAAABB....",
                     "........AAAABBBBBB.." } }, 20, 6, 6, 80, RGB(255, 120, 60) },
    [MINE] = { { { "....AA....",
                   "..AACCAA..",
                   "AACCLLCCAA",
                   "AACCLLCCAA",
                   "..AACCAA..",
                   "....AA...." } }, 10, 6, 2, 30, RGB(150, 40, 50) },
    [BUG] = { { { "CCAAAA",
                  "..BB.." },
                { "CCAAAA",
                  "BB..BB" } }, 6, 2, 1, 5, RGB(255, 90, 160) },
    [ROCK] = { { { 0 } }, 12, 6, 3, 20, 0 },            /* drawn from noise */
    [BOSS] = { { { "............BBBBBBBBBBBB........",
                   "........AAAAAAAAAAAABBBBBB......",
                   "..CCAAAAAAAAAAAAAAAAAABBBBBB....",
                   "CCCCBBBBAAWWWWWWAAAAAAAABBBBBBBB",
                   "....AAAAAAWWWWWWWWAAAAAAAABBBBLL",
                   "..AAAAAALLAALLAALLAALLAAAAAABBLL",
                   "..AAAAAALLAALLAALLAALLAAAAAABBLL",
                   "....AAAAAAAAAAAAAAAAAAAAAABBBBLL",
                   "CCCCBBBBAAAAAAAAAAAAAAAABBBBBBBB",
                   "..CCAAAAAAAAAAAAAAAAAABBBBBB....",
                   "........AAAAAAAAAAAABBBBBB......",
                   "............BBBBBBBBBBBB........" } }, 32, 12, 70, 1000,
               RGB(255, 60, 60) },
};

/* A hull, B dark hull, W canopy, C engine, G gun. */
static const char *const ship_art[SHIP_H] = {
    "AAAAAA............",
    "..BBAAAAAA..GG....",
    "CCAAAAAAWWWWAAAA..",
    "CCAAAAAAAAAAAAAAAA",
    "..BBAAAAAA..GG....",
    "AAAAAA............",
};

static const Rgb livery[] = {
    RGB(112, 200, 120), RGB(214, 150, 80), RGB(186, 112, 206), RGB(96, 170, 220),
    RGB(222, 98, 110),  RGB(206, 200, 96), RGB(120, 210, 196), RGB(170, 170, 190),
};

static int   W, H;
static Enemy enemy[MAX_ENEMIES];
static Shot  shot[MAX_SHOTS];
static Spark spark[MAX_SPARKS];
static int   next_spark, next_ring;
static Ring  ring[MAX_RINGS];
static Star *star;
static int   nstar;
static Rgb  *backdrop, *scene;     /* the nebula, and the same with the planet */
static int   scene_x;               /* planet position in the scene */
static float nebula_x;              /* how far the nebula has scrolled */
static int   nebula_at, nebula_seed;
static Rgb   nebula_tint[2];
static int   ship_x = 6;            /* even, so that the ship fills whole cells */
static float ship_y, clock_, enemy_due, shot_due, missile_due, boss_due, shield;
static long  score;

static struct { float x, r; int y, type, seed; } planet;

static void new_planet(float x)
{
    planet.r = rndf(0.16f, 0.34f) * (float)H;
    planet.x = x;
    planet.y = rndi(H);
    planet.type = rndi(4);
    planet.seed = rndi(10000);
}

/* Paint columns first .. W-1 of the nebula. */
static void paint_nebula(int first)
{
    int seed = nebula_seed;
    for (int y = 0; y < H; y++)
        for (int x = first; x < W; x++) {
            float fx = (float)(x + nebula_at), fy = (float)y * 2;
            float a = 0.6f * noise2(fx / 60, fy / 60, seed) + 0.3f * noise2(fx / 22, fy / 22, seed + 99)
                    + 0.1f * noise2(fx / 7, fy / 7, seed + 500);
            float b = 0.7f * noise2(fx / 80, fy / 70, seed + 1000) + 0.3f * noise2(fx / 18, fy / 18, seed + 2000);
            Rgb c = mix(RGB(4, 5, 14), nebula_tint[0], clampf((a - 0.42f) * 2.6f, 0, 0.8f));
            backdrop[y * W + x] = mix(c, nebula_tint[1], clampf((b - 0.5f) * 2.4f, 0, 0.7f));
        }
}

/* Slide the nebula and paint what comes into view. Returns whether it moved. */
static bool scroll_nebula(void)
{
    int step = cell(nebula_x) - nebula_at;
    if (step <= 0)
        return false;
    step = step < W ? step : W;
    nebula_at = cell(nebula_x);
    for (int y = 0; y < H; y++)
        memmove(backdrop + y * W, backdrop + y * W + step, (size_t)(W - step) * sizeof(Rgb));
    paint_nebula(W - step);
    return true;
}

static void shooter_init(int w, int h, const Stats *s)
{
    static const Rgb tint[] = { RGB(44, 20, 70), RGB(16, 40, 76), RGB(70, 22, 40), RGB(12, 54, 56) };
    gfx_init(w, h);
    space_init(w, h, s->full);
    W = gfx.w;
    H = gfx.h;
    memset(enemy, 0, sizeof enemy);
    memset(shot, 0, sizeof shot);
    memset(spark, 0, sizeof spark);
    for (int i = 0; i < MAX_RINGS; i++)
        ring[i].age = 9;
    ship_y = (float)H / 2;
    boss_due = 8;
    new_planet(rndf(0.4f, 0.9f) * (float)W);

    int first = rndi(4);
    nebula_tint[0] = tint[first];
    nebula_tint[1] = tint[(first + 1 + rndi(3)) % 4];
    nebula_seed = rndi(10000);
    nebula_x = 0;
    nebula_at = 0;
    gfx_save(&backdrop);                        /* for its size; painted next */
    paint_nebula(0);
    gfx_load(backdrop);
    gfx_save(&scene);
    scene_x = INT_MIN;

    nstar = W * H / 110;
    star = renew(star, (size_t)nstar, sizeof *star);
    for (int i = 0; i < nstar; i++) {
        static const Rgb hue[] = { RGB(220, 230, 255), RGB(255, 236, 210), RGB(190, 210, 255) };
        int depth = rndi(3);
        star[i] = (Star){ rndf(0, (float)W), rndi(2 * H), depth,
                          dim(hue[rndi(3)], 0.38f + 0.3f * (float)depth) };
    }
}

/* ---- Effects ------------------------------------------------------------- */

static void add_spark(float x, float y, float vx, float vy, float life, bool smoke)
{
    spark[next_spark] = (Spark){ x, y, vx, vy, life, life, smoke };
    next_spark = (next_spark + 1) % MAX_SPARKS;
}

static void explode(float x, float y, int n, bool big)
{
    while (n-- > 0) {
        float a = rndf(0, 6.283f), v = rndf(2, big ? 34 : 20);
        add_spark(x, y, 2 * v * cosf(a), v * sinf(a), rndf(0.3f, big ? 1.3f : 0.7f), false);
    }
    if (big) {
        ring[next_ring] = (Ring){ x, y, 0, 22 };
        next_ring = (next_ring + 1) % MAX_RINGS;
    }
}

/* ---- Enemies ------------------------------------------------------------- */

static Enemy *add_enemy(int type, float x, float y, int move, Rgb colour)
{
    for (int i = 0; i < MAX_ENEMIES; i++) {
        if (enemy[i].alive)
            continue;
        enemy[i] = (Enemy){ .type = type, .move = move, .hp = kind[type].hp, .x = x, .y = y,
                            .home = y, .phase = rndf(0, 6), .speed = rndf(17, 32),
                            .colour = colour, .alive = true };
        return &enemy[i];
    }
    return NULL;
}

static void spawn(float down)
{
    Rgb   c = livery[rndi((int)(sizeof livery / sizeof *livery))];
    float y = rndf(4, (float)H - 9);
    float pick = rndf(0, 1);

    if (pick < 0.14f) {                         /* a swarm in a wavy line */
        float phase = rndf(0, 6);
        for (int i = 0; i < 6; i++) {
            Enemy *e = add_enemy(BUG, (float)W + 9 * (float)i, y, WAVY, c);
            if (e) {
                e->speed = 34;
                e->phase = phase - 0.55f * (float)i;
            }
        }
    } else if (pick < 0.26f) {
        Enemy *e = add_enemy(ROCK, (float)W, y, STRAIGHT, mix(RGB(120, 108, 98), c, 0.15f));
        if (e)
            e->speed = rndf(12, 24);
    } else if (pick < 0.26f + 0.14f * down) {
        add_enemy(BOMBER, (float)W, y, STRAIGHT, c);
    } else {
        static const int usual[] = { DART, SAUCER, SQUID, CRAB, MINE };
        int type = usual[rndi(5)];
        add_enemy(type, (float)W, y, type == DART ? (rndi(2) ? SWOOP : STRAIGHT)
                                     : type == MINE ? STRAIGHT : rndi(4), c);
    }
}

static void move_enemies(float pace, float dt)
{
    for (int i = 0; i < MAX_ENEMIES; i++) {
        Enemy *e = &enemy[i];
        if (!e->alive)
            continue;
        const Kind *k = &kind[e->type];
        float t = clock_ + e->phase;

        e->hurt -= dt;
        if (e->type == BOSS) {                  /* arrives, hovers, finally leaves */
            e->phase += dt;
            float goal = e->phase < 40 ? (float)W * 0.66f : (float)W + 60;
            e->x += clampf(goal - e->x, -26 * dt, 26 * dt);
            e->y = (float)H / 2 - 6 + ((float)H / 2 - 9) * 0.8f * sinf(clock_ * 0.5f);
            if (e->phase >= 40 && e->x > (float)W)
                e->alive = false;
            continue;
        }
        e->x -= e->speed * pace * dt;
        switch (e->move) {
        case WAVY:   e->y = e->home + 5 * sinf(t * 2.4f); break;
        case ZIGZAG: e->y = e->home + 5 * (fabsf(fmodf(t, 2) - 1) * 2 - 1); break;
        case SWOOP:  e->y += clampf(ship_y - 2 - e->y, -5 * dt, 5 * dt); break;
        }
        e->y = clampf(e->y, 2, (float)(H - k->h - 2) > 2 ? (float)(H - k->h - 2) : 2);

        if (e->x < (float)-k->w) {
            e->alive = false;
        } else if (e->x < ship_x + SHIP_W && e->x + (float)k->w > ship_x &&
                   e->y < ship_y + SHIP_H / 2 && e->y + (float)k->h > ship_y - SHIP_H / 2) {
            e->alive = false;
            shield = 0.8f;
            explode(e->x + 2, e->y + 2, 24, false);
        }
    }
}

static Rgb enemy_key(char ch, const void *ctx)
{
    const Enemy *e = ctx;
    Rgb c;
    switch (ch) {
    case 'A': c = e->colour; break;
    case 'B': c = dim(e->colour, 0.55f); break;
    case 'C': c = kind[e->type].accent; break;
    case 'W': c = RGB(170, 230, 250); break;
    case 'L': c = fmodf(clock_ * 2 + e->phase, 1) < 0.5f ? RGB(255, 250, 200) : RGB(150, 60, 40); break;
    default:  return NO_COLOUR;
    }
    return e->hurt > 0 ? mix(c, RGB(255, 255, 255), 0.7f) : c;
}

static void draw_enemy(const Enemy *e)
{
    const Kind *k = &kind[e->type];
    int x = cell(e->x / 2) * 2, y = cell(e->y / 2) * 2;     /* whole cells: crisp */

    if (e->type == ROCK) {                      /* a tumbling asteroid */
        float turn = clock_ * 0.8f + e->phase;
        for (int j = 0; j < k->h; j++)
            for (int i = 0; i < k->w; i++) {
                float u = ((float)i + 0.5f) / (float)k->w * 2 - 1;
                float v = ((float)j + 0.5f) / (float)k->h * 2 - 1;
                float a = atan2f(v, u) + turn, d = sqrtf(u * u + v * v);
                if (d > 0.72f + 0.28f * sinf(a * 3) * sinf(a * 2 + e->phase))
                    continue;
                float pit = noise2(cosf(a) * d * 2 + 9, sinf(a) * d * 2 + 9, (int)(e->phase * 100));
                Rgb   c = dim(e->colour, clampf(0.75f - 0.35f * (u + v) * 0.7f + pit * 0.4f - 0.2f, 0.2f, 1));
                px(x + i, y + j, e->hurt > 0 ? mix(c, RGB(255, 255, 255), 0.6f) : c);
            }
        return;
    }
    int f = kind[e->type].art[1][0] && fmodf(clock_ * 1.6f + e->phase, 1) < 0.5f;
    if (e->type == MINE)
        glow(x + 5, y + 3, 5, RGB(255, 40, 40), 0.25f + 0.2f * sinf(clock_ * 5 + e->phase));
    sprite(x, y, k->art[f], k->w, k->h, false, enemy_key, e);
}

/* ---- Ship ---------------------------------------------------------------- */

static const Enemy *closest(void)
{
    const Enemy *near = NULL;
    for (int i = 0; i < MAX_ENEMIES; i++)
        if (enemy[i].alive && enemy[i].x > ship_x + SHIP_W && (!near || enemy[i].x < near->x))
            near = &enemy[i];
    return near;
}

/* Aim at the closest enemy when armed, otherwise slip out of the way. */
static void steer(float up, float dt)
{
    const Enemy *near = closest();
    float target = (float)H / 2 + (float)H / 4 * sinf(clock_ * 0.4f);

    if (near) {
        float y = near->y + (float)kind[near->type].h / 2, gap = near->x - (ship_x + SHIP_W);
        if (up > 0.15f && gap > 12)
            target = y;
        else if (gap < 50 && fabsf(y - ship_y) < 9)
            target = y > (float)H / 2 ? y - 12 : y + 12;
        else
            target = ship_y;
    }
    float most = lerpf(28, 62, up) * dt;
    ship_y += clampf(target - ship_y, -most, most);
    ship_y = clampf(ship_y, 5, (float)H - 6 > 5 ? (float)H - 6 : 5);
}

static void add_shot(int type, float dy, float vy)
{
    for (int i = 0; i < MAX_SHOTS; i++)
        if (!shot[i].alive) {
            shot[i] = (Shot){ ship_x + SHIP_W, ship_y + dy, vy, type, true };
            return;
        }
}

/* More upload: faster fire, then twin guns, then a spread and homing missiles. */
static void fire(float up, float dt)
{
    shot_due -= dt;
    if (up > 0 && shot_due <= 0) {
        if (up < 0.35f) {
            add_shot(LASER, 0, 0);
        } else {
            add_shot(LASER, -2, 0);
            add_shot(LASER, 1, 0);
        }
        if (up > 0.65f) {
            add_shot(SPREAD, -2, -13);
            add_shot(SPREAD, 1, 13);
        }
        shot_due = lerpf(2.5f, 0.11f, sqrtf(up));
    }
    missile_due -= dt;
    if (up > 0.5f && missile_due <= 0 && closest()) {
        add_shot(MISSILE, rndi(2) ? 3 : -4, 0);
        missile_due = lerpf(2.4f, 0.8f, up);
    }
}

static void move_shots(float dt)
{
    const Enemy *near = closest();

    for (int i = 0; i < MAX_SHOTS; i++) {
        Shot *b = &shot[i];
        if (!b->alive)
            continue;
        float step = (b->type == MISSILE ? 75.0f : 140.0f) * dt;
        if (b->type == MISSILE) {
            if (near)
                b->vy = clampf((near->y + (float)kind[near->type].h / 2 - b->y) * 4, -34, 34);
            add_spark(b->x - 1, b->y, rndf(-14, -4), rndf(-2, 2), rndf(0.3f, 0.7f), true);
        }
        b->y += b->vy * dt;

        Enemy *hit = NULL;                      /* first enemy along this step */
        for (int k = 0; k < MAX_ENEMIES; k++) {
            Enemy *e = &enemy[k];
            if (e->alive && b->y >= e->y - 1 && b->y <= e->y + (float)kind[e->type].h &&
                e->x + (float)kind[e->type].w >= b->x && e->x <= b->x + step + 3 &&
                (!hit || e->x < hit->x))
                hit = e;
        }
        b->x += step;
        if (hit) {
            const Kind *k = &kind[hit->type];
            float cx = hit->x + (float)k->w / 2, cy = hit->y + (float)k->h / 2;
            b->alive = false;
            hit->hp -= b->type == MISSILE ? 4 : 1;
            hit->hurt = 0.08f;
            if (hit->hp > 0) {
                explode(hit->x, b->y, 3, false);
                continue;
            }
            hit->alive = false;
            score += k->points;
            bool big = hit->type == BOMBER || hit->type == MINE || hit->type == BOSS;
            explode(cx, cy, hit->type == BOSS ? 160 : big ? 40 : 16, big);
            if (hit->type == BOSS) {
                explode(cx - 10, cy + 3, 50, true);
                explode(cx + 10, cy - 3, 50, true);
                boss_due = 35;
            }
        } else if (b->x >= (float)W || b->y < 0 || b->y >= (float)H) {
            b->alive = false;
        }
    }
}

static Rgb ship_key(char ch, const void *ctx)
{
    (void)ctx;
    switch (ch) {
    case 'A': return RGB(206, 216, 232);
    case 'B': return RGB(110, 124, 156);
    case 'W': return RGB(80, 190, 240);
    case 'C': return RGB(255, 170, 70);
    case 'G': return RGB(230, 90, 80);
    }
    return NO_COLOUR;
}

static void draw_ship(float heat)
{
    int y = cell((ship_y - SHIP_H / 2) / 2) * 2;
    int flame = 2 + (int)(heat * 5 + rndf(0, 2));

    for (int i = 0; i < flame; i++) {
        float t = (float)i / (float)flame;
        Rgb   c = mix(RGB(255, 244, 190), RGB(255, 80, 30), t);
        px_mix(ship_x - 1 - i, y + 2, c, 1 - t * 0.7f);
        px_mix(ship_x - 1 - i, y + 3, c, 1 - t * 0.7f);
    }
    glow(ship_x - 2, y + 3, 3 + 2 * heat, RGB(255, 130, 50), 0.35f);
    sprite(ship_x, y, ship_art, SHIP_W, SHIP_H, false, ship_key, NULL);

    if (shield > 0)
        for (int j = -7; j <= 7; j++)
            for (int i = -15; i <= 15; i++) {
                float d = (float)(i * i) / 225 + (float)(j * j) / 49;
                if (d <= 1)
                    px_add(ship_x + SHIP_W / 2 + i, y + 3 + j, RGB(90, 200, 255),
                           shield * (d > 0.7f ? 0.9f : 0.15f));
            }
}

/* ---- Scene --------------------------------------------------------------- */

static void draw_planet(void)
{
    static const Rgb hue[4][2] = {
        { RGB(196, 142, 96),  RGB(126, 74, 58) },       /* banded giant */
        { RGB(60, 116, 176),  RGB(74, 140, 84) },       /* seas and land */
        { RGB(150, 146, 142), RGB(92, 90, 94) },        /* cratered moon */
        { RGB(206, 184, 140), RGB(150, 118, 92) },      /* with rings */
    };
    int   cx = (int)planet.x, r = (int)planet.r;
    float R = planet.r;

    for (int y = -r; y <= r; y++)
        for (int x = -2 * r; x <= 2 * r; x++) {
            float u = (float)x / (2 * R), v = (float)y / R, d2 = u * u + v * v;
            if (d2 > 0.98f || !on_screen(cx + x, planet.y + y))
                continue;
            float z = sqrtf(1 - d2);
            float sun = clampf(-0.55f * u - 0.45f * v + 0.6f * z, 0.10f, 1);
            float n;
            if (planet.type == 0 || planet.type == 3)
                n = noise1(v * 6 + 0.25f * noise2(u * 4 + 9, v * 5 + 9, planet.seed), planet.seed);
            else
                n = 0.65f * noise2(u * 3 + 9, v * 3 + 9, planet.seed)
                  + 0.35f * noise2(u * 8 + 20, v * 8 + 20, planet.seed + 50);
            if (planet.type == 1)
                n = n > 0.52f ? 1 : 0;
            px(cx + x, planet.y + y, dim(mix(hue[planet.type][0], hue[planet.type][1], n), sun * 0.75f));
        }
    if (planet.type == 3)
        for (int x = (int)(-4.2f * R); x <= (int)(4.2f * R); x++)
            for (int y = -r; y <= r; y++) {
                float u = (float)x / (2 * R), v = ((float)y - 0.16f * (float)x / 2) / (R * 0.28f);
                float d = sqrtf(u * u + v * v);
                bool  behind = v < 0 && u * u + (float)(y * y) / (R * R) < 1;
                if (d > 1.35f && d < 2.05f && !(d > 1.66f && d < 1.74f) && !behind)
                    px_mix(cx + x, planet.y + y, RGB(196, 176, 140), 0.45f);
            }
}

/* Asteroids tumble slowly; memory in use is how many there are. */
static void draw_rocks(void)
{
    static const Rgb stone[] = { RGB(122, 108, 96), RGB(98, 96, 106), RGB(134, 104, 82) };

    for (int i = 0; i < space.nrocks; i++) {
        const Rock *r = &space.rock[i];
        if (!r->on)
            continue;
        float size = 1.3f + 1.3f * (float)r->size, turn = clock_ * 0.25f * r->speed / 4 + (float)r->id;
        int   cx = cell(2 * r->x), cy = cell(2 * r->y), reach = (int)size + 1;
        for (int y = -reach; y <= reach; y++)
            for (int x = -2 * reach; x <= 2 * reach; x++) {
                float u = (float)x / 2, v = (float)y, d = sqrtf(u * u + v * v);
                if (d > size * 1.25f)
                    continue;
                float a = atan2f(v, u) + turn;
                float edge = size * (0.95f + 0.16f * sinf(3 * a + (float)r->id) + 0.10f * sinf(5 * a));
                if (d > edge)
                    continue;
                float sun = clampf(0.62f - 0.45f * (u + 1.2f * v) / size, 0.2f, 1);
                float pit = noise2(cosf(a) * d * 0.9f + 40, sinf(a) * d * 0.9f + 40, r->id);
                px(cx + x, cy + y, dim(stone[r->id % 3], sun * (0.55f + 0.6f * pit)));
            }
    }
}

/* Freighters; disk traffic is how many there are, and how much they carry. */
static Rgb freight_key(char ch, const void *ctx)
{
    static const Rgb crate[] = { RGB(206, 120, 52), RGB(64, 132, 180), RGB(188, 172, 84), RGB(112, 150, 92) };
    int id = *(const int *)ctx;
    switch (ch) {
    case 'c': return crate[id % 4];
    case 'C': return dim(crate[id % 4], 0.65f);
    case 'h': return RGB(170, 176, 190);
    case 'd': return RGB(92, 96, 110);
    case 'w': return RGB(140, 230, 255);
    }
    return NO_COLOUR;
}

static void draw_freighters(void)
{
    static const char *const box_art[] = { "cccccccc", "cCcCcCcC", "dddddddd" };
    static const char *const cab_art[] = { "hhhhh...", "hhhwwhh.", "dddddddd" };

    for (int i = 0; i < MAX_FREIGHTERS; i++) {
        const Freighter *f = &space.freighter[i];
        if (!f->alive)
            continue;
        int x = 2 * cell(f->x), y = 2 * cell(f->y);
        glow(x - 1, y + 2, 2.5f, RGB(255, 150, 60), 0.6f + 0.3f * sinf(clock_ * 17));
        for (int k = 0; k < f->crates; k++) {
            int id = (int)(hash(f->id, k) * 100);
            sprite(x + 8 * k, y, box_art, 8, 3, false, freight_key, &id);
        }
        sprite(x + 8 * f->crates, y, cab_art, 8, 3, false, freight_key, &f->id);
    }
}

static void draw_effects(float dt)
{
    for (int i = 0; i < MAX_SPARKS; i++) {
        Spark *p = &spark[i];
        if (p->life <= 0)
            continue;
        p->life -= dt;
        p->x += p->vx * dt;
        p->y += p->vy * dt;
        float t = clampf(p->life / p->span, 0, 1);
        Rgb c = p->smoke ? mix(RGB(60, 60, 70), RGB(255, 170, 80), t * t)
              : t > 0.6f ? mix(RGB(255, 200, 80), RGB(255, 255, 230), (t - 0.6f) * 2.5f)
                         : mix(RGB(120, 30, 20), RGB(255, 200, 80), t * 1.6f);
        px_mix(cell(p->x), cell(p->y), c, clampf(t * 2, 0, 1));
        if (!p->smoke)
            px_mix(cell(p->x) + 1, cell(p->y), c, clampf(t * 2, 0, 1));
    }
    for (int i = 0; i < MAX_RINGS; i++) {
        Ring *r = &ring[i];
        if (r->age >= 0.6f)
            continue;
        r->age += dt;
        float t = r->age / 0.6f, radius = r->size * sqrtf(clampf(t, 0, 1));
        for (int a = 0; a < 120; a++) {
            float w = 6.2831853f * (float)a / 120;
            dot(cell(r->x + 2 * radius * cosf(w)), cell(2 * (r->y + radius * sinf(w))),
                mix(RGB(255, 240, 200), RGB(120, 60, 40), t));
        }
    }
}

/* Drawn last, and only where nothing else has been drawn. */
static void draw_stars(float pace, float heat, float dt)
{
    static const float speed[] = { 3, 10, 28 };

    for (int i = 0; i < nstar; i++) {
        Star *p = &star[i];
        p->x -= speed[p->depth] * pace * dt;
        if (p->x < 0) {
            p->x = fmodf(p->x, (float)W) + (float)W;
            p->y = rndi(2 * H);
        }
        int streak = p->depth == 2 ? 1 + (int)(heat * 5) : 1;
        for (int k = 0; k < streak; k++) {
            int  x = (int)p->x + k, cx = x / 2 * 2, cy = p->y / 4 * 2;
            bool empty = x < W;
            for (int j = 0; j < 4 && empty; j++) {
                int at = (cy + j / 2) * W + cx + j % 2;
                empty = gfx.px[at] == backdrop[at];
            }
            if (empty)
                dot(x, p->y, p->colour);
        }
    }
}

static void shooter_frame(Canvas *c, const Stats *s, float dt)
{
    float pace = 0.6f + 1.8f * s->heat;

    clock_ += dt;
    ship_x = 6 + 2 * bounce(clock_ / 2, W / 12);
    shield -= dt;
    enemy_due -= dt;
    if (s->down > 0 && enemy_due <= 0) {
        spawn(s->down);
        enemy_due = lerpf(5, 0.22f, sqrtf(s->down)) * rndf(0.6f, 1.4f);
    }
    if (s->down > 0.7f && (boss_due -= dt) <= 0 && H >= 30) {
        Enemy *e = add_enemy(BOSS, (float)W + 4, (float)H / 2, STRAIGHT, RGB(150, 116, 170));
        if (e)
            e->phase = 0;
        boss_due = 60;
    }
    steer(s->up, dt);
    fire(s->up, dt);
    move_shots(dt);
    move_enemies(pace, dt);

    planet.x -= 1.6f * pace * dt;
    if (planet.x < -4.5f * planet.r)
        new_planet((float)W + 4.5f * 0.34f * (float)H);
    nebula_x += 0.8f * pace * dt;
    if (scroll_nebula() || (int)planet.x != scene_x) {
        scene_x = (int)planet.x;
        gfx_load(backdrop);
        draw_planet();
        gfx_save(&scene);
    } else {
        gfx_load(scene);
    }
    space_step(s, pace, dt);
    draw_rocks();
    draw_freighters();

    for (int i = 0; i < MAX_SHOTS; i++) {
        const Shot *b = &shot[i];
        if (!b->alive)
            continue;
        int x = cell(b->x), y = cell(b->y);
        Rgb col = b->type == LASER ? RGB(110, 240, 255) : b->type == SPREAD ? RGB(150, 255, 130)
                                                                            : RGB(255, 210, 150);
        for (int k = 0; k < (b->type == MISSILE ? 3 : 5); k++) {
            px(x + k, y, mix(col, RGB(255, 255, 255), k > 2 ? 0.6f : 0));
            px_add(x + k, y - 1, col, 0.16f);
            px_add(x + k, y + 1, col, 0.16f);
        }
    }
    const Enemy *boss = NULL;
    for (int i = 0; i < MAX_ENEMIES; i++)
        if (enemy[i].alive) {
            draw_enemy(&enemy[i]);
            if (enemy[i].type == BOSS)
                boss = &enemy[i];
        }
    draw_ship(s->heat);
    draw_stars(pace, s->heat, dt);
    draw_effects(dt);

    char line[32];
    snprintf(line, sizeof line, "SCORE %07ld", score);
    int x, y;
    roam(clock_, 1, W / 2, H / 2, (int)strlen(line), &x, &y);
    text(x, y, line, RGB(190, 200, 220));
    if (boss) {                                 /* its health, just above it */
        int len = kind[BOSS].w / 2, left = cell(boss->x / 2), row = cell(boss->y / 2) - 1;
        for (int i = 0; i < len; i++)
            glyph(left + i, row, 0x2501, i * kind[BOSS].hp < boss->hp * len ? RGB(255, 80, 70)
                                                                            : RGB(70, 50, 60));
    }
    gfx_present(c);
}

static void shooter_release(void)
{
    FREE(star);
    FREE(backdrop);
    FREE(scene);
    gfx_release();
}

const Theme uni_shooter = { 20, shooter_init, shooter_frame, shooter_release };
