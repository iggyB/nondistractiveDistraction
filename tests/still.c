/* Simulates several minutes of every theme and fails if any visible element stays
 * put for too long. Usage: still [theme], or still help for the panels that explain them. */
#include <stdio.h>
#include <string.h>

#include "../src/help.h"
#include "../src/status.h"
#include "../src/theme.h"

#define MINUTES 5
#define LIMIT 30            /* seconds an element may stay the same */
#define HELP_LIMIT 45       /* the panels: they rest for reading, and close after two minutes */
#define HELP_CHANCE 5       /* cells there that may meet the same letter again after each move */
#define NCORES 24

static const struct { const char *name; const Theme *theme; bool unicode; } themes[] = {
    { "city", &theme_city, false },           { "city", &uni_city, true },
    { "mountains", &theme_mountains, false }, { "mountains", &uni_mountains, true },
    { "shooter", &theme_shooter, false },     { "shooter", &uni_shooter, true },
    { "plasma", &theme_plasma, false },       { "plasma", &uni_plasma, true },
    { "kart", &theme_kart, false },           { "kart", &uni_kart, true },
    { "aquarium", &theme_aquarium, false },   { "aquarium", &uni_aquarium, true },
    { "world", &theme_world, false },         { "world", &uni_world, true },
    { "dungeon", &theme_dungeon, false }, { "dungeon", &uni_dungeon, true },
    { "dream", &theme_dream, false }, { "dream", &uni_dream, true },
    { "station", &theme_station, false }, { "station", &uni_station, true },
    { "volcano", &theme_volcano, false }, { "volcano", &uni_volcano, true },
    { "desktop", &theme_desktop, false }, { "desktop", &uni_desktop, true },
    { "earth", &theme_earth, false }, { "earth", &uni_earth, true },
    { "dna", &theme_dna, false }, { "dna", &uni_dna, true },
};
/* fps: 0 = the theme's own; 1 = the window does not have the focus. */
static const struct { const char *name; float cpu, mem, down, up, disk, hour; int fps; } loads[] = {
    { "idle, night", 0.01f, 0.3f, 0, 0, 0, 23, 0 },
    { "idle, day", 0.01f, 0.3f, 0, 0, 0, 13, 0 },
    { "busy", 0.60f, 0.8f, 0.6f, 0.5f, 0.5f, 23, 0 },
    { "unseen", 0.01f, 0.3f, 0, 0, 0, 23, 1 },
};
static const int sizes[][2] = { { 120, 40 }, { 80, 24 } };

static int apart(uint32_t a, uint32_t b)        /* largest channel difference */
{
    int most = 0;
    if (!(a & COLOUR_RGB) || !(b & COLOUR_RGB))
        return a == b ? 0 : 255;
    for (int s = 0; s <= 16; s += 8) {
        int d = abs((int)(a >> s & 0xff) - (int)(b >> s & 0xff));
        most = d > most ? d : most;
    }
    return most;
}

/* What the eye can pick out in a cell: a character, or an edge towards the cell to
 * the right or below. Each is timed on its own. An even area is none of these. */
enum { CHARACTER, RIGHT_EDGE, LOWER_EDGE, KINDS };

typedef struct { Cell self; uint32_t beside; int age; } Detail;

static bool look_at(const Canvas *c, int x, int y, int kind, Detail *d)
{
    const Cell *p = &c->cells[y * c->w + x];

    *d = (Detail){ .self = *p };
    if (kind == CHARACTER)
        return p->ch != ' ' && apart(p->fg, p->bg) > 24;
    if (kind == RIGHT_EDGE ? x + 1 >= c->w : y + 1 >= c->h)
        return false;
    d->beside = kind == RIGHT_EDGE ? p[1].bg : p[c->w].bg;
    return apart(p->bg, d->beside) > 32;
}

static bool same(const Detail *a, const Detail *b)
{
    return a->self.ch == b->self.ch && apart(a->self.fg, b->self.fg) < 10 &&
           apart(a->self.bg, b->self.bg) < 10 && apart(a->beside, b->beside) < 10;
}

static int check(int which, int load, int w, int h, bool help)
{
    const Theme *t = themes[which].theme;
    float  core[NCORES];
    Canvas c = { w, h, calloc((size_t)(w * h), sizeof(Cell)) };
    Detail *since = calloc((size_t)(w * h * KINDS), sizeof *since);
    int    *worst = calloc((size_t)(w * h), sizeof *worst);
    int    fps = loads[load].fps ? loads[load].fps : t->fps;
    float  dt = 1.0f / (float)fps;
    Stats  s = { .ncores = NCORES, .core = core, .cpu = loads[load].cpu, .peak = loads[load].cpu,
                 .mem = loads[load].mem, .down = loads[load].down,
                 .up = loads[load].up, .disk = loads[load].disk, .hour = loads[load].hour };

    s.heat = heat_of(s.cpu, s.peak);
    s.full = full_of(s.mem);
    s.rx = s.down > 0 ? pow(10, 3 + 6 * s.down) : 0;
    s.tx = s.up > 0 ? pow(10, 3 + 6 * s.up) : 0;
    s.io = s.disk > 0 ? pow(10, 3 + 6 * s.disk) : 0;
    for (int i = 0; i < NCORES; i++)
        core[i] = s.cpu;

    rnd_seed(12345);
    t->init(w, h, &s);
    for (int f = 0; f < MINUTES * 60 * fps; f++) {
        for (int i = 0; i < w * h; i++)
            c.cells[i] = (Cell){ ' ', 0, 0 };
        if (help) {
            draw_help(&c, themes[which].name, &s, (float)f * dt, themes[which].unicode);
        } else {
            t->frame(&c, &s, dt);
            draw_status(&c, &s, (float)f * dt, themes[which].unicode);
        }
        for (int i = 0; i < w * h * KINDS; i++) {
            int    at = i / KINDS;
            Detail now;
            bool   seen = look_at(&c, at % w, at / w, i % KINDS, &now);
            if (!seen || !same(&since[i], &now))
                since[i] = now;
            else if (++since[i].age > worst[at])
                worst[at] = since[i].age;
        }
    }

    int most = 0, at = 0, over = 0, limit = help ? HELP_LIMIT : LIMIT;
    for (int i = 0; i < w * h; i++) {
        if (worst[i] > most) {
            most = worst[i];
            at = i;
        }
        over += worst[i] > limit * fps;
    }
    bool bad = over > (help ? HELP_CHANCE : 0);
    printf("%-4s %-9s %-7s %-11s %3dx%d  longest still %3d s at column %d, row %d; %d cells over %d s\n",
           bad ? "FAIL" : "ok", themes[which].name, themes[which].unicode ? "unicode" : "ascii",
           help ? "help" : loads[load].name, w, h, most / fps, at % w, at / w, over, limit);
    fflush(stdout);
    free(c.cells), free(since), free(worst);
    return bad;
}

int main(int argc, char **argv)
{
    int failed = 0;
    for (size_t i = 0; i < sizeof themes / sizeof *themes; i++) {
        bool help = argc > 1 && strcmp(argv[1], "help") == 0;
        if (argc > 1 && !help && strcmp(argv[1], themes[i].name) != 0)
            continue;
        for (size_t k = 0; k < (help ? 1 : sizeof loads / sizeof *loads); k++)
            for (size_t z = 0; z < sizeof sizes / sizeof *sizes; z++)
                failed += check((int)i, (int)k, sizes[z][0], sizes[z][1], help);
    }
    return failed > 0;
}
