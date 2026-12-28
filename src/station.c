#include "station.h"

#include <string.h>

#include "noise.h"

Station station;
static float ship_due, pod_due, robot_due;
static int   planet_seed, next_id;

float station_ring(void)
{
    return (float)(station.bays * station.mw);
}

float station_x(float along)
{
    float ring = station_ring(), x = fmodf(along - station.camera, ring);
    if (x < 0)
        x += ring;
    return x > ring - (float)(2 * station.mw) ? x - ring : x;       /* just left of the screen */
}

float station_deck(int deck)
{
    return station.top + (float)(deck * (station.mh + 3));
}

float station_truss(void)
{
    return station.top + (float)station.mh;
}

float station_edge(int edge)
{
    return edge ? station.top + (float)(station.decks * station.mh + 3) : station.top - 1;
}

/* ---- The planet ---------------------------------------------------------------- */

float planet_land(float lon, float lat)
{
    return 0.52f * around(lon, lat, 14, planet_seed) + 0.30f * around(lon, lat, 34, planet_seed + 500)
           + 0.18f * around(lon, lat, 130, planet_seed + 900);
}

float planet_cloud(float lon, float lat)
{
    return 0.6f * around(lon, lat * 1.8f, 22, planet_seed + 1500) + 0.4f * around(lon, lat * 1.5f, 70, planet_seed + 1900);
}

/* ---- The station --------------------------------------------------------------- */

void station_init(int w, int h, const Stats *s)
{
    int cores = s->ncores > 0 ? s->ncores : 1;

    if (!planet_seed)
        planet_seed = 1 + rndi(100000);
    station.w = (float)w;
    station.h = (float)h;
    station.decks = h >= 20 ? 2 : 1;
    station.mh = clampi((int)((float)h * (station.decks == 2 ? 0.56f : 0.40f) - 2) / station.decks, 3, 10);
    station.mw = clampi((int)((float)station.mh * 2.7f), 10, 28);
    station.shared = 1 + (cores - 1) / 128;
    int modules = (cores + station.shared - 1) / station.shared;
    int least = w / station.mw + 3;             /* the ring is wider than the screen */
    station.bays = (modules + station.decks - 1) / station.decks;
    while (station.bays < least)
        station.bays += (modules + station.decks - 1) / station.decks;
    station.bays = clampi(station.bays, 1, MAX_BAYS);
    station.horizon = (float)h * 0.80f;

    memset(station.ship, 0, sizeof station.ship);
    memset(station.pod, 0, sizeof station.pod);
    memset(station.robot, 0, sizeof station.robot);
    for (int d = 0; d < station.decks; d++)
        for (int i = 0; i < station.bays; i++) {
            Module *m = &station.module[d][i];
            int n = (i * station.decks + d) % modules;
            m->core = n * station.shared;
            m->id = i * 2 + d;
            m->kind = (n * 5 + n / NKINDS * 3 + d) % NKINDS;
            m->load = 0;
            for (int k = 0; k < MAX_CREW; k++) {
                m->crew_x[k] = m->to_x[k] = rndf(0.15f, 0.85f);
                m->crew_wait[k] = rndf(0, 4);
            }
        }
}

static void run_modules(const Stats *s, float dt)
{
    for (int d = 0; d < station.decks; d++)
        for (int i = 0; i < station.bays; i++) {
            Module *m = &station.module[d][i];
            float sum = 0;
            int   n = 0;
            for (int k = m->core; k < m->core + station.shared && k < s->ncores; k++, n++)
                sum += s->core[k];
            m->load += ((n ? sum / (float)n : 0) - m->load) * clampf(2 * dt, 0, 1);
            for (int k = 0; k < MAX_CREW; k++) {
                float step = lerpf(0.05f, 0.42f, m->load) * dt;
                m->crew_x[k] += clampf(m->to_x[k] - m->crew_x[k], -step, step);
                if (fabsf(m->to_x[k] - m->crew_x[k]) < 0.001f && (m->crew_wait[k] -= dt) <= 0) {
                    m->crew_wait[k] = lerpf(6, 0.8f, m->load) * rndf(0.5f, 1.5f);
                    m->to_x[k] = rndf(0.10f, 0.90f);
                }
            }
        }
}

