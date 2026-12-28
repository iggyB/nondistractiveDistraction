/* ASCII space station. See station.h for what drives it. */
#include <string.h>

#include "noise.h"
#include "station.h"

/* Furniture, standing on the floor: the widest that fits is used from the left. */
static const char *const room[NKINDS][3] = {
    [LAB]     = { "  _     ___    ", " (~)  u |~^| U ", "=====[|]====[|]" },
    [GARDEN]  = { " \\|/ .Y. \\|/ . ", ".\\|/ \\|/ .Y.\\|/", "[~~~~~] [~~~~~]" },
    [ENGINE]  = { " _T_   _T_   = ", "|===|=|===|=|H|", "|___|_|___|_|H|" },
    [BUNKS]   = { "o___   o___    ", "|===|  |===| ( ", "|___|  |___| |=" },
    [GALLEY]  = { "      c   [==] ", "  c _____ |()| ", " h    |   |__|h" },
    [BRIDGE]  = { " ______   ___  ", " \\:.:./  |:::| ", " _|__|_h_|_:_|h" },
    [GYM]     = { "        |    | ", " O--O   |  _/| ", " _||_  _|_/__| " },
    [REACTOR] = { "  .-=-.   |#|  ", " ( (*) )==|#|  ", "  `-=-'   |_|= " },
};
static const uint8_t tone[NKINDS] = { 80, 77, 179, 105, 216, 75, 146, 191 };

static const struct { int w; const char *row[3]; } craft[NSHIPS] = {
    [FREIGHTER] = { 17, { " __[##][##][##]_ ", "/o_|__||__||__|=>", "\\_____________|=>" } },
    [SHUTTLE]   = { 13, { "         /|  ", "  ___---' |=>", "<o________|=>" } },
    [SAUCER]    = { 13, { "    .---.    ", " .-'o o o`-. ", "`-._______.-'" } },
    [TUG]       = { 9,  { "  ____   ", " /o|##|=>", " \\_|##|=>" } },
};
static const uint8_t paint[] = { 215, 117, 156, 219, 229, 252 };

static float planet_y;

static void ascii_station_init(int w, int h, const Stats *s)
{
    station_init(w, h, s);
}

static float to_and_fro(float t, float range)
{
    t = fmodf(t, 2 * range);
    return t < range ? t : 2 * range - t;
}

static void draw_planet(Canvas *c, float hour)
{
    float r = 0.95f * station.w, sun = (hour - 13) / 24;

    planet_y = station.horizon + to_and_fro(station.clock * 0.13f, 2.5f);
    for (int x = 0; x < c->w; x++) {
        float dx = ((float)x + 0.5f - station.w / 2) / r;
        for (int y = clampi(cell(planet_y), 0, c->h); y < c->h; y++) {
            float up = 1 - 2 * ((float)y - planet_y) / r, z2 = 1 - dx * dx - up * up;
            if (z2 <= 0)
                continue;
            float z = sqrtf(z2), lat = asinf(clampf(up * 0.5f - z * 0.866f, -1, 1)) / 6.2832f;
            float lon = atan2f(dx, up * 0.866f + z * 0.5f) / 6.2832f, day = cosf(6.2832f * (lon - sun)) + 0.15f;
            float land = planet_land(lon + station.spin, lat), cloud = planet_cloud(lon + station.spin * 1.2f, lat);
            float grain = hash(cell((lon + station.spin) * 600), cell(lat * 600));
            bool  rim = z < 0.16f, lit = day > 0;
            char  ch = land > 0.5f ? (land > 0.62f ? "^An"[(int)(grain * 2.99f)] : "%&,"[(int)(grain * 2.99f)]) : "~-~ "[(int)(grain * 3.99f)];
            int   colour = land > 0.5f ? (land > 0.62f ? 144 : 71) : 32;
            if (!lit) {
                bool city = land > 0.5f && hash(cell((lon + station.spin) * 900), cell(lat * 900)) < 0.28f;
                ch = city ? '*' : land > 0.5f ? '.' : ' ';
                colour = city ? 221 : 236;
            }
            if (cloud > 0.62f && ch != '*')
                ch = cloud > 0.7f ? "@O"[grain > 0.5f] : "oc"[grain > 0.5f], colour = lit ? 254 : 239;
            if (rim)
                ch = "=~-"[wrap(cell((lon + station.spin) * 700), 3)], colour = lit ? 123 : 25;
            put(c, x, y, ch, (uint8_t)colour);
        }
    }
}

