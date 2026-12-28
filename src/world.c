#include "world.h"

#include <stdio.h>
#include <string.h>

#include "noise.h"

#define TURN 1.1f               /* how fast the planet turns, in cells per second */
#define DAY 150.0f              /* seconds */
#define SLOWEST 45.0f           /* minutes for a whole history: idle ... */
#define FASTEST 4.0f            /* ... and at full load */
#define FALL_TIME 80.0f         /* seconds from the end of one people to the next */

World world;
static float build_due, trade_due, explore_due;

/* ---- Places -------------------------------------------------------------- */

int world_place(int x)
{
    return wrap(x + cell(world.pan), RING);
}

const Plot *world_plot(float x)
{
    return &world.plot[world_place(cell(x)) / PLOT];
}

static float arc(float x)               /* the planet is round */
{
    float off = (x - (float)world.w / 2) / ((float)world.w / 2 + 1);
    return (float)world.h * (0.70f + 0.13f * off * off) + 0.7f * sinf(world.clock * 0.21f);
}

float world_sea(float x)
{
    return arc(x) - world.flood;
}

float world_ground(float x)
{
    float at = fmodf(x + world.pan + 4 * RING, RING) / PLOT;
    int   i = clampi((int)at, 0, NPLOTS - 1);
    float u = at - (float)i, high = world.plot[i].high;

    if (u < 0.2f)
        high = lerpf((world.plot[wrap(i - 1, NPLOTS)].high + high) / 2, high, smooth(u / 0.2f));
    else if (u > 0.8f)
        high = lerpf(high, (world.plot[wrap(i + 1, NPLOTS)].high + high) / 2, smooth((u - 0.8f) / 0.2f));
    return arc(x) - high;
}

float world_middle(int plot, int again)
{
    float x = (float)plot * PLOT + PLOT / 2.0f - world.pan;
    if (x < -PLOT)
        x += RING;
    x += (float)again * RING;
    return x < (float)world.w + PLOT ? x : -1000;
}

float world_light(void)
{
    if (world.day < 0.6f)
        return clampf(0.25f + 2.2f * sinf(world.day / 0.6f * 3.14159f), 0, 1);
    return clampf(0.25f - 2 * sinf((world.day - 0.6f) / 0.4f * 3.14159f), 0, 1);
}

/* ---- Peoples ------------------------------------------------------------- */

static void new_people(void)
{
    static const char *const part[] = { "ka", "to", "ri", "mu", "ze", "sha", "lo", "ven", "or", "ta",
                                        "ni", "bel", "ha", "yu", "dra", "qui", "em", "fa", "so", "il" };
    static const char *const end[] = { "", "n", "ri", "s", "th", "ni" };

    world.name[0] = 0;
    for (int n = 2 + rndi(2); n > 0; n--)
        strcat(world.name, part[rndi(sizeof part / sizeof *part)]);
    strcat(world.name, end[rndi(sizeof end / sizeof *end)]);
    for (char *p = world.name; *p; p++)
        *p = (char)(*p - 'a' + 'A');
    world.seed = rndi(10000);
    world.fall = -1;
}

static void bury(int era)
{
    memmove(world.past + 1, world.past, (MAX_PAST - 1) * sizeof *world.past);
    world.past[0] = (Past){ era, rndi(10000) };
    world.npast = world.npast < MAX_PAST ? world.npast + 1 : MAX_PAST;
}

static void make_land(void)
{
    for (int i = 0; i < NPLOTS;) {              /* coasts and seas take turns */
        for (int n = 3 + rndi(6); n > 0 && i < NPLOTS; n--)
            world.plot[i++] = (Plot){ .high = rndf(0.6f, 2.6f) };
        for (int n = 2 + rndi(3); n > 0 && i < NPLOTS; n--)
            world.plot[i++] = (Plot){ .high = rndf(-2.6f, -1.6f), .sea = true };
    }
}

static int wanted_towns(void)
{
    int land = 0;
    for (int i = 0; i < NPLOTS; i++)
        land += !world.plot[i].sea;
    if (world.era == WILD || world.fall >= 0)
        return 0;
    float share = clampf(0.25f + 0.12f * (float)world.era, 0, 1) * (0.25f + 0.75f * world.crowd);
    return clampi((int)((float)land * share + 0.5f), 1, land);
}

/* A plot to work on: anywhere, but rather where it can be seen. Returns NULL if none
 * was found. */
static Plot *find_plot(bool empty)
{
    Plot *found = NULL;
    for (int tries = 0; tries < 60; tries++) {
        int   i = rndi(NPLOTS);
        Plot *p = &world.plot[i];
        bool  fits = empty ? p->era == 0 : p->era > 0 && p->era < world.era && p->ruin <= 0 && p->done >= 1;
        if (p->sea || !fits)
            continue;
        found = p;
        float x = world_middle(i, 0);
        if (x > 8 && x < (float)world.w - 8)
            break;
    }
    return found;
}

