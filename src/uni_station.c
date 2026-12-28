/* Unicode space station: cutaway modules, ships, and a planet turning below. See
 * station.h for what drives it. */
#include <string.h>

#include "gfx.h"
#include "noise.h"
#include "station.h"

#define SPACE RGB(4, 5, 14)

typedef struct { int w, h; const char *row[9]; } Art;

/* A paint, B dark paint, W white, S grey, D dark grey, K window, L light, R red, Y yellow */
static const Art craft[NSHIPS] = {
    [FREIGHTER] = { 38, 7, {
        "........AAAAAA.AAAAAA.AAAAAA.AAAAAA...",
        "..WWWW..ABBABA.ABBABA.ABBABA.ABBABA...",
        ".WKKWWW.ABBABA.ABBABA.ABBABA.ABBABA.DD",
        "WKKWWWWSSSSSSSSSSSSSSSSSSSSSSSSSSSSSDD",
        "WWWWWWWDDDDDDDDDDDDDDDDDDDDDDDDDDDDSDD",
        ".WWRWWWSSSSSSSSSSSSSSSSSSSSSSSSSSSSSDD",
        "..WWWW....DD..........DD.............." } },
    [SHUTTLE] = { 30, 7, {
        "........................AAA...",
        "......................AAAA....",
        "......WWWWWWWWWWWWWWWAAAAWWDD.",
        "...WWKKWWWWWWWWWWWWWWWWWWWWDDD",
        "WWWWKKKWWLWWLWWLWWWAAAAAWWWDDD",
        "SSWWWWWWWWWWWWWWWAAAAAAAAWWDD.",
        "...DDDDDDDDDDDDDDDDDDDDDDDD..." } },
    [SAUCER] = { 28, 6, {
        "...........KKKKKK...........",
        ".........KKWKKKKKKK.........",
        ".....SSSSSSSSSSSSSSSSSS.....",
        "..AAAALAAALAAAALAAALAAAAAA..",
        "SSSSSSSSSSSSSSSSSSSSSSSSSSSS",
        "......DDDDDDDDDDDDDDDD......" } },
    [TUG] = { 20, 6, {
        "....AAAAAA..........",
        "..AAKKAAAAA.SSSS....",
        ".AAKKKAAAAASYYYYSDD.",
        "AAAAAAAAAAASYYYYSDDD",
        "RRAABBBBBBBSSSSSSDD.",
        "...DD....DD........." } },
};
static const Rgb paint[] = { RGB(232, 120, 60), RGB(70, 150, 220), RGB(96, 184, 110), RGB(200, 90, 150), RGB(236, 192, 70), RGB(150, 120, 220) };

static float *map_lon, *map_lat, *map_z;    /* the globe, once per size */
static Rgb   *globe;                        /* its current picture */
static int    globe_h, turned = -1;
static float  hour_shown;

/* ---- The planet ------------------------------------------------------------------- */

static void uni_station_init(int w, int h, const Stats *s)
{
    gfx_init(w, h);
    station_init(w, h, s);
    globe_h = gfx.h - clampi((int)(2 * station.horizon), 0, gfx.h - 1) + 1;
    map_lon = renew(map_lon, (size_t)(gfx.w * globe_h), sizeof *map_lon);
    map_lat = renew(map_lat, (size_t)(gfx.w * globe_h), sizeof *map_lat);
    map_z = renew(map_z, (size_t)(gfx.w * globe_h), sizeof *map_z);
    globe = renew(globe, (size_t)(gfx.w * globe_h), sizeof *globe);
    turned = -1;

    float r = 0.95f * station.w;
    for (int y = 0; y < globe_h; y++)
        for (int x = 0; x < gfx.w; x++) {
            float dx = ((float)x + 0.5f - (float)gfx.w / 2) / 2 / r, up = 1 - ((float)y + 0.5f) / r;
            float z2 = 1 - dx * dx - up * up, z = z2 > 0 ? sqrtf(z2) : 0;
            int   i = y * gfx.w + x;
            map_z[i] = z2 > 0 ? z : -1;
            map_lat[i] = asinf(clampf(up * 0.5f - z * 0.866f, -1, 1)) / 6.2832f;
            map_lon[i] = atan2f(dx, up * 0.866f + z * 0.5f) / 6.2832f;
        }
}

