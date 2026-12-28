#include "dna.h"

#include <stdio.h>
#include <string.h>

#include "noise.h"
#include "status.h"

#define KNOWN 4096                  /* bases remembered, more than the widest window shows */

Dna dna;
static uint8_t known[KNOWN];
static long    made;                /* the first base that has not been written yet */
static int     value[5];
static float   fuel_due, ion_due, spool_due;

/* ---- Writing and reading the readings ----------------------------------------------- */

/* 0 is nothing, 1 is 1 B/s, 255 is 10 GB/s, in even steps of about 9.5%. */
static double rate_of(int v)
{
    return v > 0 ? pow(10, (v - 1) * 10.0 / 254) : 0;
}

static int rate_to(double rate)
{
    return rate < 1 ? 0 : clampi((int)(log10(rate) * 25.4 + 1.5), 1, 255);
}

static void write_base(long n, const Stats *s, bool afresh)
{
    int at = (int)(n % GENE) - 3, k = at % 4;

    if (at < 0) {
        known[n % KNOWN] = (uint8_t)"\0\3\2"[at + 3];               /* ATG */
        return;
    }
    if (k == 0 || afresh) {
        const int now[5] = { clampi((int)(s->cpu * 100 + 0.5f), 0, 100), clampi((int)(s->mem * 100 + 0.5f), 0, 100),
                             rate_to(s->io), rate_to(s->rx), rate_to(s->tx) };
        value[at / 4] = now[at / 4];
    }
    known[n % KNOWN] = (uint8_t)(value[at / 4] >> (6 - 2 * k) & 3);
}

int dna_base(long n)
{
    return known[wrap((int)(n % KNOWN), KNOWN)];
}

int dna_number(long n, int *which, char *buf, size_t size)
{
    static const char *const name[] = { "CPU", "memory", "disk", "down", "up" };
    int at = (int)(n % GENE) - 3, len = at < 0 ? 3 : 4, v = 0;

    if ((at < 0 ? at != -3 : at % 4 != 0) || (double)(n + len) > dna.pos)
        return 0;
    *which = at < 0 ? START : at / 4;
    if (at < 0) {
        snprintf(buf, size, "start");
        return len;
    }
    for (int k = 0; k < 4; k++)
        v = 4 * v + dna_base(n + k);
    if (*which < 2) {
        snprintf(buf, size, "%s %d%%", name[*which], v);
    } else {
        char rate[24];
        format_rate(rate, sizeof rate, rate_of(v));
        snprintf(buf, size, "%s %s", name[*which], rate);
    }
    return len;
}

float dna_level(long n)
{
    /* The neighbours are partly in the pore as well, as in a real one. */
    static const float level[4] = { 0.92f, 0.62f, 0.34f, 0.06f };
    return 0.80f * level[dna_base(n)] + 0.10f * level[dna_base(n - 1)] + 0.10f * level[dna_base(n + 1)];
}

/* ---- Shape ----------------------------------------------------------------------------- */

float dna_x(long n)
{
    return dna.x + (float)((double)n + 0.5 - dna.pos) * APART;
}

float dna_strand(float x)
{
    float away = fmaxf(dna.x - x, 0), loose = 1 - expf(-away / 16);
    return dna.y + loose * (0.42f * dna.amp * sinf(away * 0.13f - dna.clock * 0.9f) + 0.22f * dna.amp * sinf(away * 0.057f + dna.clock * 0.37f));
}

Cut dna_cut(float x)
{
    float along = x - dna.x, far = clampf((along - dna.fork) / 30, 0, 1);
    float axis = dna.y + far * 0.22f * dna.amp * sinf(along * 0.06f + dna.clock * 0.55f);
    float at = (float)fmod(dna.pos + along / dna.step, 10.5 * 4096);
    float turn = 6.2831853f / TURN * at + dna.spin, other = turn + 2.55f;       /* two grooves, one wider */

    /* A right-handed helix, as in nature. */
    return (Cut){ axis - dna.amp * cosf(turn), sinf(turn), axis - dna.amp * cosf(other), sinf(other) };
}