static void build(const Stats *s, float dt)
{
    int towns = 0, sites = 0;

    for (int i = 0; i < NPLOTS; i++) {
        Plot *p = &world.plot[i];
        if (p->era == 0)
            continue;
        if (p->ruin > 0) {
            p->ruin += dt / 45;
            if (p->ruin >= 1)
                p->era = 0;
            continue;
        }
        towns++;
        if (p->done < 1) {
            sites++;
            p->done += dt * lerpf(0.035f, 0.30f, s->disk);
        }
    }

    int wanted = wanted_towns();
    build_due -= dt;
    if (world.fall < 0 && build_due <= 0) {
        build_due = lerpf(6, 0.8f, s->disk);
        Plot *p = NULL;
        if (towns > wanted + 1) {               /* fewer people: one is given up */
            p = &world.plot[rndi(NPLOTS)];
            if (p->era > 0 && p->ruin <= 0)
                p->ruin = 0.01f;
        } else if (sites < 1 + (int)(s->disk * 6)) {
            p = find_plot(towns < wanted);
            if (p)
                *p = (Plot){ .high = p->high, .era = world.era, .id = rndi(10000) };
        }
    }
}

void world_init(int w, int h, const Stats *s)
{
    world.w = w;
    world.h = h;
    if (world.seed == 0) {                      /* otherwise history simply goes on */
        make_land();
        new_people();
        world.seed++;
        world.pan = rndf(0, RING);
        world.day = rndf(0.05f, 0.5f);
        world.crowd = s->full;
        world.progress = rndf(0.9f, 4.5f);
        world.era = (int)world.progress;
        for (int n = rndi(3); n >= 0; n--)
            bury(1 + rndi(NERAS - 1));
        for (int n = wanted_towns(); n > 0; n--) {
            Plot *p = find_plot(true);
            if (p)
                *p = (Plot){ .high = p->high, .era = world.era, .id = rndi(10000), .done = 1 };
        }
    }
    for (int i = 0; i < MAX_WALKERS; i++)
        world.walker[i] = (Walker){ rndf(0, (float)w), rndf(0.8f, 2) * (rndi(2) ? 1 : -1), rndi(1000) };
    for (int i = 0; i < MAX_TRADERS; i++)
        world.trader[i].alive = false;
    for (int i = 0; i < MAX_EXPLORERS; i++)
        world.explorer[i].alive = false;
}

/* ---- The end, and what comes after --------------------------------------- */

static void ruin_all(float from)
{
    for (int i = 0; i < NPLOTS; i++)
        if (world.plot[i].era > 0 && world.plot[i].ruin <= 0)
            world.plot[i].ruin = from * rndf(0.5f, 1);
}

static void explore(float x, float y)
{
    static const struct { float vx, vy; } way[NERAS] = {
        { 6, -1.6f }, { 6, -1.6f }, { 6, -1.6f }, { 1.5f, -1.2f }, { 2, -1.3f }, { 7, -1.0f }, { 16, -2.6f }, { 0.6f, -4 },
    };
    for (int i = 0; i < MAX_EXPLORERS; i++) {
        if (world.explorer[i].alive)
            continue;
        float side = rndi(2) ? 1 : -1, pace = rndf(0.8f, 1.2f);
        world.explorer[i] = (Explorer){ x, y, way[world.era].vx * side * pace, way[world.era].vy * pace,
                                        world.era, rndi(1000), true };
        return;
    }
}

static void decline(float dt)
{
    float t = world.fall += dt;

    world.flash = clampf(world.flash - dt * 0.8f, 0, 1);
    switch (world.ending) {
    case METEOR:
        if (t >= 4 && t - dt < 4) {
            world.flash = 1;
            ruin_all(0.45f);
        }
        break;
    case DEPARTURE:
        if (t < 22 && rndf(0, 1) < 1.6f * dt) {
            float x = rndf(0, (float)world.w);
            explore(x, world_ground(x) - 1);
        }
        if (t >= 22)
            ruin_all(0.05f);
        break;
    case FLOOD:
        world.flood = 5.5f * smooth(clampf(t < 35 ? t / 12 : (50 - t) / 15, 0, 1));
        if (t >= 10)
            ruin_all(0.3f);
        break;
    case WINTER:
        world.frost = smooth(clampf(t < 45 ? t / 14 : (65 - t) / 20, 0, 1));
        if (t >= 16)
            ruin_all(0.1f);
        break;
    }
    if (t > FALL_TIME) {
        bury(world.era);
        world.flood = world.frost = world.flash = 0;
        world.progress = 0;
        world.era = WILD;
        new_people();
    }
}

/* ---- Every frame --------------------------------------------------------- */