static Rgb ground(float lon, float lat, float day, float z)
{
    float land = planet_land(lon + station.spin, lat), cloud = planet_cloud(lon + station.spin * 1.2f, lat);
    float light = clampf(day * 2 + 0.25f, 0, 1);
    Rgb   c;

    if (land < 0.5f)
        c = mix(RGB(10, 44, 110), RGB(40, 140, 190), clampf((land - 0.38f) * 9, 0, 1));
    else if (land < 0.62f)
        c = mix(RGB(62, 130, 60), RGB(170, 156, 92), (land - 0.5f) * 8);
    else
        c = mix(RGB(150, 132, 104), RGB(250, 250, 250), (land - 0.62f) * 8);
    if (fabsf(lat) > 0.115f)
        c = mix(c, RGB(236, 244, 252), clampf((fabsf(lat) - 0.115f) * 30, 0, 1));
    float cover = clampf((cloud - 0.59f) * 7, 0, 0.92f);
    c = dim(mix(c, RGB(246, 248, 252), cover), 0.05f + 0.95f * light);
    if (light < 0.35f && land > 0.5f) {                             /* towns at night */
        float x = (lon + station.spin) * 1100, near = planet_land(floorf(x / 7) / 157, floorf(lat * 90) / 90 + 3);
        if (hash(cell(x), cell(lat * 1100)) < (near > 0.5f ? 0.5f : 0.10f))
            c = add(c, RGB(255, 190, 90), (1 - cover) * (1 - light / 0.35f));
    }
    float air = clampf(1 - z / 0.42f, 0, 1);
    return mix(c, mix(RGB(20, 44, 110), RGB(130, 200, 255), light), air * air * 0.85f);
}

static void draw_planet(float hour)
{
    int   steps = (int)(6.2832f * 2 * 0.95f * station.w), now = (int)(station.spin * (float)steps);
    float sun = (hour - 13) / 24, sway = fmodf(station.clock * 0.26f, 10);
    int   top = cell(2 * station.horizon + (sway < 5 ? sway : 10 - sway));

    if (now != turned || fabsf(hour - hour_shown) > 0.05f) {
        turned = now;
        hour_shown = hour;
        for (int i = 0; i < gfx.w * globe_h; i++)
            if (map_z[i] >= 0)
                globe[i] = ground(map_lon[i], map_lat[i], cosf(6.2832f * (map_lon[i] - sun)) + 0.1f, map_z[i]);
    }
    float r = 0.95f * station.w;
    for (int x = 0; x < gfx.w; x++) {
        float dx = ((float)x + 0.5f - (float)gfx.w / 2) / 2 / r, day = cosf(6.2832f * (atan2f(dx, 0.866f) / 6.2832f - sun)) + 0.1f;
        int   edge = top + (int)(r * (1 - sqrtf(clampf(1 - dx * dx, 0, 1))));
        for (int k = 1; k < 7; k++)                                  /* the air above it */
            px_add(x, edge - k, mix(RGB(30, 60, 150), RGB(90, 170, 255), clampf(day * 2, 0, 1)), 0.55f * powf(0.6f, (float)k));
        for (int y = clampi(edge, 0, gfx.h); y < gfx.h; y++) {
            int i = clampi(y - top, 0, globe_h - 1) * gfx.w + x;
            gfx.px[y * gfx.w + x] = map_z[i] >= 0 ? globe[i] : mix(RGB(20, 44, 110), RGB(130, 200, 255), clampf(day * 2 + 0.25f, 0, 1));
        }
    }
}