static void draw_module(Canvas *c, const Module *m, int left, int top)
{
    int     w = station.mw - 1, h = station.mh, inner = w - 2;
    uint8_t hull = 246, bright = (uint8_t)(m->load < 0.05f ? 60 : m->load < 0.3f ? 109 : m->load < 0.6f ? 187 : m->load < 0.85f ? 222 : 215);
    uint8_t things = m->load < 0.05f ? 239 : tone[m->kind];

    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            bool side = x == 0 || x == w - 1, end = y == 0 || y == h - 1;
            if (side || end)
                put(c, left + x, top + y, side && end ? (y == 0 ? ".." : "`'")[x > 0] : side ? '|' : (x + m->id) % 6 ? '-' : '+', hull);
            else
                put(c, left + x, top + y, ' ', 0);
        }
    if (h > 4)                                                  /* the tunnel to the next one */
        put(c, left + w, top + h - 2, '=', 244), put(c, left + w, top + h - 3, '=', 244);
    int bar = (int)(m->load * (float)inner + 0.5f);              /* lamps: the load */
    for (int x = 0; x < inner; x++)
        put(c, left + 1 + x, top + (h > 3 ? 1 : 0), x < bar ? '#' : '.', x < bar ? bright : 238);

    int rows = clampi(h - 3, 1, 3), x0 = left + 1 + clampi((inner - 15) / 2, 0, 9);
    for (int k = 0; k < rows; k++) {
        const char *line = room[m->kind][3 - rows + k];
        for (int x = 0; line[x] && x0 + x < left + w - 1; x++) {
            char ch = line[x];
            if (ch == ' ')
                continue;
            if (ch == '~' || ch == '*' || ch == ':')             /* screens, bubbles and the core */
                ch = "~*:-+."[(int)(hash(x + m->id * 20 + k, (int)(station.clock * (0.7f + 7 * m->load))) * 5.99f)];
            put(c, x0 + x, top + h - 1 - rows + k, ch, things);
        }
    }
    if (h > 4)
        for (int k = 0; k < (h > 6 ? MAX_CREW : 1); k++) {
            int  x = left + 1 + (int)(m->crew_x[k] * (float)(inner - 1));
            bool rest = m->load < 0.05f;
            int  y = rest ? top + 2 + (int)(1.5f + 1.4f * sinf(station.clock * 0.5f + (float)(m->id + 3 * k))) : top + h - 3;
            y = clampi(y, top + 2, top + h - 3);
            put(c, x, y, 'o', rest ? 246 : 231);
            put(c, x, y + 1, rest ? '~' : fabsf(m->to_x[k] - m->crew_x[k]) > 0.01f && fmodf(station.clock * 3, 2) < 1 ? 'A' : 'H', rest ? 243 : paint[(m->id + k) % 6]);
        }
}

static void draw_truss(Canvas *c, int top)
{
    for (int x = 0; x < c->w; x++) {
        int at = cell((float)x + station.camera), k = wrap(at, 4), slot = wrap(cell((float)at / 8), (int)(station_ring() / 8));
        put(c, x, top, k ? '=' : '+', 244);
        put(c, x, top + 2, k ? '=' : '+', 244);
        put(c, x, top + 1, "/\\/\\"[k], 238);
        if (hash(slot, 77) < station.full && wrap(at, 8) < 7)       /* cargo */
            put(c, x, top + 1, "[####]="[wrap(at, 8)], paint[(int)(hash(slot, 78) * 5.99f)]);
    }
}

static void station_frame(Canvas *c, const Stats *s, float dt)
{
    station_step(s, dt);
    for (int i = 0; i < c->w * c->h / 40; i++) {
        float x = hash(i, 5) * (float)c->w - station.clock * (0.12f + 0.25f * hash(i, 6));
        put(c, wrap(cell(x), c->w), (int)(hash(i, 7) * (float)c->h), i % 7 ? '.' : '*', (uint8_t)(238 + i % 14));
    }
    draw_planet(c, s->hour);

    draw_truss(c, cell(station_truss()));
    for (int d = 0; d < station.decks; d++)
        for (int i = 0; i < station.bays; i++) {
            int x = cell(station_x((float)(i * station.mw)));
            if (x < c->w)
                draw_module(c, &station.module[d][i], x, cell(station_deck(d)));
            if (d == 0 && i % 3 == 1) {                             /* antennas */
                int y = cell(station.top);
                put_str(c, x + 3, y - 1, "\\_|_/", 245);
                put(c, x + 5, y - 2, fmodf(station.clock + (float)i, 2) < 0.3f ? '*' : '\'', 203);
            }
        }

    for (int i = 0; i < MAX_SHIPS; i++) {
        const Ship *p = &station.ship[i];
        if (!p->alive)
            continue;
        int x = cell(station_x(p->x)) - craft[p->kind].w / 2;
        int y = p->side ? cell(station_edge(1) + p->y) + 1 : cell(station_edge(0) - p->y) - 3;
        for (int k = 0; k < 3; k++)
            put_str(c, x, y + k, craft[p->kind].row[k], paint[p->id % 6]);
        if (p->state == DOCKED)
            put(c, cell(station_x(p->x)), p->side ? y - 1 : y + 3, 'H', 229);
        else if (fmodf(station.clock * 10, 2) < 1)
            put_str(c, x + craft[p->kind].w, y + 1, p->state == COMING ? "~" : "~=-", 214);
    }
    for (int i = 0; i < MAX_PODS; i++) {
        const Pod *p = &station.pod[i];
        if (!p->alive)
            continue;
        static const char *const look[NPODS] = { "=#>", "#-o-#", "(_)" };
        for (int k = 1; k < 7 && p->kind != SATELLITE; k++)
            put(c, cell(p->x - p->vx * 0.09f * (float)k), cell(p->y - p->vy * 0.09f * (float)k), "*o:.''."[k], (uint8_t)(k < 3 ? 220 : 240));
        put_str(c, cell(p->x), cell(p->y), look[p->kind], 231);
    }
    for (int i = 0; i < MAX_ROBOTS; i++) {
        const Robot *r = &station.robot[i];
        if (!r->alive)
            continue;
        int x = cell(station_x(r->x)), y = cell(r->edge ? station_edge(1) : station_edge(0));
        put_str(c, x - 1, y, fmodf(station.clock * 5, 2) < 1 || r->work > 0 ? "<8>" : "{8}", 156);
        if (r->work > 0)
            put(c, x + 2, y, "*+x'"[rndi(4)], rndi(2) ? 231 : 123);
    }
}

static void station_release(void)
{
}

const Theme theme_station = { 10, ascii_station_init, station_frame, station_release };
