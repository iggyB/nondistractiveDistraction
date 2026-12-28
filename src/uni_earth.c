/* Unicode Earth in space. See earth.h for what drives it. */
#include <string.h>

#include "earth.h"
#include "gfx.h"
#include "noise.h"

#define SPACE RGB(3, 4, 12)
#define TURN 6.2831853f

static Rgb *globe;                  /* the disc as it looked last */
static int  globe_r;                /* its radius in pixel heights */
static int  key[5];                 /* what it was drawn for */
static int  mid_x, mid_y;           /* its middle, in pixels */
static float radius;

static void uni_earth_init(int w, int h, const Stats *s)
{
    gfx_init(w, h);
    earth_init((float)w, 2 * (float)h, s);
    FREE(globe);
    globe_r = 0;
}

static int at_x(float x) { return mid_x + cell(x * 2 * radius + 0.5f); }
static int at_y(float y) { return mid_y - cell(y * radius + 0.5f); }

static void spot(Vec p, Rgb c)          /* a dot, unless the Earth is in front */
{
    Vec v = earth_view(p);
    if (!earth_hides(v))
        dot(at_x(v.x), 2 * mid_y - cell(v.y * 2 * radius), c);
}

static bool in_shadow(Vec p)
{
    float along = vec_dot(p, earth.sun);
    return along < 0 && vec_dot(p, p) - along * along < 1;
}

/* ---- The surface ------------------------------------------------------------------ */

static Rgb surface(Vec n, float edge)
{
    float lon = atan2f(n.x, n.z) / TURN, lat = asinf(clampf(n.y, -1, 1)) / TURN;
    float high = vec_dot(n, earth.sun), day = smooth(clampf((high + 0.10f) / 0.38f, 0, 1));
    float cloud = earth_cloud(lon, lat);
    Ground g = earth_ground(lon, lat);
    float shore = clampf((g.land - 0.30f) / 0.4f, 0, 1), warm = 1 - clampf((fabsf(lat) * 360 - 12) / 50, 0, 1);
    Rgb   sea = mix(RGB(8, 34, 92), RGB(24, 96, 152), clampf(2.4f * g.land + 0.25f * warm, 0, 1));
    Rgb   land = mix(RGB(96, 118, 70), RGB(40, 112, 44), warm);

    land = mix(land, RGB(214, 180, 116), g.dry);
    land = mix(land, g.high > 0.75f ? RGB(236, 236, 240) : RGB(130, 108, 84), clampf(g.high * 1.2f, 0, 1) * 0.8f);
    Rgb c = mix(mix(sea, land, shore), RGB(238, 246, 252), g.ice);
    Vec half = { earth.sun.x + earth.out.x, earth.sun.y + earth.out.y, earth.sun.z + earth.out.z };
    float len = sqrtf(vec_dot(half, half)) + 0.001f, shine = clampf(vec_dot(n, half) / len, 0, 1);
    c = add(c, RGB(255, 236, 196), powf(shine, 60) * 0.7f * (1 - shore) * (1 - g.ice));        /* sun on the water */
    c = mix(c, RGB(248, 250, 255), 0.9f * cloud);
    c = dim(c, 0.35f + 0.65f * clampf(high * 1.6f + 0.2f, 0, 1));

    Rgb night = dim(mix(c, RGB(34, 54, 120), 0.45f), 0.21f);
    if (g.city > 0)
        night = add(night, RGB(255, 196, 104), 1.25f * g.city * (1 - 0.75f * cloud));
    night = add(night, mix(RGB(60, 255, 150), RGB(170, 90, 255), clampf((fabsf(lat) - 0.188f) * 60, 0, 1)), earth_aurora(lon, lat) * 0.9f);
    c = mix(night, c, day);
    c = add(c, RGB(255, 120, 50), 0.22f * clampf(1 - fabsf(high - 0.05f) / 0.13f, 0, 1));         /* dawn and dusk */
    float air = (1 - edge) * (1 - edge) * (1 - edge);
    return mix(c, mix(RGB(16, 34, 90), RGB(130, 196, 255), day), air * 0.9f);
}