/* ---- Rooms ------------------------------------------------------------------------ */

static int   rx, ry, rw, rh;        /* the inside of the room being drawn, in pixels */
static float lamp;                  /* 0..1 */
static const Module *mod;

static Rgb lit(Rgb c)
{
    return mix(dim(mix(c, RGB(40, 60, 130), 0.55f), 0.34f), c, lamp);
}

static void thing(int x, int y, int w, int h, Rgb c)        /* y: from the floor up */
{
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++)
            if (x + i >= 0 && x + i < rw && y + j < rh)
                px(rx + x + i, ry + rh - 1 - y - j, lit(dim(c, j == h - 1 ? 1.12f : i == w - 1 ? 0.75f : 0.94f)));
}

static void light(int x, int y, Rgb c, float t)              /* shines by itself */
{
    if (x >= 0 && x < rw && y >= 0 && y < rh)
        px_mix(rx + x, ry + rh - 1 - y, c, t);
}

static void screen_at(int x, int y, int w, int h, Rgb hue)
{
    int beat = (int)(station.clock * (0.6f + 7 * mod->load));
    thing(x - 1, y - 1, w + 2, h + 2, RGB(70, 76, 92));
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) {
            float n = hash(i + mod->id * 31, beat - i / 2);
            light(x + i, y + j, n * (float)h > (float)j ? hue : dim(hue, 0.25f), 0.35f + 0.65f * lamp);
        }
}

