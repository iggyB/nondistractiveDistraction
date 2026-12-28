#include "volcano.h"

#include <string.h>

#include "noise.h"

#define RIM 0.11f                   /* half the crater, as a share of the island */

Volcano volcano;
static float bomb_due, smoke_due, steam_due, bird_due, bolt_due;

/* ---- Shape ----------------------------------------------------------------------- */

float volcano_ground(float x)
{
    float u = fabsf(x) / volcano.half, h;

    if (u < RIM)
        h = 0.95f + 0.05f * u / RIM;
    else if (u < 1)
        h = 1 - powf((u - RIM) / (1 - RIM), 0.62f);
    else
        h = -0.4f * (u - 1);
    float rough = (noise1(x * 0.37f, 5) - 0.5f) * 0.045f + (noise1(x * 0.11f, 8) - 0.5f) * 0.07f;
    h += rough * clampf(h * 4, 0, 1);

    float far = (x - 0.80f * volcano.half) / (0.10f * volcano.half + 1);
    h = fmaxf(h, h + volcano.land * 0.09f * expf(-far * far));
    return h * volcano.tall;
}

static float half_at(float h)       /* how wide the island is at a height */
{
    return volcano.half * (RIM + (1 - RIM) * powf(clampf(1 - h, 0, 1), 1.613f));
}

void volcano_path(int k, float r, float *x, float *y)
{
    static const float side[STREAMS + 1] = { -0.72f, -0.40f, -0.10f, 0.18f, 0.48f, 0.82f };
    float sway = (noise1(r * 7, 20 + k) - 0.5f) * 0.16f * volcano.half * clampf(3 * r, 0, 1);
    *x = side[k] * half_at(1 - r) + sway;
    *y = fminf((0.97f - 0.97f * r) * volcano.tall, volcano_ground(*x));
}

float volcano_shore(void)
{
    return clampf(1 - volcano.sea / (0.97f * volcano.tall), 0, 1);
}

/* ---- Movement --------------------------------------------------------------------- */

static float to_and_fro(float t, float range)       /* at an even speed */
{
    t = fmodf(t, 2 * range);
    return t < range ? t : 2 * range - t;
}

void volcano_init(float w, float h)
{
    volcano.w = w;
    volcano.h = h;
    volcano.tall = clampf(h * 0.54f, 4, 200);
    volcano.half = clampf(volcano.tall * 1.42f, 6, w * 0.46f + 3);
    memset(volcano.bomb, 0, sizeof volcano.bomb);
    memset(volcano.puff, 0, sizeof volcano.puff);
    memset(volcano.bird, 0, sizeof volcano.bird);
    volcano.boat_x = -0.7f * w;
    volcano.dolphin = -8;
}

static void puff(int kind, float x, float y, float vx, float vy, float r, float life)
{
    for (int i = 0; i < MAX_PUFFS; i++)
        if (!volcano.puff[i].alive) {
            volcano.puff[i] = (Puff){ x, y, vx, vy, r, 0, life, kind, true };
            return;
        }
}

static void erupt(float dt)
{
    float heat = volcano.heat, power = clampf((heat - 0.12f) / 0.88f, 0, 1), scale = volcano.tall / 42;
    float beat = 0.55f + 0.45f * sinf(volcano.clock * 1.7f) * sinf(volcano.clock * 0.61f);

    for (int i = 0; i < MAX_BOMBS; i++) {
        Bomb *b = &volcano.bomb[i];
        if (!b->alive)
            continue;
        b->age += dt;
        b->vy -= 17 * scale * dt;
        b->x += b->vx * dt;
        b->y += b->vy * dt;
        if (b->y < fmaxf(volcano_ground(b->x), volcano.sea) && b->vy < 0)
            b->alive = false;
    }
    for (bomb_due -= dt; power > 0 && bomb_due <= 0; bomb_due += 1 / (2 + 170 * power * power * beat)) {
        for (int i = 0; i < MAX_BOMBS; i++)
            if (!volcano.bomb[i].alive) {
                float up = (10 + 29 * power * beat) * rndf(0.55f, 1.05f), out = rndf(-1, 1);
                volcano.bomb[i] = (Bomb){ out * 0.07f * volcano.half, 0.95f * volcano.tall, out * up * 0.36f * scale, up * scale, 0, true };
                break;
            }
    }
    if (power <= 0)
        bomb_due = 0;

    for (int i = 0; i < MAX_PUFFS; i++) {
        Puff *p = &volcano.puff[i];
        if (!p->alive)
            continue;
        p->age += dt;
        p->x += p->vx * dt;
        p->y += p->vy * dt;
        p->vx += (p->kind == SMOKE ? 1.1f : 0.4f) * scale * dt;         /* the wind */
        p->vy *= 1 - 0.16f * dt;
        p->alive = p->age < p->life;
    }
    if ((smoke_due -= dt) <= 0) {
        smoke_due = lerpf(1.5f, 0.24f, heat);
        puff(SMOKE, rndf(-0.06f, 0.06f) * volcano.half, 0.97f * volcano.tall, rndf(0, 1.4f) * scale,
             (2.0f + 7 * heat) * scale, (0.8f + 2.6f * heat) * scale, lerpf(7, 14, heat));
    }

    /* Where the lava meets the sea. */
    const Stream *flow = &volcano.stream[TO_SEA];
    float shore = volcano_shore(), x, y;
    if (flow->load > 0.02f && flow->len >= shore - 0.02f && (steam_due -= dt) <= 0) {
        steam_due = lerpf(0.9f, 0.22f, flow->load);
        volcano_path(TO_SEA, shore, &x, &y);
        puff(STEAM, x + rndf(-2, 2) * scale, volcano.sea, rndf(-0.4f, 1) * scale, rndf(3, 5) * scale, (0.8f + 1.4f * flow->load) * scale, rndf(3, 5.5f));
    }
    volcano.land = clampf(volcano.land + (flow->load * 0.012f - 0.003f) * dt, 0, 1);
    volcano.ash = clampf(volcano.ash + (heat > 0.5f ? 0.02f * heat : -0.006f - 0.03f * volcano.rain) * dt, 0, 1);
}