static void fly_ships(float level, float dt)
{
    float ring = station_ring();

    for (int i = 0; i < MAX_SHIPS; i++) {
        Ship *p = &station.ship[i];
        if (!p->alive)
            continue;
        float berth = p->side ? station_edge(1) + 1 : station_edge(0), away = p->side ? 1 : -1;
        if (p->state == COMING) {               /* y: distance from the berth, in rows */
            p->x -= (p->y * 1.6f + 0.3f) * dt;
            p->y -= clampf(p->y * 0.8f, 0.9f, 9) * dt;
            if (p->y <= 0) {
                p->y = 0;
                p->state = DOCKED;
                p->wait = rndf(4, 9);
            }
        } else if (p->state == DOCKED) {
            if ((p->wait -= dt) <= 0)
                p->state = LEAVING;
        } else {
            p->wait -= dt;
            p->y += clampf(-p->wait * 2.2f, 0.4f, 10) * dt;
            p->x += clampf(-p->wait * 5, 0, 26) * dt;
        }
        float x = station_x(p->x), y = berth + away * p->y;
        if ((p->state == LEAVING && (y < -6 || y > station.h + 4 || -p->wait > 9)) || x < -26 || p->x > 4 * ring)
            p->alive = false;
    }
    if (level <= 0 || (ship_due -= dt) > 0)
        return;
    ship_due = lerpf(16, 1.1f, sqrtf(level)) * rndf(0.7f, 1.3f);
    for (int i = 0; i < MAX_SHIPS; i++)
        if (!station.ship[i].alive) {
            int   side = rndi(4) == 0, bay = 1 + rndi((int)(station.w / (float)station.mw) + 1);
            float at = (floorf(station.camera / (float)station.mw) + (float)bay + 0.5f) * (float)station.mw;
            for (int k = 0; k < MAX_SHIPS; k++)         /* this berth is taken */
                if (station.ship[k].alive && station.ship[k].side == side && fabsf(station_x(station.ship[k].x) - station_x(at)) < 22)
                    return;
            float far = side ? 9 : 12;                  /* it slides to the left while it comes in */
            station.ship[i] = (Ship){ at + far * 2 + 1.5f, far, 0, rndi(NSHIPS), COMING, next_id++, side, true };
            return;
        }
}

static void fly_pods(float level, float dt)
{
    for (int i = 0; i < MAX_PODS; i++) {
        Pod *p = &station.pod[i];
        if (!p->alive)
            continue;
        p->age += dt;
        float push = p->kind == ROCKET ? 14 : p->kind == SATELLITE ? 3 : 5;
        p->vx += push * 0.9f * dt;
        p->vy += (p->kind == CAPSULE ? 1.6f : p->kind == ROCKET ? -3.2f : -0.7f) * dt;
        p->x += p->vx * dt;
        p->y += p->vy * dt;
        if (p->x > station.w + 8 || p->y < -5 || p->y > station.h + 3)
            p->alive = false;
    }
    if (level <= 0 || (pod_due -= dt) > 0)
        return;
    pod_due = lerpf(11, 0.5f, sqrtf(level)) * rndf(0.7f, 1.3f);
    for (int i = 0; i < MAX_PODS; i++)
        if (!station.pod[i].alive) {
            int  kind = rndi(NPODS);
            bool down = kind == CAPSULE;
            station.pod[i] = (Pod){ rndf(0.05f, 0.75f) * station.w, down ? station_edge(1) + 1 : station_edge(0) - 1, 1, down ? 1.2f : -1.2f, 0, kind, true };
            return;
        }
}

static void send_robots(float level, float dt)
{
    int wanted = level > 0 ? 1 + (int)(level * (MAX_ROBOTS - 1)) : 0, n = 0;

    for (int i = 0; i < MAX_ROBOTS; i++) {
        Robot *r = &station.robot[i];
        if (!r->alive)
            continue;
        n++;
        float x = station_x(r->x), step = lerpf(3, 11, level) * dt;
        if (r->work > 0) {
            r->work -= dt;
            if (r->work <= 0) {
                if (n > wanted)
                    r->alive = false;                   /* back inside */
                r->to = r->x + rndf(4, 22) * (rndi(3) ? 1 : -1);
            }
        } else {
            r->x += clampf(r->to - r->x, -step, step);
            if (fabsf(r->to - r->x) < 0.01f)
                r->work = rndf(1, 3.5f);
        }
        if (x < -6 || x > station.w + 12)
            r->alive = false;
    }
    if (n >= wanted || (robot_due -= dt) > 0)
        return;
    robot_due = rndf(0.2f, 0.8f);
    for (int i = 0; i < MAX_ROBOTS; i++)
        if (!station.robot[i].alive) {
            float x = station.camera + rndf(0.05f, 0.95f) * station.w;
            station.robot[i] = (Robot){ x, x, 1, rndi(2), next_id++, true };
            return;
        }
}

void station_step(const Stats *s, float dt)
{
    station.full = s->full;
    while (dt > 0) {                            /* small steps, also at one frame per second */
        float d = dt < 0.1f ? dt : 0.1f, ring = station_ring();
        dt -= 0.1f;
        station.clock += d;
        station.heat += (s->heat - station.heat) * clampf(d, 0, 1);
        station.camera += 1.7f * d;
        if (station.camera >= ring) {           /* once around; everything on it as well */
            station.camera -= ring;
            for (int i = 0; i < MAX_SHIPS; i++)
                station.ship[i].x -= ring;
            for (int i = 0; i < MAX_ROBOTS; i++)
                station.robot[i].x -= ring, station.robot[i].to -= ring;
        }
        station.spin += d / 420;
        station.spin -= floorf(station.spin);
        station.top = station.h * 0.13f + 0.5f + 1.4f * sinf(station.clock * 0.21f);
        run_modules(s, d);
        fly_ships(s->down, d);
        fly_pods(s->up, d);
        send_robots(s->disk, d);
    }
}