static void furnish(void)
{
    float t = station.clock, busy = mod->load;
    int   beat = (int)(t * (1 + 8 * busy));

    switch (mod->kind) {
    case LAB:
        thing(1, 0, rw / 2, 3, RGB(196, 204, 214));
        for (int k = 0; 3 + k * 6 < rw / 2 - 2; k++) {
            static const Rgb brew[] = { RGB(80, 240, 160), RGB(255, 110, 180), RGB(110, 190, 255), RGB(255, 200, 70) };
            Rgb c = brew[(k + mod->id) % 4];
            thing(3 + k * 6, 3, 3, 1, c), light(3 + k * 6, 3, c, 0.7f), light(4 + k * 6, 3, c, 0.7f), light(5 + k * 6, 3, c, 0.7f);
            thing(4 + k * 6, 4, 1, 2, RGB(210, 230, 240));
            light(4 + k * 6, 5 + (beat + k * 2) % 5, c, 0.8f);
        }
        screen_at(rw / 2 + 5, 4, rw / 3, 5, RGB(90, 230, 200));
        thing(rw / 2 + 4, 0, rw / 3 + 2, 2, RGB(150, 160, 176));
        break;
    case GARDEN:
        for (int x = 1; x < rw - 2; x += 2) {
            int tall = 2 + (int)(hash(x, mod->id) * (float)(rh - 6)), sway = (int)(1.5f * sinf(t * 0.8f + (float)x));
            for (int j = 0; j < tall; j++) {
                thing(x + (j > tall / 2 ? sway : 0), 2 + j, 1 + (j % 3 != 0), 1, mix(RGB(40, 120, 50), RGB(130, 210, 80), (float)j / (float)tall));
            }
            if (hash(x, mod->id + 9) < 0.5f)
                thing(x + sway, 2 + tall, 2, 1, hash(x, 4) < 0.5f ? RGB(250, 90, 90) : RGB(255, 200, 80));
        }
        for (int x = 0; x < rw; x += 14)
            thing(x + 1, 0, 12, 2, RGB(150, 96, 60));
        for (int x = 0; x < rw; x++)
            light(x, rh - 1, RGB(230, 90, 255), 0.4f + 0.5f * lamp);
        break;
    case ENGINE:
        for (int k = 0; k < 3; k++) {
            int x = 2 + k * (rw / 3), r = rh / 3, cx = x + r + 2, cy = rh / 2 - 1;
            for (int j = -r; j <= r; j++)
                for (int i = -2 * r; i <= 2 * r; i++) {
                    float d = sqrtf((float)(i * i) / 4 + (float)(j * j)), a = atan2f((float)j, (float)i / 2) - t * (0.4f + 9 * busy) * (k % 2 ? -1 : 1);
                    if (d <= (float)r + 0.2f)
                        thing(cx + i, cy + j, 1, 1, d > (float)r - 0.9f ? RGB(180, 140, 70) : fmodf(a + 62.832f, 2.0944f) < 0.9f ? RGB(220, 186, 110) : RGB(70, 60, 56));
                }
        }
        thing(0, 0, rw, 2, RGB(120, 96, 70));
        for (int x = beat % 4; x < rw; x += 4)
            light(x, 1, RGB(255, 170, 50), 0.3f + 0.6f * busy);
        break;
    case BUNKS:
        for (int k = 0; k < 2 && 1 + 7 * k + 6 < rh; k++) {
            thing(2, 1 + 7 * k, rw / 2, 1, RGB(140, 146, 170));
            thing(2, 2 + 7 * k, rw / 2, 2, k ? RGB(196, 110, 110) : RGB(100, 130, 200));
            thing(2, 3 + 7 * k, 5, 1, RGB(240, 240, 240));
            thing(4, 4 + 7 * k, 3, 1, RGB(230, 180, 140));
        }
        thing(rw / 2 + 6, 3, rw / 3, rh - 7, RGB(90, 96, 120));     /* a window with the stars */
        for (int j = 4; j < rh - 5; j++)
            for (int i = rw / 2 + 7; i < rw / 2 + 5 + rw / 3; i++)
                light(i, j, hash(i + (int)(t * 0.8f), j + mod->id) < 0.06f ? RGB(255, 255, 255) : RGB(8, 10, 30), 1);
        break;
    case GALLEY:
        thing(4, 3, rw / 2 - 2, 1, RGB(214, 170, 120)), thing(rw / 4 + 2, 0, 2, 3, RGB(150, 110, 80));
        thing(1, 0, 3, 2, RGB(210, 80, 70)), thing(rw / 2 + 4, 0, 3, 2, RGB(210, 80, 70));
        for (int k = 0; k < 3; k++) {
            thing(7 + k * 6, 4, 2, 1, k % 2 ? RGB(250, 250, 250) : RGB(90, 180, 220));
            light(7 + k * 6 + beat % 2, 6 + (beat + k) % 3, RGB(255, 255, 255), 0.25f * lamp);
        }
        thing(rw - 13, 0, 12, rh - 5, RGB(190, 196, 206));
        thing(rw - 11, 2, 8, 4, RGB(50, 44, 50));
        for (int i = 0; i < 6; i++)
            light(rw - 10 + i, 3, RGB(255, 130, 40), 0.3f + 0.6f * busy * hash(i, beat));
        break;
    case BRIDGE:
        for (int j = 6; j < rh - 2; j++)                             /* the great window */
            for (int i = 2 + (rh - j) / 2; i < rw - 2 - (rh - j) / 2; i++) {
                bool bar = i % 15 == 0;
                light(i, j, bar ? RGB(110, 118, 140) : hash(i + (int)(t * 1.5f), j + 77) < 0.05f ? RGB(255, 255, 255) : j < 8 ? RGB(40, 90, 170) : RGB(10, 14, 40), 1);
            }
        thing(3, 0, rw - 6, 4, RGB(96, 104, 126));
        for (int i = 5; i < rw - 5; i += 2) {
            static const Rgb key[] = { RGB(255, 80, 70), RGB(90, 230, 120), RGB(255, 210, 80), RGB(90, 180, 255) };
            float n = hash(i, beat / 2 + mod->id);
            light(i, 1 + i % 3, key[(int)(hash(i, 3) * 3.99f)], n < 0.25f + 0.6f * busy ? 0.95f : 0.2f);
        }
        break;
    case GYM: {
        thing(2, 1, rw / 3, 1, RGB(60, 64, 76)), thing(1 + rw / 3, 1, 1, 6, RGB(170, 176, 190));
        for (int i = beat % 3; i < rw / 3; i += 3)
            light(2 + i, 1, RGB(180, 180, 190), 0.5f * lamp);
        int up = (int)((rh - 8) * (0.5f + 0.5f * sinf(t * (0.6f + 5 * busy))));
        int x = rw / 2 + 6;
        thing(x + 3, 0, 1, 4 + up, RGB(150, 156, 170)), thing(x + 9, 0, 1, 4 + up, RGB(150, 156, 170));
        thing(x, 4 + up, 13, 1, RGB(210, 214, 226)), thing(x - 1, 3 + up, 3, 3, RGB(220, 70, 60)), thing(x + 11, 3 + up, 3, 3, RGB(220, 70, 60));
        break;
    }
    default: {                                                       /* the reactor */
        float r = (float)rh * 0.36f, pulse = 0.75f + 0.25f * sinf(t * (1.2f + 9 * busy));
        int   cx = rw / 2, cy = rh / 2;
        Rgb   hue = mix(RGB(60, 200, 255), RGB(255, 140, 60), clampf(busy * 1.3f - 0.2f, 0, 1));
        thing(cx - 13, 0, 27, 2, RGB(110, 116, 134)), thing(cx - 13, rh - 2, 27, 2, RGB(110, 116, 134));
        thing(2, 0, 5, rh - 3, RGB(130, 136, 150)), thing(rw - 7, 0, 5, rh - 3, RGB(130, 136, 150));
        for (int j = 2; j < rh - 2; j++)
            for (int i = -14; i <= 14; i++) {
                float d = sqrtf((float)(i * i) / 4 + (float)((j - cy) * (j - cy))) / r;
                float ring = fabsf(d - 1 - 0.12f * sinf(atan2f((float)(j - cy), (float)i / 2) * 3 + t * (1 + 5 * busy)));
                if (d < 1.9f)
                    light(cx + i, j, hue, clampf((1.1f - d) * (0.35f + 0.9f * busy) * pulse + (ring < 0.10f ? 0.6f : 0), 0, 1));
                if (d < 0.35f)
                    light(cx + i, j, RGB(255, 255, 255), pulse * (0.4f + 0.6f * busy));
            }
        for (int j = beat % 3; j < rh - 4; j += 3)
            light(4, j, hue, 0.8f), light(rw - 5, j, hue, 0.8f);
    }
    }
}

