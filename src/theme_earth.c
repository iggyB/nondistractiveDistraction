/* ASCII Earth in space. See earth.h for what drives it. */
#include <string.h>

#include "earth.h"
#include "noise.h"

#define TURN 6.2831853f

static void ascii_earth_init(int w, int h, const Stats *s)
{
    earth_init((float)w, 2 * (float)h, s);
}

static int at_x(float x) { return cell(earth.cx + x * earth.r + 0.5f); }
static int at_y(float y) { return cell((earth.cy - y * earth.r) / 2 + 0.5f); }

static void mark(Canvas *c, Vec p, char ch, int colour)
{
    Vec v = earth_view(p);
    if (!earth_hides(v))
        put(c, at_x(v.x), at_y(v.y), ch, (uint8_t)colour);
}

static void draw_surface(Canvas *c, int x, int y, Vec n, float edge)
{
    float lon = atan2f(n.x, n.z) / TURN, lat = asinf(clampf(n.y, -1, 1)) / TURN, day = vec_dot(n, earth.sun);
    float grain = hash(cell(lon * 240), cell(lat * 240)), cloud = earth_cloud(lon, lat);
    Ground g = earth_ground(lon, lat);
    char ch;
    int  colour;

    if (day > -0.02f) {
        bool low = day < 0.25f;
        if (cloud > 0.55f)
            ch = "@O8o"[(int)(grain * 3.99f)], colour = low ? 246 : 255;
        else if (g.ice > 0.5f)
            ch = "#=:"[(int)(grain * 2.99f)], colour = low ? 109 : 195;
        else if (g.land > 0.5f) {
            ch = g.high > 0.6f ? "^A"[grain > 0.5f] : "%&#x"[(int)(grain * 3.99f)];
            colour = g.high > 0.6f ? (low ? 95 : 180) : g.dry > 0.5f ? (low ? 136 : 221) : low ? 22 : lat * lat > 0.02f ? 107 : 34;
        } else
            ch = "~-~ "[(int)(grain * 3.99f)], colour = low ? 18 : g.land > 0.15f ? 38 : 26;
    } else {
        float aurora = earth_aurora(lon, lat);
        if (aurora > 0.15f)
            ch = "|/!"[(int)(hash(x, y + (int)(earth.clock * 3)) * 2.99f)], colour = aurora > 0.5f ? 84 : 29;
        else if (g.city > 0.35f && cloud < 0.7f)
            ch = g.city > 0.75f ? '*' : ':', colour = g.city > 0.75f ? 228 : 178;
        else
            ch = g.land > 0.5f ? ":.,"[(int)(grain * 2.99f)] : grain < 0.25f ? '.' : ' ', colour = g.land > 0.5f ? 239 : 17;
    }
    if (edge < 0.28f)
        ch = "(:)"[x < (int)earth.cx - (int)(earth.r / 3) ? 0 : x > (int)earth.cx + (int)(earth.r / 3) ? 2 : 1], ch = grain < 0.35f ? '.' : grain < 0.5f ? ':' : ch, colour = day > 0 ? 117 : 24;
    put(c, x, y, ch, (uint8_t)colour);
}

static void draw_moon(Canvas *c, bool in_front)
{
    Vec   v = earth_view(earth.moon), sun = earth_view(earth.sun);
    float r = MOON_SIZE * earth.r, x0 = earth.cx + v.x * MOON_FAR * earth.r, y0 = earth.cy - v.y * MOON_FAR * earth.r;

    if ((v.z > 0) != in_front)
        return;
    for (int y = cell((y0 - r) / 2); y <= cell((y0 + r) / 2) + 1; y++)
        for (int x = cell(x0 - r); x <= cell(x0 + r) + 1; x++) {
            float nx = ((float)x + 0.5f - x0) / r, ny = -(2 * (float)y + 1 - y0) / r, z2 = 1 - nx * nx - ny * ny;
            if (z2 <= 0)
                continue;
            bool lit = nx * sun.x + ny * sun.y + sqrtf(z2) * sun.z > 0;
            float grain = hash(cell(nx * r - earth.lon * r), cell(ny * r / 2));     /* its face turns by */
            put(c, x, y, lit ? "o0Oc"[(int)(grain * 3.99f)] : ". ,"[(int)(grain * 2.99f)], lit ? 254 : 239);
        }
}