static void flow(const Stats *s, float dt)
{
    int cores = s->ncores > 0 ? s->ncores : 1;

    for (int k = 0; k <= STREAMS; k++) {
        Stream *p = &volcano.stream[k];
        float   load = 0;
        if (k == TO_SEA)
            load = s->disk;
        else {
            int from = k * cores / STREAMS, to = clampi((k + 1) * cores / STREAMS, from + 1, cores), n = 0;
            for (int i = from; i < to; i++, n++)
                load += s->core[i];
            load = n ? load / (float)n : s->cpu;
        }
        p->load += (load - p->load) * clampf(dt, 0, 1);
        float to = k == TO_SEA ? (p->load > 0.02f ? 1 : 0) : p->load < 0.04f ? 0 : 0.10f + 0.62f * p->load;
        p->len += clampf(to - p->len, -0.05f * dt, 0.13f * dt);
    }
}

static void fly(float level, float dt)
{
    for (int i = 0; i < MAX_BIRDS; i++) {
        Bird *b = &volcano.bird[i];
        if (!b->alive)
            continue;
        b->beat += dt;
        b->x += b->vx * dt;
        b->y += (b->vy + 1.2f * sinf(b->beat * 1.1f + (float)i)) * dt;
        b->vy *= 1 - 0.25f * dt;
        b->alive = fabsf(b->x) < 0.62f * volcano.w + 6;
    }
    if (level <= 0 || (bird_due -= dt) > 0)
        return;
    bird_due = lerpf(7, 0.35f, sqrtf(level)) * rndf(0.6f, 1.4f);
    for (int i = 0; i < MAX_BIRDS; i++)
        if (!volcano.bird[i].alive) {
            float from = rndf(0.35f, 0.85f) * (rndi(2) ? 1 : -1);
            volcano.bird[i] = (Bird){ from * volcano.half, volcano_ground(from * volcano.half) + 1, (from > 0 ? 1 : -1) * rndf(3, 5.5f), rndf(2.5f, 6), rndf(0, 3), true };
            return;
        }
}

void volcano_step(const Stats *s, float dt)
{
    volcano.day = clampf(0.5f + 1.9f * cosf((s->hour - 12.7f) / 24 * 6.2831853f), 0, 1);
    volcano.dusk = clampf(1 - fabsf(fabsf(s->hour - 12.7f) - 7) / 1.9f, 0, 1);
    while (dt > 0) {                            /* small steps, also at one frame per second */
        float d = dt < 0.1f ? dt : 0.1f, t;
        dt -= 0.1f;
        volcano.clock += d;
        t = volcano.clock;
        volcano.heat += (s->heat - volcano.heat) * clampf(0.6f * d, 0, 1);
        volcano.rain += (s->down - volcano.rain) * clampf(d, 0, 1);

        /* The view is from a boat: the island drifts by and back, and bobs. */
        volcano.cx = volcano.w / 2 + to_and_fro(t * 0.45f, 0.14f * volcano.w + 2) - 0.07f * volcano.w - 1;
        volcano.foot = volcano.h * 0.80f + to_and_fro(t * 0.24f, 0.05f * volcano.h + 1.5f) - 0.025f * volcano.h;
        volcano.sea = volcano.tall * lerpf(0.015f, 0.17f, s->full) + 0.35f * sinf(t * 0.5f);

        flow(s, d);
        erupt(d);
        fly(s->up, d);

        volcano.flash = clampf(volcano.flash - 3.5f * d, 0, 1);
        if (volcano.heat > 0.55f && (bolt_due -= d) <= 0) {
            bolt_due = lerpf(6, 1.6f, volcano.heat) * rndf(0.4f, 1.6f);
            volcano.flash = 1;
            volcano.bolt_x = rndf(0.08f, 0.55f) * volcano.w;
            volcano.bolt = rndi(1000);
        }
        volcano.boat_x += 0.9f * d;
        if (volcano.boat_x > 0.7f * volcano.w)
            volcano.boat_x = -0.7f * volcano.w;
        volcano.dolphin += d;
        if (volcano.dolphin > 2.2f) {
            volcano.dolphin = -rndf(6, 24);
            volcano.dolphin_x = rndf(-0.4f, 0.4f) * volcano.w;
        }
    }
}
