/* ASCII world. See world.h for what makes history go. */
#include <stdio.h>
#include <string.h>

#include "noise.h"
#include "world.h"

/* '~' hides what is behind. '#', '*' and ':' light up at night. */
#define ROWS 6
#define KINDS 3
static const char *const town[NERAS][KINDS][ROWS] = {
    [FIRES] = {
        { "   /\\     ", "  /~~\\  * ", " /_/\\_\\/^\\" },
        { "  /\\  /\\ ", " /~~\\/~~\\", "/_/\\/_/\\_\\" },
        { "   )    ", "  (*)  /\\", " /^^^\\/_~\\" },
    },
    [VILLAGES] = {
        { "  ___   _ ", " /^^^\\_/^\\", " |[]| |_*|" },
        { "    __    ", "   /^^\\   ", "vVvv[*]vVv" },
        { " _    __  ", "/^\\  /^^\\ ", "|*|==|[]| " },
    },
    [TEMPLES] = {
        { "    /\\    ", "  _/~~\\_  ", "  |||*||  ", " _||||||_ " },
        { "    /\\    ", "   /--\\   ", "  /----\\  ", " /---*--\\ " },
        { "   \\o/    ", "    |  __ ", "  __|_|::|", " |____|*_|" },
    },
    [CASTLES] = {
        { " _     _  ", "|^|_^_|^| ", "|:|~_~|:| ", "|_|_n_|_| " },
        { "   +      ", "  /\\      ", " |::|___  ", " |[]|_*_| " },
        { "  \\ /     ", "   X   _  ", "  /~\\ /^\\ ", " /_:_\\|*| " },
    },
    [STEAM] = {
        { "  _   _   ", " | | | |  ", "_|_|_|_|_ ", "|#~#~#~#| " },
        { "  _  _  _ ", " / \\/ \\/ \\", " |#||*||#|", " |_||_||_|" },
        { "    __    ", "   |::|   ", " __|__|__ ", "|#_#||#_#|" },
    },
    [MODERN] = {
        { "    _|_   ", " __|#:#|  ", "|#:|:#:|_ ", "|:#|#:#|#|", "|#:|:##|:|", "|_#|#:_|_|" },
        { "     |    ", "  ___|__  ", " |:#:#:#| ", " |#::#:#| ", " |:#:##:| ", " |_#__#_| " },
        { "    ^     ", "    |  __ ", "   -+-|#:|", "    | |:#|", "   /|\\|#:|", "  /_|_\\_#|" },
    },
    [FUTURE] = {
        { "   ____   ", "  /::::\\  ", " /::*:::\\ ", "|::::::::|" },
        { "    |     ", "   /:\\    ", " --(#)--  ", "   |:|    ", "   |#| _  ", "  /_:_(:) " },
        { "    ^     ", "   /~\\    ", "   |*|  | ", "   |~|==| ", "  /|_|\\ | ", " /_^^^_\\| " },
    },
};
static const uint8_t town_colour[NERAS][KINDS] = {
    { 0 }, { 137, 173, 137 }, { 179, 143, 137 }, { 223, 180, 187 }, { 246, 181, 173 },
    { 131, 167, 138 }, { 110, 103, 146 }, { 80, 123, 159 },
};

/* What carries trade, over land and over water. Bottom row last. */
static const char *const cart[NERAS][2] = {
    { "  __/'", "\"||||"  }, { "  o_o ", " /|/| " }, { "  __  ", "=(__)o>" }, { " _nn_ ,", "=o__o=/^" },
    { " ,-., ,", "(o__o)=/^" }, { "_ _  _  n", "[]-[]-[]=o>" }, { " ____ _", "[####]o|" }, { "  ____ ", "<=::::=>" },
};
static const char *const ship[NERAS][2] = {
    { "    __ .", "\\_/___o)" }, { "  o/  ", "[===] " }, { "  |>  ", "\\__|_/" }, { "  |)|) ", "\\_ooo_/" },
    { " |)|)|)  ", "\\_o_o_o_/" }, { "   ||   ", "\\__::::_/" }, { " [#][#][#]_", "\\_________/" }, { "  /::\\__ ", " <=/==/=>" },
};
static const char *const flyer[NERAS] = { "v", "v", "v", "()", "(_)", "=(===)>", "--=>", "A" };

static float light;             /* 0 = night, 1 = day */

static void art(Canvas *c, const char *const *rows, int n, int left, int bottom, uint8_t colour, int hide, int id)
{
    for (int i = 0; i < n; i++)
        for (int k = 0; rows[i] && rows[i][k]; k++) {
            char ch = rows[i][k];
            int  up = n - 1 - i;
            if (ch == ' ' || up < 0)
                continue;
            if (hide > 0 && (int)(hash(k + id, up) * 100) < hide) {
                if (up == 0)
                    put(c, left + k, bottom, '.', 240);         /* rubble */
                continue;
            }
            bool lamp = ch == '#' || ch == '*' || ch == ':';
            bool on = lamp && hide == 0 && light < 0.6f && hash(k + id, up + 50) < 0.7f;
            put(c, left + k, bottom - up, ch == '~' ? ' ' : ch, on ? 221 : hide ? 243 : colour);
        }
}