static void draw_crew(int k)
{
    static const char *const art[2][6] = {
        { ".WWWW.", "WWKKKW", ".WWWW.", "AAWAAA", ".AAAA.", ".A..A." }, { ".WWWW.", "WWKKKW", ".WWWW.", ".AWAA.", ".AAAA.", "..AA.." },
    };
    bool rest = mod->load < 0.05f, walk = fabsf(mod->to_x[k] - mod->crew_x[k]) > 0.01f, flip = mod->to_x[k] < mod->crew_x[k];
    int  x = rx + (int)(mod->crew_x[k] * (float)(rw - 6)), y = ry + rh - 6;
    float t = station.clock;

    if (rh < 7)
        return;
    if (rest)                                                       /* asleep, adrift */
        y = clampi(ry + (int)((float)(rh - 6) * (0.5f + 0.4f * sinf(t * 0.4f + (float)(mod->id + 5 * k)))), ry, ry + rh - 6);
    for (int j = 0; j < 6; j++)
        for (int i = 0; i < 6; i++) {
            char ch = art[walk && fmodf(t * 5, 2) < 1][j][flip ? 5 - i : i];
            if (ch != '.')
                px(x + i, y + j, lit(ch == 'W' ? RGB(240, 242, 248) : ch == 'K' ? RGB(50, 90, 140) : paint[(mod->id + k) % 6]));
        }
    if (rest && k == 0)
        dot(x + 7 + (int)(2 * sinf(t)), 2 * y - (int)fmodf(t * 1.5f, 6), RGB(150, 160, 220));
}