static void travel(const Stats *s, float dt)
{
    trade_due -= dt;
    if (s->down > 0 && trade_due <= 0) {
        for (int i = 0; i < MAX_TRADERS; i++)
            if (!world.trader[i].alive) {
                world.trader[i] = (Trader){ -14, rndf(5, 7) * (1 + s->down), rndi(1000), true };
                break;
            }
        trade_due = lerpf(16, 1.4f, sqrtf(s->down)) * rndf(0.6f, 1.4f);
    }
    for (int i = 0; i < MAX_TRADERS; i++) {
        Trader *t = &world.trader[i];
        t->x += t->speed * dt;
        t->alive = t->alive && t->x < (float)world.w + 14;
    }

    explore_due -= dt;
    if (s->up > 0 && explore_due <= 0 && world.fall < 0) {
        float x = rndf(0.1f, 0.9f) * (float)world.w, sea = world_sea(x), ground = world_ground(x);
        explore(x, (ground < sea ? ground : sea) - 1);
        explore_due = lerpf(12, 0.7f, sqrtf(s->up)) * rndf(0.6f, 1.4f);
    }
    for (int i = 0; i < MAX_EXPLORERS; i++) {
        Explorer *e = &world.explorer[i];
        if (!e->alive)
            continue;
        if (e->era == FUTURE)
            e->vy -= 3 * dt;                    /* rockets gather speed */
        e->x += e->vx * dt;
        e->y += e->vy * dt;
        e->alive = e->y > -8 && e->x > -12 && e->x < (float)world.w + 12;
    }

    world.nwalkers = world.era == WILD || world.fall >= 0 ? 0 : clampi((int)(world.crowd * MAX_WALKERS), 2, MAX_WALKERS);
    for (int i = 0; i < MAX_WALKERS; i++) {
        Walker *k = &world.walker[i];
        if (rndf(0, 1) < 0.08f * dt)
            k->speed = -k->speed;
        k->x += (k->speed - TURN) * dt;
        if (k->x < -2)
            k->x = (float)world.w + 1;
        if (k->x > (float)world.w + 2)
            k->x = -1;
    }
}

void world_step(const Stats *s, float dt)
{
    world.clock += dt;
    world.pan = fmodf(world.pan + TURN * dt, RING);
    world.day = fmodf(world.day + dt / DAY, 1);
    world.crowd += (s->full - world.crowd) * clampf(0.3f * dt, 0, 1);

    if (world.fall < 0) {
        float minutes = SLOWEST * powf(FASTEST / SLOWEST, s->heat);
        world.progress += (float)NERAS * dt / 60 / minutes;
        if (world.progress >= NERAS) {
            world.progress = NERAS - 0.001f;
            world.ending = rndi(NENDINGS);
            world.fall = 0;
        }
        world.era = clampi((int)world.progress, 0, NERAS - 1);
    } else {
        decline(dt);
    }
    build(s, dt);
    travel(s, dt);
}

int world_caption(char *buf, size_t size)
{
    static const char *const age[NERAS] = { "", "THE FIRST FIRES", "THE FIRST VILLAGES", "THE AGE OF TEMPLES",
        "THE AGE OF CASTLES", "THE AGE OF STEAM", "THE MODERN AGE", "THE AGE OF STARS" };
    static const char *const end[NENDINGS] = { "A STAR FELL", "THEY LEFT FOR THE STARS", "THE GREAT FLOOD",
                                               "THE LONG WINTER" };
    static const float year[NERAS + 1] = { 0, 0, 800, 2300, 3400, 4300, 4500, 4700, 5200 };
    static const float people[NERAS + 1] = { 100, 300, 8e3f, 4e5f, 6e6f, 2e8f, 5e9f, 2e10f, 6e10f };

    if (world.fall >= 0)
        return snprintf(buf, size, " THE %s: %s ", world.name, end[world.ending]);
    if (world.era == WILD)
        return snprintf(buf, size, world.npast ? " NOBODY REMEMBERS WHO LIVED HERE " : " NOBODY LIVES HERE YET ");

    float part = world.progress - (float)world.era;
    double count = people[world.era] * powf(people[world.era + 1] / people[world.era], part) * (0.2f + 0.8f * world.crowd);
    const char *unit = count >= 1e9 ? "BN" : count >= 1e6 ? "M" : count >= 1e3 ? "K" : "";
    count /= count >= 1e9 ? 1e9 : count >= 1e6 ? 1e6 : count >= 1e3 ? 1e3 : 1;
    return snprintf(buf, size, " YEAR %d  THE %s  %s  %.*f%s PEOPLE ",
                    (int)lerpf(year[world.era], year[world.era + 1], part) + 1, world.name, age[world.era],
                    count < 9.95 && *unit ? 1 : 0, count, unit);
}