static void draw_globe(float hour)
{
    int now[5] = { cell(earth.lon * 2 * radius), cell(earth.lat * radius), cell(radius + 0.5f), (int)(earth.clock / 1.5f), (int)(hour * 5) };
    int r = now[2], w = 4 * r + 2;

    if (!globe || r != globe_r)
        globe = renew(globe, (size_t)(w * (2 * r + 1)), sizeof *globe);
    if (r != globe_r || memcmp(now, key, sizeof key) != 0)
        for (int y = -r; y <= r; y++)
            for (int x = -2 * r - 1; x <= 2 * r; x++) {
                float u = ((float)x + 0.5f) / (2 * radius), v = -(float)y / radius, z2 = 1 - u * u - v * v;
                if (z2 <= 0) {
                    globe[(y + r) * w + x + 2 * r + 1] = NO_COLOUR;
                    continue;
                }
                float z = sqrtf(z2);
                Vec   n = { earth.right.x * u + earth.up.x * v + earth.out.x * z, earth.right.y * u + earth.up.y * v + earth.out.y * z,
                            earth.right.z * u + earth.up.z * v + earth.out.z * z };
                globe[(y + r) * w + x + 2 * r + 1] = surface(n, z);
            }
    globe_r = r;
    memcpy(key, now, sizeof key);

    int out = clampi(r / 6, 2, 9);                  /* the air around it */
    for (int y = -r - out; y <= r + out; y++)
        for (int x = -2 * (r + out); x <= 2 * (r + out); x++) {
            float u = ((float)x + 0.5f) / (2 * radius), v = -(float)y / radius, d = sqrtf(u * u + v * v);
            float far = (d - 1) * radius / (float)out;
            if (far <= 0 || far >= 1)
                continue;
            float high = (u * vec_dot(earth.right, earth.sun) + v * vec_dot(earth.up, earth.sun)) / d;
            float back = clampf(-vec_dot(earth.out, earth.sun), 0, 1), day = clampf(high * 1.6f + 0.25f + 0.35f * back, 0, 1);
            Rgb   c = mix(RGB(16, 30, 80), mix(RGB(90, 170, 255), RGB(255, 170, 110), back * 0.5f), day);
            px_add(mid_x + x, mid_y + y, c, floorf((1 - far) * (1 - far) * (0.35f + 0.5f * day) * 12) / 12);
        }
    for (int y = 0; y < 2 * r + 1; y++)
        for (int x = 0; x < w; x++)
            if (globe[y * w + x] != NO_COLOUR)
                px(mid_x + x - 2 * r - 1, mid_y + y - r, globe[y * w + x]);
}

/* ---- Sun and moon ------------------------------------------------------------------ */

static void draw_sun(void)
{
    Vec v = earth_view(earth.sun);
    if (v.z > -0.05f)
        return;                                     /* behind the camera */
    int   x = at_x(v.x * 2.6f), y = at_y(v.y * 2.6f);
    float shows = clampf(-v.z * 5, 0, 1);

    glow(x, y, radius * 0.9f, RGB(255, 190, 110), 0.45f * shows);
    glow(x, y, radius * 0.30f, RGB(255, 236, 180), 1.4f * shows);
    for (int k = 1; k < (int)(radius * 1.6f); k++)  /* a streak of light */
        for (int side = -1; side <= 1; side += 2)
            px_add(x + side * k, y, RGB(255, 220, 160), 0.5f * shows * (1 - (float)k / (radius * 1.6f)));
}

static void draw_moon(bool in_front)
{
    Vec   v = earth_view(earth.moon), sun = earth_view(earth.sun);
    float r = MOON_SIZE * radius, mx = v.x * MOON_FAR, my = v.y * MOON_FAR;
    int   x0 = at_x(mx), y0 = at_y(my), ry = (int)r + 1;

    if ((v.z > 0) != in_front)
        return;
    for (int y = -ry; y <= ry; y++)
        for (int x = -2 * ry; x <= 2 * ry; x++) {
            float nx = (float)x / (2 * r), ny = -(float)y / r, z2 = 1 - nx * nx - ny * ny;
            if (z2 <= 0)
                continue;
            float nz = sqrtf(z2), lit = clampf(3 * (nx * sun.x + ny * sun.y + nz * sun.z) + 0.1f, 0, 1);
            float sea = noise2(nx * 2.2f + 9 - 2 * earth.lon, ny * 2.2f + 9, 40);
            float pits = noise2(nx * 7 + 30 - 7 * earth.lon, ny * 7, 50);
            Rgb   c = mix(RGB(232, 228, 216), RGB(134, 134, 142), clampf(sea * 2.4f - 0.9f, 0, 1));
            c = dim(c, pits > 0.72f ? 0.8f : 1);
            px(x0 + x, y0 + y, mix(RGB(20, 23, 34), c, floorf(lit * 10) / 10));
        }
}