static void draw_module(const Module *m, int x, int y)
{
    int w = 2 * station.mw - 3, h = 2 * station.mh;
    Rgb hull = RGB(176, 184, 200);

    mod = m;
    lamp = m->load < 0.02f ? 0.10f : floorf((0.16f + 0.84f * sqrtf(clampf(m->load, 0, 1))) * 12 + 0.5f) / 12;
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) {
            int corner = (i < 3 ? 3 - i : i > w - 4 ? i - w + 4 : 0) + 2 * (j < 1 ? 1 : j > h - 2 ? 1 : 0);
            if (corner > 3)
                continue;
            bool shell = i < 2 || i >= w - 2 || j < 2 || j >= h - 1;
            Rgb  c = hull;
            if (shell) {
                c = dim(hull, j == 0 ? 1 : j == 1 ? 0.72f : j == h - 1 ? 0.42f : 0.6f);
                if (i % 9 == 4 && j < 2)
                    c = dim(c, 0.75f);
            } else {                                                /* the back wall */
                c = lit(dim(mix(RGB(108, 116, 140), paint[(m->kind + 1) % 6], 0.14f), i % 11 == 0 ? 0.55f : 0.66f + 0.14f * (float)(h - j) / (float)h));
            }
            px(x + i, y + j, c);
        }
    for (int j = h - 7; j < h - 2 && h > 9; j++)                    /* the tunnel to the next one */
        for (int i = w; i < 2 * station.mw; i++)
            px(x + i, y + j, dim(hull, j == h - 7 ? 0.8f : j == h - 3 ? 0.4f : 0.6f));

    rx = x + 2, ry = y + 2, rw = w - 4, rh = h - 3;
    int on = (int)(m->load * (float)(rw - 2) + 0.5f);               /* lamps: as many as there is load */
    Rgb tone = m->load > 0.85f ? RGB(255, 150, 90) : m->load > 0.5f ? RGB(255, 224, 140) : RGB(220, 240, 255);
    if (rh > 5)
        furnish();
    for (int i = 0; i < rw - 2; i++)
        px(rx + 1 + i, ry, i < on ? tone : RGB(44, 48, 62));
    for (int k = 0; k < MAX_CREW; k++)
        draw_crew(k);
}

/* ---- Outside ---------------------------------------------------------------------- */

static void draw_truss(int top)
{
    Rgb beam = RGB(136, 142, 158);
    int ring = 2 * (int)station_ring();

    for (int x = 0; x < gfx.w; x++) {
        int at = wrap(cell((float)x + 2 * station.camera), ring), k = at % 8, slot = at / 16, in = at % 16;
        px(x, top, beam), px(x, top + 5, dim(beam, 0.6f));
        int zig = k < 4 ? k + 1 : 8 - k;
        px(x, top + zig, dim(beam, 0.55f));
        if (hash(slot, 77) < station.full && in < 14)               /* cargo */
            for (int j = 1; j < 5; j++) {
                Rgb c = paint[(int)(hash(slot, 78) * 5.99f)];
                px(x, top + j, dim(c, in == 0 || in == 13 ? 0.55f : j == 1 ? 1 : in % 3 == 1 ? 0.66f : 0.82f));
            }
    }
}