long dna_fork(void)
{
    return (long)(dna.pos + dna.fork / dna.step);
}

int dna_freed(float x[MAX_FREED], float y[MAX_FREED])
{
    double at = dna.pos + dna.fork / dna.step;
    float  part = (float)(at - floor(at)), px = dna.x + dna.fork, py = dna.y + 0.25f * dna.amp, v = 0;
    int    n = 0;

    while (n < MAX_FREED && py < dna.h + 2 && px < dna.w + 2) {
        float go = (n ? 1 : part) * 3, turn = 0.62f + 1.1f * expf(-v / 13) + 0.38f * sinf(v * 0.11f - dna.clock * 0.7f);
        px += go * cosf(turn);
        py += go * sinf(turn);
        v += go;
        x[n] = px;
        y[n++] = py;
    }
    return n;
}

/* ---- Movement ---------------------------------------------------------------------------- */

static float to_and_fro(float t, float range)       /* at an even speed */
{
    t = fmodf(t, 2 * range);
    return t < range ? t : 2 * range - t;
}

static Mote *spare(Mote *m, int n)
{
    for (int i = 0; i < n; i++)
        if (!m[i].alive)
            return &m[i];
    return NULL;
}

static void place(void)
{
    float range = 0.10f * dna.w + 4, zone = 2 * (float)dna.trace;
    dna.x = 0.55f * dna.w + to_and_fro(dna.clock * 0.5f, range) - range / 2;
    dna.y = 0.48f * zone + to_and_fro(dna.clock * 0.23f, 0.08f * zone + 1) - 0.04f * zone;
}

void dna_init(float w, float h, const Stats *s)
{
    int rows = (int)(h / 2), graph = clampi(rows * 4 / 25, 2, 8);

    dna.w = w;
    dna.h = h;
    dna.label = rows >= 20 ? rows - 5 : rows - 2;                   /* the status line has room below */
    dna.letters = dna.label - 1;
    dna.trace = dna.letters - graph;
    if (rows < 13)                                                  /* no room for the graph */
        dna.trace = rows, dna.letters = dna.label = rows + 9;
    dna.step = (float)clampi((int)fminf(0.30f * w / TURN, 0.33f * 2 * (float)dna.trace / 3.24f), 2, 6);
    dna.amp = fminf(3.24f * dna.step, 0.36f * 2 * (float)dna.trace + 1);        /* as thick as it is in nature */
    dna.fork = 5 + 0.95f * dna.amp;
    memset(dna.fuel, 0, sizeof dna.fuel);
    memset(dna.ion, 0, sizeof dna.ion);
    memset(dna.spool, 0, sizeof dna.spool);
    if (!made) {
        dna.pos = 1000 * GENE + 0.5;
        dna.heat = s->heat;
        dna.crowd = s->full;
        for (made = (long)dna.pos - KNOWN / 2; made < (long)dna.pos; made++)
            write_base(made, s, true);
    }
    place();
}

void dna_release(void)
{
    memset(&dna, 0, sizeof dna);
    made = 0;
}