/* ---- Everything that flies ----------------------------------------------------------- */

static void draw_sats(void)
{
    for (int i = 0; i < earth.sats; i++) {
        const Sat *s = &earth.sat[i];
        Vec p = sat_at(s, 0), v = earth_view(p);
        Rgb tone = s->load > 0.8f ? RGB(255, 130, 80) : s->load > 0.4f ? RGB(255, 220, 110) : RGB(150, 210, 255);
        for (int k = 2; k < 3 + (int)(26 * s->load); k++)
            spot(sat_at(s, 0.022f * (float)k), dim(tone, 0.8f - 0.026f * (float)k));
        if (earth_hides(v))
            continue;

        /* Talking to the ground right below. */
        Vec down = { p.x / s->far, p.y / s->far, p.z / s->far }, low = earth_view(down);
        if (s->load > 0.25f && low.z > 0.05f)
            for (int k = 0; k < 14; k++)
                if (fmodf((float)k / 3.5f - earth.clock * (2 + 4 * s->load), 1) > -0.45f)
                    dot(at_x(lerpf(v.x, low.x, (float)k / 14)), 2 * at_y(lerpf(v.y, low.y, (float)k / 14)), dim(tone, 0.75f));

        int   x = at_x(v.x), y = at_y(v.y);
        float light = in_shadow(p) ? 0.55f : 1;
        for (int k = 2; k < 4; k++)
            px(x - k, y, dim(RGB(80, 120, 230), light)), px(x + k, y, dim(RGB(80, 120, 230), light));
        px(x - 1, y, dim(RGB(236, 238, 246), light)), px(x, y, tone), px(x + 1, y, dim(RGB(236, 238, 246), light));
        if (s->load > 0.4f)
            glow(x, y, 2.5f, tone, 0.5f * s->load);
    }
}

static void draw_ring(void)
{
    for (int i = 0; i < RING; i++) {
        if (!ring_has(i))
            continue;
        Vec p = ring_at(i);
        spot(p, in_shadow(p) ? RGB(54, 62, 92) : i % 7 ? RGB(168, 182, 214) : RGB(255, 226, 160));
    }
}

static void draw_rockets(void)
{
    for (int i = 0; i < MAX_ROCKETS; i++) {
        const Rocket *r = &earth.rocket[i];
        if (!r->alive)
            continue;
        for (int k = 60; k > 0; k--) {
            float t = r->age - 0.07f * (float)k;
            if (t > 0 && t < ROCKET_BURNS)
                spot(rocket_at(r, t), mix(RGB(255, 214, 130), RGB(120, 120, 140), clampf((float)k / 34, 0, 1)));
        }
        Vec  v = earth_view(rocket_at(r, r->age));
        int  x = at_x(v.x), y = at_y(v.y);
        if (!earth_hides(v)) {
            if (r->age < ROCKET_BURNS)
                glow(x, y, r->age < 1.5f ? 4 : 3, RGB(255, 170, 70), 0.9f);
            px(x, y, RGB(255, 255, 255)), px(x + 1, y, r->to_moon ? RGB(255, 210, 90) : RGB(230, 90, 70));
        }
        v = earth_view(r->from);
        if (r->age < 5 && v.z > 0) {
            int col = at_x(v.x) / 2 - (int)strlen(r->name) / 2, row = at_y(v.y) / 2 + 1;
            text(col, row, r->name, mix(RGB(255, 244, 214), RGB(110, 120, 150), clampf(r->age - 4, 0, 1)));
        }
        if (r->to_moon && r->age > ROCKET_LIFE - 0.8f)
            glow(x, y, 3, RGB(255, 255, 255), 0.8f);        /* touchdown */
    }
}