static void draw_masts(int i, int x, int top)
{
    Rgb grey = RGB(150, 156, 172);
    if (i % 3 == 1) {                                               /* a dish */
        for (int k = 0; k < 11; k++) {
            int d = abs(k - 5);
            px(x + 10 + k, top - 3 - d / 2, RGB(210, 214, 226));
            if (d < 4)
                px(x + 10 + k, top - 2 - d / 2, grey);
        }
        px(x + 15, top - 1, grey), px(x + 15, top - 5, RGB(255, 90, 80));
        if (fmodf(station.clock + (float)i, 2) < 0.4f)
            glow(x + 15, top - 5, 3, RGB(255, 60, 60), 0.8f);
    } else if (i % 3 == 2) {                                        /* solar panels */
        for (int k = 0; k < 28; k++)
            for (int j = 0; j < 4; j++) {
                int gleam = wrap(k + 2 * j - (int)(station.clock * 6), 70);
                px(x + 6 + k + j, top - 6 + j, k % 5 == 0 || j == 0 ? RGB(120, 130, 170) : gleam < 5 ? RGB(150, 190, 255) : RGB(36, 58, 140));
            }
        px(x + 21, top - 2, grey), px(x + 21, top - 1, grey);
    }
}

static void draw_craft(const Ship *p)
{
    const Art *art = &craft[p->kind];
    Rgb  coat = paint[p->id % 6];
    int  x = cell(2 * station_x(p->x)) - art->w / 2;
    int  y = p->side ? cell(2 * (station_edge(1) + p->y)) + 2 : cell(2 * (station_edge(0) - p->y)) - art->h;

    if (p->state == DOCKED) {                                       /* the walkway */
        int from = p->side ? y - 2 : y + art->h - 1;
        for (int k = 0; k < 12; k++)
            px(x + art->w / 2 - 2 + k % 4, from + k / 4, k % 4 == 1 || k % 4 == 2 ? RGB(255, 236, 170) : RGB(150, 156, 172));
    } else {
        float push = p->state == LEAVING ? 1 : 0.35f;
        for (int k = 0; k < (int)(16 * push); k++) {
            float at = hash(k, (int)(station.clock * 12));
            px_add(x + art->w + (int)(at * 18 * push), y + art->h / 2 - 1 + k % 3, mix(RGB(255, 246, 200), RGB(80, 130, 255), at), 1 - at);
        }
        glow(x + art->w + 1, y + art->h / 2, 3 * push + 1, RGB(110, 160, 255), 0.7f);
    }
    for (int j = 0; j < art->h; j++)
        for (int i = 0; i < art->w; i++) {
            Rgb c;
            switch (art->row[j][i]) {
            case 'A': c = coat; break;
            case 'B': c = dim(coat, 0.7f); break;
            case 'W': c = RGB(232, 236, 244); break;
            case 'S': c = RGB(156, 162, 178); break;
            case 'D': c = RGB(92, 96, 112); break;
            case 'K': c = RGB(60, 130, 190); break;
            case 'L': c = fmodf(station.clock * 2 + (float)i * 0.2f, 2) < 1 ? RGB(255, 236, 150) : RGB(120, 110, 90); break;
            case 'R': c = fmodf(station.clock, 1.5f) < 0.3f ? RGB(255, 80, 70) : RGB(130, 50, 50); break;
            case 'Y': c = RGB(240, 200, 80); break;
            default: continue;
            }
            px(x + i, y + j, dim(c, 1 - 0.05f * (float)j));
        }
}

static void draw_pod(const Pod *p)
{
    int x = cell(2 * p->x), y = cell(2 * p->y);

    if (p->kind == SATELLITE) {
        for (int i = -7; i <= 7; i++)
            if (abs(i) > 2)
                px(x + i, y, i % 2 ? RGB(60, 90, 190) : RGB(110, 140, 220)), px(x + i, y + 1, RGB(46, 70, 160));
            else if (abs(i) < 2)
                px(x + i, y - 1, RGB(236, 200, 100)), px(x + i, y, RGB(236, 200, 100)), px(x + i, y + 1, RGB(170, 140, 70));
        if (fmodf(station.clock, 1) < 0.2f)
            glow(x, y - 1, 2.5f, RGB(255, 255, 255), 0.9f);
        return;
    }
    for (int k = 0; k < 26; k++) {
        float back = 0.02f + (float)k * 0.035f, spread = (hash(k, (int)(station.clock * 10)) - 0.5f) * back * 9;
        dot(cell(2 * (p->x - p->vx * back)), cell(4 * (p->y - p->vy * back) + spread), mix(RGB(255, 236, 160), RGB(90, 90, 130), back));
    }
    glow(x - 2, y, 3, RGB(255, 170, 70), 0.9f);
    for (int i = -3; i <= 3; i++) {
        px(x + i, y, i > 1 ? RGB(230, 70, 60) : RGB(240, 242, 248));
        if (i < 2)
            px(x + i, y + 1, p->kind == CAPSULE && i % 2 ? RGB(230, 140, 60) : RGB(170, 176, 190));
    }
}