static void feed(const Stats *s, float dt)
{
    float in_x = dna.x + dna.fork + 0.5f * dna.amp, in_y = dna.y - 0.5f * dna.amp;

    for (int i = 0; i < MAX_FUEL; i++) {
        Mote *m = &dna.fuel[i];
        if (!m->alive)
            continue;
        float dx = in_x - m->x, dy = in_y - m->y, far = sqrtf(dx * dx + dy * dy) + 0.01f, pull = 9 + 5 * s->down;
        m->age += dt;
        m->x += (dx / far * pull + 4 * sinf(m->age * 2.3f + (float)i)) * dt;
        m->y += (dy / far * pull + 4 * cosf(m->age * 1.9f + (float)i * 2)) * dt;
        if (far < 2.5f || m->age > 40)
            m->alive = false, dna.spark = 1;
    }
    if (s->down > 0 && (fuel_due -= dt) <= 0) {
        fuel_due = lerpf(3.5f, 0.14f, sqrtf(s->down)) * rndf(0.6f, 1.4f);
        Mote *m = spare(dna.fuel, MAX_FUEL);
        if (m && rndi(3))
            *m = (Mote){ dna.w + 1, rndf(0, 0.9f) * dna.h, 0, 0, rndf(0, 6), 0, true };
        else if (m)
            *m = (Mote){ rndf(dna.x + dna.fork, dna.w), -1, 0, 0, rndf(0, 6), 0, true };
    }

    for (int i = 0; i < MAX_IONS; i++) {
        Mote *m = &dna.ion[i];
        if (!m->alive)
            continue;
        m->age += dt;
        m->x += m->vx * dt;
        m->y += (m->vy * clampf(m->age, 0, 1) + 1.5f * sinf(m->age * 1.7f + (float)i)) * dt;
        m->vx *= 1 - 0.12f * dt;
        m->alive = m->age < m->life && m->x > -2 && m->y > -2;
    }
    if (s->up > 0 && (ion_due -= dt) <= 0) {
        ion_due = lerpf(3, 0.13f, sqrtf(s->up)) * rndf(0.6f, 1.4f);
        Mote *m = spare(dna.ion, MAX_IONS);
        if (m)
            *m = (Mote){ dna.x + 4, dna.y, -rndf(7, 13), rndf(-6.5f, 3), 0, rndf(6, 12), true };
    }

    for (int i = 0; i < MAX_SPOOLS; i++) {
        Mote *m = &dna.spool[i];
        if (!m->alive)
            continue;
        m->age += dt;
        m->x += m->vx * dt;
        m->y += (m->vy + 0.8f * sinf(m->age * 0.9f + (float)i)) * dt;
        m->alive = m->y > -8 && m->age < 60;
    }
    if (s->disk > 0 && (spool_due -= dt) <= 0) {
        float life = lerpf(24, 9, s->disk) * rndf(0.8f, 1.2f), from = rndf(0.15f, 0.8f) * 2 * (float)dna.trace;
        spool_due = lerpf(9, 1.2f, s->disk) * rndf(0.7f, 1.3f);
        Mote *m = spare(dna.spool, MAX_SPOOLS);
        if (m)
            *m = (Mote){ -6, from, rndf(0.45f, 0.8f) * dna.x / life, -(from + 8) / life, 0, life, true };
    }
}

void dna_step(const Stats *s, float dt)
{
    if (dna.clock < 1.5f)                       /* the first readings take a moment to come in */
        for (made = (long)dna.pos - KNOWN / 2; made < (long)dna.pos; made++)
            write_base(made, s, true);

    while (dt > 0) {                            /* small steps, also at one frame per second */
        float d = dt < 0.1f ? dt : 0.1f;
        long  before = (long)dna.pos;
        dt -= 0.1f;
        dna.clock += d;
        dna.heat += (s->heat - dna.heat) * clampf(0.8f * d, 0, 1);
        dna.crowd += (s->full - dna.crowd) * clampf(0.5f * d, 0, 1);
        dna.speed = 1.13f + 4.2f * dna.heat;

        /* The motor pulls the strand on base by base, not evenly. */
        float part = (float)(dna.pos - floor(dna.pos));
        dna.pos += dna.speed * d * (1 + 0.55f * sinf(6.2831853f * part));
        dna.spin = fmodf(dna.spin + (0.45f + 2.2f * dna.heat) * d, 6.2831853f);
        dna.flash = (long)dna.pos != before ? 1 : clampf(dna.flash - 4 * d, 0, 1);
        dna.spark = clampf(dna.spark - 2.5f * d, 0, 1);
        place();
        while ((float)(made - (long)dna.pos) < (dna.w - dna.x) / dna.step + 3)
            write_base(made++, s, false);
        feed(s, d);
    }
}