static void earth_frame(Canvas *c, const Stats *s, float dt)
{
    earth_step(s, dt);

    int around_us = 7 * c->w;
    for (int i = 0; i < around_us * c->h / 45; i++) {
        int x = wrap((int)(hash(i, 5) * (float)around_us) + cell(-earth.lon / TURN * (float)around_us), around_us);
        put(c, x, (int)(hash(i, 7) * (float)c->h), i % 9 ? '.' : '+', (uint8_t)(237 + i % 13));
    }
    Vec sun = earth_view(earth.sun);
    if (sun.z < -0.05f)
        for (int y = -3; y <= 3; y++)
            for (int x = -7; x <= 7; x++) {
                float d = sqrtf((float)(x * x) / 4 + (float)(y * y));
                if (d < 3.3f)
                    put(c, at_x(sun.x * 2.6f) + x, at_y(sun.y * 2.6f) + y, d < 1.4f ? '@' : d < 2.3f ? '*' : ".'"[(x + y + (int)(earth.clock * 2)) & 1], d < 1.4f ? 231 : d < 2.3f ? 226 : 214);
            }
    draw_moon(c, false);

    for (int y = 0; y < c->h; y++)
        for (int x = 0; x < c->w; x++) {
            float u = ((float)x + 0.5f - earth.cx) / earth.r, v = -(2 * (float)y + 1 - earth.cy) / earth.r, z2 = 1 - u * u - v * v;
            if (z2 <= 0)
                continue;
            float z = sqrtf(z2);
            Vec   n = { earth.right.x * u + earth.up.x * v + earth.out.x * z, earth.right.y * u + earth.up.y * v + earth.out.y * z,
                        earth.right.z * u + earth.up.z * v + earth.out.z * z };
            draw_surface(c, x, y, n, z);
        }

    for (int i = 0; i < RING; i++)
        if (ring_has(i))
            mark(c, ring_at(i), ".',`:"[i % 5], i % 7 ? 103 + 36 * (i % 3) : 222);
    for (int i = 0; i < MAX_BOLTS; i++)
        if (earth.bolt[i].age > 0 && earth.bolt[i].age < 0.4f)
            mark(c, earth.bolt[i].at, 'z', 231);
    for (int i = 0; i < MAX_METEORS; i++) {
        const Meteor *m = &earth.meteor[i];
        for (int k = 4; k >= 0 && m->alive; k--) {
            float a = 0.22f * m->age - 0.035f * (float)k;
            if (a > 0)
                mark(c, (Vec){ m->from.x + m->along.x * a, m->from.y + m->along.y * a, m->from.z + m->along.z * a }, "*+--."[k], k ? 110 : 231);
        }
    }
    for (int i = 0; i < earth.sats; i++) {
        const Sat *p = &earth.sat[i];
        int  colour = p->load > 0.8f ? 208 : p->load > 0.4f ? 221 : 117;
        Vec  v = earth_view(sat_at(p, 0));
        for (int k = 1; k < 1 + (int)(7 * p->load); k++)
            mark(c, sat_at(p, 0.07f * (float)k), '.', colour);
        if (!earth_hides(v))
            put_str(c, at_x(v.x) - 1, at_y(v.y), "=o=", (uint8_t)colour);
    }
    for (int i = 0; i < MAX_CAPSULES; i++) {
        const Capsule *p = &earth.capsule[i];
        float left = CAPSULE_LIFE - p->age;
        Vec   at = capsule_at(p, p->age), v = earth_view(at);
        if (!p->alive || earth_hides(v))
            continue;
        for (int k = 5; k > 0 && left > 2.5f && left < 7.5f; k--)
            mark(c, capsule_at(p, p->age - 0.18f * (float)k), "#*+:."[k - 1], k < 3 ? 214 : 160);
        if (left > 2.5f)
            put(c, at_x(v.x), at_y(v.y), 'o', 231);
        else if (left > 0)
            put_str(c, at_x(v.x) - 1, at_y(v.y) - 1, "(^)", 215), put(c, at_x(v.x), at_y(v.y), 'o', 231);
        else
            put_str(c, at_x(v.x) - 1, at_y(v.y), left > -0.7f ? "(.)" : "( )", 153);
    }
    for (int i = 0; i < MAX_ROCKETS; i++) {
        const Rocket *r = &earth.rocket[i];
        if (!r->alive)
            continue;
        for (int k = 14; k > 0; k--) {
            float t = r->age - 0.28f * (float)k;
            if (t > 0 && t < ROCKET_BURNS)
                mark(c, rocket_at(r, t), k < 3 ? '*' : k < 7 ? ':' : '.', k < 3 ? 220 : k < 7 ? 208 : 244);
        }
        mark(c, rocket_at(r, r->age), r->to_moon ? '$' : 'A', 231);
        Vec v = earth_view(r->from);
        if (r->age < 5 && v.z > 0)
            put_str(c, at_x(v.x) - (int)strlen(r->name) / 2, at_y(v.y) + 1, r->name, 230);
    }
    draw_moon(c, true);
}

static void earth_release(void)
{
}

const Theme theme_earth = { 10, ascii_earth_init, earth_frame, earth_release };
