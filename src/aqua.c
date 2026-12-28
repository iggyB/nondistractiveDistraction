#include "aqua.h"

#include <string.h>

#include "noise.h"

Aqua aqua;
static float food_due, bubble_due, crab_due, visitor_due;
static int   next_grain;

float aqua_floor(float x)
{
    float wx = x + aqua.pan, deep = clampf((float)aqua.h * 0.16f, 1, 9);
    float dune = 0.7f * noise1(wx / 17, 61) + 0.3f * noise1(wx / 5, 62);
    return (float)aqua.h - deep * (0.45f + 0.75f * dune);
}

void aqua_init(int w, int h, const Stats *s)
{
    float clock = aqua.clock, pan = aqua.pan;

    memset(&aqua, 0, sizeof aqua);
    aqua.w = w;
    aqua.h = h;
    aqua.clock = clock;
    aqua.pan = pan > 0 ? pan : rndf(100, 5000);
    visitor_due = 20;

    /* One fish per core, or per group of cores where the window or the shoal is full. */
    aqua.nfish = clampi(s->ncores, 1, clampi(w * h / 70, 1, MAX_FISH));
    for (int i = 0; i < aqua.nfish; i++) {
        Fish *f = &aqua.fish[i];
        *f = (Fish){ .x = rndf(0, (float)w), .y = rndf(1, (float)h * 0.8f), .way = rndi(2) ? 1 : -1,
                     .id = rndi(10000), .species = (i + rndi(2)) % NSPECIES, .stroke = rndf(0, 9),
                     .first_core = i * s->ncores / aqua.nfish };
        f->ncores = (i + 1) * s->ncores / aqua.nfish - f->first_core;
        f->goal = f->y;
    }
}

static void swim(Fish *f, const Stats *s, float dt)
{
    f->load = 0;
    for (int k = 0; k < f->ncores; k++)
        f->load += s->core[f->first_core + k] / (float)f->ncores;

    float want = lerpf(1.3f, 17, powf(f->load, 0.8f)) * (0.8f + 0.4f * (float)(f->id % 10) / 10);
    f->speed += (want - f->speed) * clampf(2 * dt, 0, 1);
    f->stroke = fmodf(f->stroke + (0.8f + f->speed * 0.35f) * dt, 1000);

    float deepest = aqua_floor(f->x) - 1.5f;
    if (rndf(0, 1) < 0.25f * dt)
        f->goal = rndf(1.5f, deepest > 2 ? deepest : 2);
    if (rndf(0, 1) < lerpf(0.02f, 0.10f, f->load) * dt)
        f->way = -f->way;

    /* Food nearby is worth a detour. */
    Flake *food = NULL;
    float  best = 16;
    for (int i = 0; i < MAX_FLAKES; i++) {
        Flake *k = &aqua.flake[i];
        float  far = fabsf(k->x - f->x) + 2 * fabsf(k->y - f->y);
        if (k->alive && far < best) {
            best = far;
            food = k;
        }
    }
    if (food) {
        f->goal = food->y;
        if (fabsf(food->x - f->x) > 3)
            f->way = food->x > f->x ? 1 : -1;
        if (fabsf(food->x - f->x) < 2.5f && fabsf(food->y - f->y) < 1.2f)
            food->alive = false;
    }

    f->x += (float)f->way * f->speed * dt;
    if (f->x < -MARGIN || f->x > (float)aqua.w + MARGIN) {
        f->x = clampf(f->x, -MARGIN, (float)aqua.w + MARGIN);
        f->way = f->x < 0 ? 1 : -1;
        f->goal = rndf(1.5f, (float)aqua.h * 0.8f);
    }
    float most = (0.8f + 0.35f * f->speed) * dt;
    f->y += clampf(f->goal - f->y, -most, most);
    f->y = clampf(f->y, 1, deepest > 1 ? deepest : 1);
}

static void feed(float level, float dt)
{
    food_due -= dt;
    if (level > 0 && food_due <= 0) {
        float x = rndf(0, (float)aqua.w);
        int   pinch = 2 + (int)(level * 5);
        for (int i = 0; i < MAX_FLAKES && pinch > 0; i++)
            if (!aqua.flake[i].alive) {
                aqua.flake[i] = (Flake){ x + rndf(-4, 4), rndf(0, 1), rndf(0, 6), 0, true };
                pinch--;
            }
        food_due = lerpf(7, 0.25f, sqrtf(level)) * rndf(0.6f, 1.4f);
    }
    for (int i = 0; i < MAX_FLAKES; i++) {
        Flake *k = &aqua.flake[i];
        if (!k->alive)
            continue;
        float floor = aqua_floor(k->x) - 0.5f;
        if (k->y < floor) {
            k->y += (1.2f + 0.2f * k->phase) * dt;
            k->x += 1.2f * sinf(aqua.clock * 1.5f + k->phase) * dt;
        } else {
            k->y = floor;
            k->x -= dt / 1.4f;                  /* lies on the floor, which moves */
            k->rest += dt;
        }
        k->alive = k->rest < 5;
    }
}

