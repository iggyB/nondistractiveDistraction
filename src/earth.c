#include "earth.h"

#include <string.h>
#include <time.h>

#include "earthmap.h"
#include "noise.h"

#define TURN 6.2831853f

Earth earth;
static float   rocket_due, capsule_due, meteor_due, bolt_due;
static uint8_t lights[180][360];

/* ---- Vectors -------------------------------------------------------------------- */

float vec_dot(Vec a, Vec b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

static Vec blend(Vec a, float s, Vec b, float t)
{
    return (Vec){ a.x * s + b.x * t, a.y * s + b.y * t, a.z * s + b.z * t };
}

static Vec cross(Vec a, Vec b)
{
    return (Vec){ a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x };
}

static Vec unit(Vec a)
{
    float len = sqrtf(vec_dot(a, a));
    return len > 0 ? blend(a, 1 / len, a, 0) : (Vec){ 0, 0, 1 };
}

Vec earth_place(float lon, float lat)
{
    return (Vec){ sinf(lon) * cosf(lat), sinf(lat), cosf(lon) * cosf(lat) };
}

Vec earth_view(Vec p)
{
    return (Vec){ vec_dot(p, earth.right), vec_dot(p, earth.up), vec_dot(p, earth.out) };
}

bool earth_hides(Vec seen)
{
    return seen.z < 0 && seen.x * seen.x + seen.y * seen.y < 1;
}

/* A direction along the ground: turn = 0 is east, a quarter of a circle is north. */
static Vec heading(Vec at, float turn)
{
    Vec east = unit(cross((Vec){ 0, 1, 0 }, at)), north = cross(at, east);
    return blend(east, cosf(turn), north, sinf(turn));
}

/* ---- The surface ---------------------------------------------------------------- */

static float is_land(int x, int y)
{
    x = wrap(x, 360);
    y = clampi(y, 0, 179);
    return (float)(earth_map[y][x / 32] >> (x % 32) & 1);
}

/* How close to the middle of an oval region, 0..1. Degrees. */
static float region(float lon, float lat, float at_lon, float at_lat, float wide, float high)
{
    float u = (lon - at_lon) / wide, v = (lat - at_lat) / high;
    return clampf(1.5f * (1 - u * u - v * v), 0, 1);
}

Ground earth_ground(float lon, float lat)
{
    static const float desert[][4] = {
        { 8, 23, 30, 10 }, { 48, 24, 14, 10 }, { 60, 35, 12, 8 }, { 90, 42, 24, 6 }, { 71, 27, 6, 5 }, { 130, -25, 16, 8 },
        { 20, -24, 8, 8 }, { -110, 33, 10, 8 }, { -69, -42, 5, 10 }, { -70, -22, 4, 7 }, { 45, 6, 7, 6 },
    };
    static const float peaks[][4] = {
        { 87, 32, 14, 5 }, { 73, 38, 6, 5 }, { -72, -15, 4, 12 }, { -70, -34, 3, 12 }, { -77, 0, 3, 7 }, { -112, 44, 7, 8 },
        { -125, 55, 8, 8 }, { 10, 46, 5, 2 }, { 44, 42, 5, 2 }, { 38, 9, 4, 4 }, { 98, 50, 9, 4 }, { 170, -44, 3, 3 },
        { 138, -5, 5, 2 }, { 60, 60, 2, 7 },
    };
    float d_lon = (lon - floorf(lon + 0.5f)) * 360, d_lat = lat * 360, x = d_lon + 179.5f, y = 89.5f - d_lat;
    int   i = cell(x), j = cell(y);
    float u = x - (float)i, v = y - (float)j, wide = around(lon, lat, 24, 90);
    Ground g = { 0 };

    g.land = lerpf(lerpf(is_land(i, j), is_land(i + 1, j), u), lerpf(is_land(i, j + 1), is_land(i + 1, j + 1), u), v);
    bool  ashore = g.land > 0.25f;
    float grain = ashore ? around(lon, lat, 90, 40) : 0;
    for (int k = 0; ashore && k < (int)(sizeof desert / sizeof *desert); k++)
        g.dry = fmaxf(g.dry, region(d_lon, d_lat, desert[k][0], desert[k][1], desert[k][2], desert[k][3]));
    for (int k = 0; ashore && k < (int)(sizeof peaks / sizeof *peaks); k++)
        g.high = fmaxf(g.high, region(d_lon, d_lat, peaks[k][0], peaks[k][1], peaks[k][2], peaks[k][3]));
    g.dry = clampf(g.dry * (0.7f + 0.6f * grain), 0, 1);
    g.high = clampf(g.high * (0.4f + 1.1f * grain), 0, 1);

    float cold = fabsf(d_lat) + 9 * (wide - 0.5f);
    if (d_lat > 0)                              /* Greenland, the Arctic; the sea freezes later */
        g.ice = fmaxf(region(d_lon, d_lat, -41, 73, 19, 13), clampf((cold - (g.land > 0.5f ? 70 : 79)) / 6, 0, 1));
    else
        g.ice = clampf((cold - (g.land > 0.5f ? 60 : 68)) / 4, 0, 1);
    if (g.land > 0.5f)
        g.city = (float)lights[clampi((int)(y + 0.5f), 0, 179)][wrap((int)(x + 0.5f), 360)] / 255;
    return g;
}

/* Every city lights its square and, a little, the land around it. */
static void light_cities(void)
{
    memset(lights, 0, sizeof lights);
    for (int k = 0; k < (int)(sizeof earth_city / sizeof *earth_city); k++) {
        int size = earth_city[k].size, x = earth_city[k].lon + 180, y = 90 - earth_city[k].lat, reach = 1 + size / 2;
        for (int j = -reach; j <= reach; j++)
            for (int i = -reach; i <= reach; i++) {
                if (y + j < 0 || y + j > 179)
                    continue;
                uint8_t *p = &lights[y + j][wrap(x + i, 360)];
                float d = sqrtf((float)(i * i + j * j)), l = d < 1 ? 120 + 15 * (float)size
                    : hash(x + i, y + j) < 0.75f - 0.13f * d ? 60 + 90 * hash(x + i, y + j + 700) : 0;
                *p = (uint8_t)clampf(fmaxf((float)*p, l), 0, 255);
            }
    }
}

float earth_cloud(float lon, float lat)
{
    float t = earth.clock * 0.0006f, bend = 0.05f * around(lon, lat * 1.4f, 9, 300);
    float n = 0.55f * around(lon + t + bend, lat * 2.2f + bend, 16, 500) + 0.30f * around(lon + 1.4f * t, lat * 2 + bend, 42, 700)
              + 0.15f * around(lon + t, lat * 1.6f, 110, 800);
    float belt = 0.05f * cosf(lat * 6 * TURN);  /* wet at the equator and at 60 degrees */
    return clampf((n + belt - lerpf(0.60f, 0.50f, earth.heat)) * 5.5f, 0, 1);
}

float earth_aurora(float lon, float lat)
{
    float ring = fabsf(fabsf(lat) - 0.188f - 0.008f * sinf(lon * 5 * TURN + earth.clock * 0.6f)) / 0.016f;
    if (ring > 1)
        return 0;
    return (1 - ring) * (0.35f + 0.65f * around(lon - earth.clock * 0.004f, 0.1f, 50, 60)) * clampf(0.15f + 1.1f * earth.heat, 0, 1);
}

/* ---- Sun, moon and camera ------------------------------------------------------- */

static void look_up(float hour)
{
    time_t now = time(NULL);
    struct tm tm;
    localtime_r(&now, &tm);

    float utc = hour - (float)tm.tm_gmtoff / 3600, year = ((float)tm.tm_yday - 79.5f) / 365.25f * TURN;
    float tilt = 23.44f / 360 * TURN, noon = (12 - utc) / 24 * TURN;
    float month = (float)fmod(difftime(now, 947182440) / 86400 / 29.530588853, 1) * TURN;     /* 0 = new moon */
    earth.sun = earth_place(noon, tilt * sinf(year));
    earth.moon = earth_place(noon + month, tilt * sinf(year + month));
}

static float to_and_fro(float t, float range)
{
    t = fmodf(t, 2 * range);
    return t < range ? t : 2 * range - t;
}

static void move_camera(void)
{
    float t = earth.clock;

    earth.lat = 0.30f * sinf(t * 0.031f) + 0.12f;
    earth.out = earth_place(earth.lon, earth.lat);
    earth.right = unit(cross((Vec){ 0, 1, 0 }, earth.out));
    earth.up = cross(earth.out, earth.right);
    earth.r = clampf(fminf(earth.h * 0.35f, earth.w * 0.30f), 3, 400) * (1 + 0.06f * sinf(t * 0.07f));
    earth.cx = earth.w / 2 + to_and_fro(t * 0.52f, 0.12f * earth.w + 2) - 0.06f * earth.w - 1;
    earth.cy = earth.h / 2 + to_and_fro(t * 0.31f, 0.08f * earth.h + 2) - 0.04f * earth.h - 1;
}

void earth_init(float w, float h, const Stats *s)
{
    int cores = s->ncores > 0 ? s->ncores : 1;

    if (earth.clock <= 0) {                     /* start above the computer's own time zone */
        time_t now = time(NULL);
        struct tm tm;
        localtime_r(&now, &tm);
        earth.lon = (float)tm.tm_gmtoff / 86400 * TURN;
        light_cities();
    }
    earth.w = w;
    earth.h = h;
    earth.shared = 1 + (cores - 1) / MAX_SATS;
    int sats = (cores + earth.shared - 1) / earth.shared;
    for (int i = 0; i < sats && sats != earth.sats; i++)
        earth.sat[i] = (Sat){ 1.12f + 0.24f * hash(i, 1), (0.25f + 1.2f * hash(i, 2)) * (i % 5 == 4 ? -1 : 1),
                              (float)i * 2.39996f, TURN * hash(i, 4), 0 };
    earth.sats = sats;
    look_up(s->hour);
    move_camera();
}

/* ---- Everything that flies ------------------------------------------------------- */

Vec sat_at(const Sat *s, float back)
{
    float a = s->at - back, u = cosf(a), v = sinf(a);
    float x = u * cosf(s->node) - v * cosf(s->lean) * sinf(s->node), z = u * sinf(s->node) + v * cosf(s->lean) * cosf(s->node);
    return (Vec){ x * s->far, v * sinf(s->lean) * s->far, z * s->far };
}

static Vec arc(Vec from, Vec along, float angle, float far)
{
    return blend(from, cosf(angle) * far, along, sinf(angle) * far);
}

Vec rocket_at(const Rocket *r, float age)
{
    float t = clampf(age, 0, ROCKET_LIFE), up = clampf(t / 10, 0, 1);
    Vec   p = arc(r->from, r->along, 0.0095f * t * t, 1 + 0.38f * smooth(up));
    if (!r->to_moon || t < 6)
        return p;
    float u = smooth(clampf((t - 6) / (ROCKET_LIFE - 6), 0, 1));
    return blend(p, 1 - u, earth.moon, u * MOON_FAR);
}

Vec capsule_at(const Capsule *c, float age)
{
    float left = clampf(CAPSULE_LIFE - age, 0, CAPSULE_LIFE);
    float far = left < 2.5f ? 0.012f * left : 0.03f + 0.42f * smooth((left - 2.5f) / 7.5f);
    return arc(c->from, c->along, left < 2.5f ? 0 : -0.016f * (left - 2.5f) * (left - 2.5f), 1 + far);
}

Vec ring_at(int i)
{
    float far = 1.44f + 0.05f * (float)(i % 4) + 0.02f * hash(i, 5), a = TURN * hash(i, 6) + earth.clock * 0.05f / far;
    return (Vec){ sinf(a) * far, 0.02f * (hash(i, 7) - 0.5f), cosf(a) * far };
}

bool ring_has(int i)
{
    return ((float)(i * 97 % RING) + 0.5f) / RING < earth.full;
}

/* Somewhere on the side that faces the camera; near = 1: anywhere, 0: only the middle. */
static Vec somewhere(float near)
{
    float a = rndf(0, TURN), d = sqrtf(rndf(0, 1)) * near;
    Vec   side = blend(earth.right, d * cosf(a), earth.up, d * sinf(a));
    return blend(side, 1, earth.out, sqrtf(1 - d * d));
}

static void launch(float level, float dt)
{
    static const struct { const char *name; float lon, lat; } port[] = {
        { "Cape Canaveral", -80.6f, 28.5f }, { "Vandenberg", -120.6f, 34.7f }, { "Boca Chica", -97.2f, 26.0f },
        { "Kourou", -52.8f, 5.2f }, { "Baikonur", 63.3f, 46.0f }, { "Plesetsk", 40.6f, 62.9f }, { "Vostochny", 128.3f, 51.9f },
        { "Jiuquan", 100.3f, 41.0f }, { "Wenchang", 111.0f, 19.6f }, { "Xichang", 102.0f, 28.2f }, { "Sriharikota", 80.2f, 13.7f },
        { "Tanegashima", 131.0f, 30.4f }, { "Mahia", 177.9f, -39.3f }, { "Kodiak", -152.3f, 57.4f }, { "Alcantara", -44.4f, -2.3f },
        { "Andoya", 16.0f, 69.3f }, { "Woomera", 136.8f, -31.0f }, { "Naro", 127.5f, 34.4f },
    };
    for (int i = 0; i < MAX_ROCKETS; i++) {
        Rocket *r = &earth.rocket[i];
        r->age += dt;
        r->alive = r->alive && r->age < ROCKET_LIFE;
    }
    if (level <= 0 || (rocket_due -= dt) > 0)
        return;
    rocket_due = lerpf(14, 1.0f, sqrtf(level)) * rndf(0.7f, 1.3f);
    for (int tries = 0; tries < 30; tries++) {
        int k = rndi(sizeof port / sizeof *port), slot = 0;
        Vec from = earth_place(port[k].lon / 360 * TURN, port[k].lat / 360 * TURN), seen = earth_view(from);
        if (seen.z < 0.2f || seen.x > 0.75f)
            continue;                           /* it flies east: out of sight soon */
        while (slot < MAX_ROCKETS && earth.rocket[slot].alive)
            slot++;
        if (slot < MAX_ROCKETS)
            earth.rocket[slot] = (Rocket){ from, heading(from, rndf(-0.6f, 0.6f)), 0, rndi(4) == 0, true, port[k].name };
        return;
    }
}

static void come_home(float level, float dt)
{
    for (int i = 0; i < MAX_CAPSULES; i++) {
        Capsule *c = &earth.capsule[i];
        c->age += dt;
        c->alive = c->alive && c->age < CAPSULE_LIFE + 1.5f;
    }
    if (level <= 0 || (capsule_due -= dt) > 0)
        return;
    capsule_due = lerpf(12, 0.9f, sqrtf(level)) * rndf(0.7f, 1.3f);
    for (int i = 0; i < MAX_CAPSULES; i++)
        if (!earth.capsule[i].alive) {
            Vec at = somewhere(0.7f);
            earth.capsule[i] = (Capsule){ at, heading(at, rndf(-0.7f, 0.7f)), 0, true };
            return;
        }
}

static void burn_up(float level, float dt)
{
    for (int i = 0; i < MAX_METEORS; i++) {
        Meteor *m = &earth.meteor[i];
        m->age += dt;
        m->alive = m->alive && m->age < 1;
    }
    for (int i = 0; i < MAX_BOLTS; i++)
        earth.bolt[i].age += dt;
    if (level > 0 && (meteor_due -= dt) <= 0) {
        meteor_due = lerpf(4, 0.12f, sqrtf(level)) * rndf(0.6f, 1.4f);
        for (int i = 0; i < MAX_METEORS; i++)
            if (!earth.meteor[i].alive) {
                Vec at = somewhere(1);
                for (int tries = 0; tries < 12 && vec_dot(at, earth.sun) > -0.05f; tries++)
                    at = somewhere(1);          /* at night, if there is any in sight */
                earth.meteor[i] = (Meteor){ blend(at, 1.05f, at, 0), heading(at, rndf(0, TURN)), 0, true };
                break;
            }
    }
    if ((bolt_due -= dt) <= 0) {                /* thunderstorms, seen on the night side */
        bolt_due = lerpf(3, 0.10f, earth.heat) * rndf(0.4f, 1.6f);
        Vec at = somewhere(0.95f);
        if (vec_dot(at, earth.sun) < 0 && fabsf(at.y) < 0.75f && earth_cloud(atan2f(at.x, at.z) / TURN, asinf(at.y) / TURN) > 0.35f) {
            int oldest = 0;
            for (int i = 1; i < MAX_BOLTS; i++)
                oldest = earth.bolt[i].age > earth.bolt[oldest].age ? i : oldest;
            earth.bolt[oldest] = (Bolt){ at, 0 };
        }
    }
}

void earth_step(const Stats *s, float dt)
{
    earth.full = s->full;
    look_up(s->hour);
    while (dt > 0) {                            /* small steps, also at one frame per second */
        float d = dt < 0.1f ? dt : 0.1f;
        dt -= 0.1f;
        earth.clock += d;
        earth.heat += (s->heat - earth.heat) * clampf(d, 0, 1);
        earth.lon -= d / 165 * TURN;            /* so that the ground moves to the east */
        if (earth.lon < -TURN / 2)
            earth.lon += TURN;
        move_camera();
        for (int i = 0; i < earth.sats; i++) {
            Sat  *p = &earth.sat[i];
            float sum = 0;
            int   n = 0;
            for (int k = i * earth.shared; k < (i + 1) * earth.shared && k < s->ncores; k++, n++)
                sum += s->core[k];
            p->load += ((n ? sum / (float)n : 0) - p->load) * clampf(2 * d, 0, 1);
            p->at = fmodf(p->at + d * lerpf(0.09f, 0.60f, p->load), TURN);
        }
        launch(s->up, d);
        come_home(s->down, d);
        burn_up(s->disk, d);
    }
}