static void draw_sky(Canvas *c)
{
    for (int i = 0; i < world.w * world.h / 60; i++) {
        int x = wrap((int)(hash(i, 1) * 5000) - (int)(world.clock * 0.35f), world.w);
        int y = (int)(hash(i, 2) * (float)world.h * 0.7f);
        if (light < 0.75f || y < world.h / 5)               /* the air is thin up there */
            put(c, x, y, fmodf(world.clock + (float)i * 7, 40) < 0.4f ? '*' : '.', light < 0.4f && i % 3 == 0 ? 250 : 240);
    }
    static const char *const sun[] = { " \\ | / ", "-- O --", " / | \\ " }, *const moon[] = { "  _..  ", " ( ` ) ", "  `-'  " };
    bool  up = world.day < 0.6f;
    float t = up ? world.day / 0.6f : (world.day - 0.6f) / 0.4f;
    int   x = (int)(t * (float)(world.w + 14)) - 7, y = (int)((float)world.h * (0.45f - 0.38f * sinf(t * 3.1416f)));
    for (int i = 0; i < 3; i++)
        for (int k = 0; k < 7; k++) {
            char ch = (up ? sun : moon)[i][k];
            if (ch != ' ')
                put(c, x - 3 + k, y - 1 + i, ch, up ? 226 : 230);
        }
    for (int i = 0; i < 1 + world.w / 24; i++) {            /* clouds */
        int cx = wrap((int)(hash(i, 5) * 3000 + world.clock * (0.8f + hash(i, 6))), world.w + 16) - 12;
        int cy = 1 + (int)(hash(i, 7) * (float)world.h * 0.35f);
        put_str(c, cx + 2, cy, ".--.", 244);
        put_str(c, cx, cy + 1, "(______)", 244);
    }
}

static void draw_planet(Canvas *c, float heat)
{
    static const char *const relic[NERAS] = { "", "oO", "(_)", "|_|_|", "+--", "{*}=", "[#]\\", "(:)" };

    for (int x = 0; x < world.w; x++) {
        int at = world_place(x);
        int sea = cell(world_sea((float)x)), ground = cell(world_ground((float)x));

        for (int y = sea > 0 ? sea : 0; y < ground && y < world.h; y++) {
            int wave = (at * 13 + y * 29 + (int)(world.clock * 1.5f) * 7) % 11;
            bool ice = world.frost > 0.5f && y == sea;
            put(c, x, y, ice ? '=' : y == sea ? (wave % 3 ? '~' : '-') : wave < 2 ? '~' : ' ', ice ? 195 : y == sea ? 39 : 25);
        }
        for (int y = ground > 0 ? ground : 0; y < world.h; y++) {
            float h = hash(at, y - ground + 300);
            if (y == ground) {
                bool snow = hash(at, 9) < world.frost;
                bool wet = sea < ground;
                put(c, x, y, snow ? '*' : h < 0.35f ? '"' : h < 0.6f ? '\'' : h < 0.8f ? ',' : '_', snow ? 255 : wet ? 101 : 70);
            } else {
                /* The core glows with the CPU. */
                float deep = (float)(y - ground) / (float)(world.h - ground + 1);
                bool  glows = (float)(y + 1) > (float)world.h - 1 - heat * 6 + 2 * noise1((float)at / 6 + world.clock * 0.3f, 40);
                put(c, x, y, h < 0.10f ? '.' : h < 0.13f ? 'o' : h < 0.15f && glows ? '*' : glows && h < 0.4f ? '~' : ' ',
                    glows ? (h < 0.2f ? 214 : 160) : deep > 0.5f ? 94 : 130);
            }
        }
    }
    for (int k = 0; k < world.npast; k++)                   /* what earlier peoples left */
        for (int x = -6; x < world.w; x++) {
            int at = world_place(x);
            if (at % 9 != 4 * k % 9 || hash(at, world.past[k].seed) > 0.25f)
                continue;
            int y = cell(world_ground((float)x)) + 2 + 2 * k;
            put_str(c, x, y, relic[world.past[k].era], k % 2 ? 144 : 180);
        }
}