static void draw_capsules(void)
{
    for (int i = 0; i < MAX_CAPSULES; i++) {
        const Capsule *c = &earth.capsule[i];
        if (!c->alive)
            continue;
        float left = CAPSULE_LIFE - c->age;
        Vec   p = capsule_at(c, c->age), v = earth_view(p);
        int   x = at_x(v.x), y = at_y(v.y);
        if (earth_hides(v))
            continue;
        if (left < 0) {                                     /* down: rings on the water */
            for (int k = 0; k < 16; k++) {
                float a = (float)k * TURN / 16, r = -left * 7;
                dot(x + cell(2 * r * cosf(a)), 2 * y + cell(r * sinf(a)), mix(RGB(255, 255, 255), RGB(90, 150, 210), -left / 1.5f));
            }
            continue;
        }
        if (left < 2.5f) {                                  /* the parachute */
            for (int k = -3; k <= 3; k++)
                px(x + k, y - 3 + (abs(k) == 3), k % 2 ? RGB(255, 120, 60) : RGB(250, 250, 250));
            dot(x - 1, 2 * y - 2, RGB(220, 220, 220)), dot(x + 1, 2 * y - 2, RGB(220, 220, 220));
            px(x, y, RGB(220, 220, 226)), px(x + 1, y, RGB(170, 170, 180));
            continue;
        }
        float heat = clampf(1 - fabsf(left - 5) / 2.6f, 0, 1);
        for (int k = 1; k < 34; k++) {
            float t = c->age - 0.05f * (float)k;
            if (t > 0 && (heat > 0.05f || k < 6))
                spot(capsule_at(c, t), mix(RGB(255, 240, 190), RGB(220, 60, 30), clampf((float)k / 26, 0, 1)));
        }
        if (heat > 0)
            glow(x, y, 2 + 2.5f * heat, RGB(255, 130, 50), heat);
        px(x, y, RGB(255, 250, 230)), px(x + 1, y, RGB(255, 230, 190));
    }
}

static void draw_sky_lights(void)
{
    for (int i = 0; i < MAX_BOLTS; i++) {
        const Bolt *b = &earth.bolt[i];
        Vec v = earth_view(b->at);
        if (b->age > 0 && b->age < 0.5f && v.z > 0 && hash(i, (int)(b->age * 14)) > 0.35f)
            glow(at_x(v.x), at_y(v.y), 2.5f, RGB(190, 200, 255), 0.9f);
    }
    for (int i = 0; i < MAX_METEORS; i++) {
        const Meteor *m = &earth.meteor[i];
        if (!m->alive)
            continue;
        for (int k = 0; k < 12; k++) {
            float a = 0.22f * m->age - 0.010f * (float)k;
            Vec   p = { m->from.x + m->along.x * a, m->from.y + m->along.y * a, m->from.z + m->along.z * a };
            if (a > 0)
                spot(p, mix(RGB(255, 255, 255), RGB(70, 130, 170), clampf((float)k / 12 + m->age * 0.6f - 0.2f, 0, 1)));
        }
    }
}

static void uni_earth_frame(Canvas *c, const Stats *s, float dt)
{
    earth_step(s, dt);
    radius = earth.r;
    mid_x = cell(2 * earth.cx);
    mid_y = cell(earth.cy);
    for (int i = 0; i < gfx.w * gfx.h; i++)
        gfx.px[i] = SPACE;

    draw_sun();
    draw_moon(false);
    draw_globe(s->hour);
    draw_ring();
    draw_sky_lights();
    draw_sats();
    draw_capsules();
    draw_rockets();
    draw_moon(true);

    int around_us = 7 * gfx.w, n = around_us * gfx.h / 110;     /* stars all around; we see a part */
    for (int i = 0; i < n; i++) {
        int x = wrap((int)(hash(i, 5) * (float)around_us) + cell(-earth.lon / TURN * (float)around_us), around_us);
        if (x < gfx.w)
            dot_behind(x, (int)(hash(i, 7) * 2 * (float)gfx.h), dim(mix(RGB(160, 180, 255), RGB(255, 232, 200), hash(i, 9)), 0.3f + 0.7f * hash(i, 10)), SPACE);
    }
    gfx_present(c);
}

static void uni_earth_release(void)
{
    FREE(globe);
    gfx_release();
}

const Theme uni_earth = { 12, uni_earth_init, uni_earth_frame, uni_earth_release };