static void blow_bubbles(float level, float dt)
{
    bubble_due -= dt;
    if (level > 0 && bubble_due <= 0) {
        float x, y;
        if (rndi(2)) {
            const Fish *f = &aqua.fish[rndi(aqua.nfish)];
            x = f->x + (float)f->way * 4;
            y = f->y;
        } else {                                /* a vent in the floor */
            x = (float)(rndi(aqua.w / 31 + 2) * 31) - fmodf(aqua.pan, 31);
            y = aqua_floor(x);
        }
        for (int i = 0; i < MAX_BUBBLES; i++)
            if (!aqua.bubble[i].alive) {
                aqua.bubble[i] = (Bubble){ x, y, rndf(0, 1), rndf(0, 6), true };
                break;
            }
        bubble_due = lerpf(4, 0.07f, sqrtf(level)) * rndf(0.4f, 1.6f);
    }
    for (int i = 0; i < MAX_BUBBLES; i++) {
        Bubble *b = &aqua.bubble[i];
        b->y -= (3 + 3 * b->size) * dt;
        b->x += 1.6f * sinf(aqua.clock * 3 + b->phase) * dt;
        b->alive = b->alive && b->y > 0.5f;
    }
}

static void walk_crabs(float level, float dt)
{
    crab_due -= dt;
    if (level > 0 && crab_due <= 0) {
        for (int i = 0; i < MAX_CRABS; i++) {
            if (aqua.crab[i].alive)
                continue;
            int way = rndi(2) ? 1 : -1;
            aqua.crab[i] = (Crab){ way > 0 ? -8 : (float)aqua.w + 8, rndf(3, 5) * (1 + level),
                                   rndf(1, 4), way, rndi(1000), false, true };
            break;
        }
        crab_due = lerpf(24, 2.5f, sqrtf(level)) * rndf(0.6f, 1.4f);
    }
    for (int i = 0; i < MAX_CRABS; i++) {
        Crab *k = &aqua.crab[i];
        if (!k->alive)
            continue;
        k->busy -= dt;
        if (k->busy <= 0) {
            k->digging = !k->digging;
            k->busy = k->digging ? rndf(1, 3) : rndf(1, 4);
        }
        k->x += k->digging ? -dt / 1.4f : (float)k->way * k->speed * dt;
        k->alive = k->x > -10 && k->x < (float)aqua.w + 10;
        for (int n = k->digging ? 1 + rndi(2) : 0; n > 0; n--) {
            float x = k->x + rndf(-2, 2);
            aqua.grain[next_grain] = (Grain){ x, aqua_floor(x), rndf(-7, 7), rndf(-9, -3), rndf(0.5f, 1.2f) };
            next_grain = (next_grain + 1) % MAX_GRAINS;
        }
    }
    for (int i = 0; i < MAX_GRAINS; i++) {
        Grain *g = &aqua.grain[i];
        g->life -= dt;
        g->vx *= 1 - clampf(2 * dt, 0, 1);      /* water is thick */
        g->vy += (4 - g->vy) * clampf(2.5f * dt, 0, 1);
        g->x += g->vx * dt;
        g->y += g->vy * dt;
    }
}

void aqua_step(const Stats *s, float dt)
{
    aqua.clock += dt;
    aqua.pan = fmodf(aqua.pan + dt / 1.4f, 100000);
    for (int i = 0; i < aqua.nfish; i++)
        swim(&aqua.fish[i], s, dt);
    feed(s->down, dt);
    blow_bubbles(s->up, dt);
    walk_crabs(s->disk, dt);

    if (aqua.visitor.alive) {                   /* something big passes behind */
        aqua.visitor.x += (float)aqua.visitor.way * 3.2f * dt;
        aqua.visitor.alive = aqua.visitor.x > -26 && aqua.visitor.x < (float)aqua.w + 26;
    } else if ((visitor_due -= dt) <= 0) {
        int way = rndi(2) ? 1 : -1;
        aqua.visitor.x = way > 0 ? -24 : (float)aqua.w + 24;
        aqua.visitor.y = rndf(0.15f, 0.55f) * (float)aqua.h;
        aqua.visitor.kind = rndi(NVISITORS);
        aqua.visitor.way = way;
        aqua.visitor.alive = true;
        visitor_due = rndf(30, 80);
    }
}