static void draw_robot(const Robot *r)
{
    int  x = cell(2 * station_x(r->x)), y = r->edge ? cell(2 * station_edge(1)) + 1 : cell(2 * station_edge(0)) + 1;
    int  up = r->edge ? 1 : -1, step = r->work > 0 ? 0 : fmodf(station.clock * 6, 2) < 1;
    Rgb  body = paint[(r->id + 4) % 6];

    for (int i = -2; i <= 2; i++) {
        px(x + i, y + up, body);
        if (abs(i) < 2)
            px(x + i, y + 2 * up, i ? RGB(230, 234, 244) : RGB(90, 230, 255));
    }
    px(x - 3 + step, y, RGB(150, 156, 172)), px(x + 3 - step, y, RGB(150, 156, 172)), px(x, y, RGB(110, 114, 130));
    if (r->work > 0) {                                              /* welding */
        float flash = hash(r->id, (int)(station.clock * 12));
        glow(x + 5, y, 2 + 2 * flash, RGB(130, 200, 255), 0.5f + 0.5f * flash);
        px(x + 4, y, RGB(255, 255, 255));
        for (int k = 0; k < 6; k++)
            dot(x + 5 + rndi(9) - 3, 2 * y + rndi(9) - 4, k % 2 ? RGB(255, 240, 180) : RGB(170, 220, 255));
    }
}

static void uni_station_frame(Canvas *c, const Stats *s, float dt)
{
    station_step(s, dt);
    for (int i = 0; i < gfx.w * gfx.h; i++)
        gfx.px[i] = SPACE;
    draw_planet(s->hour);

    draw_truss(cell(2 * station_truss()));
    for (int i = 0; i < station.bays; i++) {
        int x = cell(2 * station_x((float)(i * station.mw)));
        if (x >= gfx.w)
            continue;
        draw_masts(i, x, cell(2 * station.top));
        for (int d = 0; d < station.decks; d++)
            draw_module(&station.module[d][i], x, cell(2 * station_deck(d)));
    }
    for (int i = 0; i < MAX_ROBOTS; i++)
        if (station.robot[i].alive)
            draw_robot(&station.robot[i]);
    for (int i = 0; i < MAX_SHIPS; i++)
        if (station.ship[i].alive)
            draw_craft(&station.ship[i]);
    for (int i = 0; i < MAX_PODS; i++)
        if (station.pod[i].alive)
            draw_pod(&station.pod[i]);
    for (int i = 0; i < gfx.w * gfx.h / 90; i++) {
        float x = hash(i, 5) * (float)gfx.w - station.clock * (0.25f + 0.6f * hash(i, 6)), y = hash(i, 7) * 2 * (float)gfx.h;
        float blink = 0.75f + 0.25f * sinf(floorf(station.clock * 2) * hash(i, 8) * 2);
        dot_behind(wrap(cell(x), gfx.w), (int)y, dim(mix(RGB(150, 170, 255), RGB(255, 236, 200), hash(i, 9)), blink * (0.35f + 0.65f * hash(i, 10))), SPACE);
    }
    gfx_present(c);
}

static void uni_station_release(void)
{
    FREE(map_lon);
    FREE(map_lat);
    FREE(map_z);
    FREE(globe);
    gfx_release();
}

const Theme uni_station = { 12, uni_station_init, uni_station_frame, uni_station_release };