static void draw_towns(Canvas *c, float heat)
{
    for (int again = 0; again <= world.w / RING; again++)
        for (int i = 0; i < NPLOTS; i++) {
            const Plot *p = &world.plot[i];
            float x = world_middle(i, again);
            if (x < -PLOT || p->sea)
                continue;
            int left = cell(x) - 5, base = cell(world_ground(x)) - 1;
            for (int k = 0; k < 3; k++) {                   /* trees, until they are felled */
                int tx = left + 1 + k * 4;
                if (hash(i, 60 + k) > (p->era ? 0.15f : 0.75f))
                    continue;
                put(c, tx, base, '|', 94);
                put(c, tx, base - 1, hash(i, 70 + k) < 0.5f ? 'A' : '@', hash(i, 70 + k) < world.frost ? 255 : 28 + 6 * (k % 2));
            }
            if (p->era == 0)
                continue;
            const char *const *rows = town[p->era][p->id % KINDS];
            int n = 0;
            while (n < ROWS && rows[n])
                n++;
            if (p->done < 1) {                              /* built from the bottom up */
                int tall = clampi((int)(p->done * (float)(n + 1)), 0, n);
                art(c, rows + n - tall, tall, left, base, town_colour[p->era][p->id % KINDS], 0, p->id);
                for (int k = 0; k <= tall; k++)
                    put(c, left - 1, base - k, 'H', 178), put(c, left + 10, base - k, 'H', 178);
                put(c, left + rndi(10), base - tall, "+*x"[rndi(3)], 229);
                continue;
            }
            art(c, rows, n, left, base, town_colour[p->era][p->id % KINDS], (int)(p->ruin * 100), p->id);
            for (int k = 0; k < 3 && p->ruin <= 0; k++) {   /* smoke */
                float rise = fmodf(world.clock * 0.5f + (float)k / 3 + hash(i, 80), 1);
                if (hash(i, 81) < 0.25f + 0.75f * heat)
                    put(c, left + 3 + p->id % 4 + (int)(rise * 3), base - n - (int)(rise * 4), rise < 0.5f ? 'o' : '.', 242);
            }
        }
}

static void world_frame(Canvas *c, const Stats *s, float dt)
{
    world_step(s, dt);
    light = world_light();
    draw_sky(c);
    draw_planet(c, s->heat);
    draw_towns(c, s->heat);

    for (int i = 0; i < world.nwalkers; i++) {
        const Walker *k = &world.walker[i];
        float ground = world_ground(k->x);
        if (ground < world_sea(k->x))
            put(c, cell(k->x), cell(ground) - 1, k->id % 4 ? 'i' : '!', (uint8_t)(k->id % 3 ? 223 : 216));
    }
    for (int i = 0; i < MAX_TRADERS; i++) {
        const Trader *t = &world.trader[i];
        if (!t->alive)
            continue;
        float ground = world_ground(t->x), sea = world_sea(t->x);
        bool  afloat = sea < ground;
        int   era = world.fall >= 0 ? WILD : world.era;
        const char *const *rows = afloat ? ship[era] : cart[era];
        art(c, rows, 2, cell(t->x) - (int)strlen(rows[1]) / 2, cell(afloat ? sea : ground) - !afloat, afloat ? 252 : 215, 0, 0);
    }
    for (int i = 0; i < MAX_EXPLORERS; i++) {
        const Explorer *e = &world.explorer[i];
        if (!e->alive)
            continue;
        int x = cell(e->x), y = cell(e->y);
        if (e->era < TEMPLES) {
            put(c, x, y, fmodf(world.clock * 2.5f + (float)e->id, 1) < 0.5f ? 'v' : '-', 252);
        } else if (e->era == FUTURE) {
            put(c, x, y - 1, 'A', 255), put(c, x, y, 'H', 255);
            put(c, x, y + 1, rndi(2) ? 'V' : 'W', 214), put(c, x, y + 2, rndi(2) ? '*' : '\'', 208);
        } else {
            put_str(c, x, y, flyer[e->era], (uint8_t[]){ 215, 156, 229, 204 }[e->id % 4]);
            if (e->era < STEAM)
                put(c, x + 1, y + 1, 'u', 137);
        }
    }

    if (world.fall >= 0 && world.fall < 4 && world.ending == METEOR) {
        float t = world.fall / 4;
        for (int k = 0; k < 10; k++)
            put(c, (int)((float)world.w * (0.95f - 0.4f * t)) + 2 * k, (int)((float)world.h * 0.68f * t) - k,
                k == 0 ? '@' : k < 5 ? '*' : '.', k < 3 ? 231 : k < 6 ? 214 : 160);
    }
    if (world.flash > 0)
        for (int i = 0; i < c->w * c->h; i++)
            if (hash(i, (int)(world.clock * 10)) < world.flash)
                c->cells[i] = (Cell){ rndi(2) ? '*' : '#', world.flash > 0.6f ? 231 : 214, 0 };

    char line[128];
    int  x, y, n = world_caption(line, sizeof line);
    if (n > c->w)
        n = snprintf(line, sizeof line, "%s", world.name);
    roam(world.clock, 1, c->w, c->h, n, &x, &y);
    put_str(c, x, y, line, 250);
}

static void world_release(void)
{
}

const Theme theme_world = { 10, world_init, world_frame, world_release };
