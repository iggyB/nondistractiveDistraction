/* Runs every theme in windows of all shapes, under changing load, and with the themes
 * following each other as in a long run. Built with the sanitizers, which stop it at
 * the first memory error. Usage: stress [theme] */
#include <stdio.h>
#include <string.h>

#include "../src/help.h"
#include "../src/status.h"
#include "../src/theme.h"

static const struct { const char *name; const Theme *ascii, *unicode; } themes[] = {
    { "city", &theme_city, &uni_city },          { "mountains", &theme_mountains, &uni_mountains },
    { "shooter", &theme_shooter, &uni_shooter }, { "plasma", &theme_plasma, &uni_plasma },
    { "kart", &theme_kart, &uni_kart },          { "aquarium", &theme_aquarium, &uni_aquarium },
    { "world", &theme_world, &uni_world },
    { "dungeon", &theme_dungeon, &uni_dungeon },
    { "dream", &theme_dream, &uni_dream },
    { "station", &theme_station, &uni_station },
    { "volcano", &theme_volcano, &uni_volcano },
    { "desktop", &theme_desktop, &uni_desktop },
    { "earth", &theme_earth, &uni_earth },
    { "dna", &theme_dna, &uni_dna },
};
#define NTHEMES (sizeof themes / sizeof *themes)

static const int sizes[][2] = {
    { 80, 24 }, { 1, 1 }, { 2, 1 }, { 1, 9 }, { 7, 3 }, { 200, 50 }, { 33, 11 }, { 500, 2 },
    { 3, 120 }, { 20, 5 }, { 120, 40 },
};

static uint32_t seen;       /* so that every cell is really read */

static void play(const char *name, const Theme *t, bool unicode, int w, int h, int ncores, float seconds, float dt)
{
    float *core = calloc((size_t)ncores, sizeof *core);
    Canvas c = { w, h, malloc((size_t)(w * h) * sizeof(Cell)) };
    Stats  s = { .ncores = ncores, .core = core };

    for (float at = 0; at < seconds; at += dt) {
        /* Everything swings between none and full, each at its own pace. */
        #define SWING(rate) (0.5f - 0.5f * cosf(at * (rate) + 0.1f))
        s.cpu = SWING(0.9f), s.peak = clampf(s.cpu * 1.5f, 0, 1), s.heat = heat_of(s.cpu, s.peak);
        s.mem = SWING(0.7f), s.full = full_of(s.mem), s.down = SWING(1.1f), s.up = SWING(1.3f), s.disk = SWING(1.5f);
        s.rx = 1e9 * s.down, s.tx = 1e9 * s.up, s.io = 9e9 * s.disk;
        s.hour = fmodf(at * 3, 24);
        for (int i = 0; i < ncores; i++)
            core[i] = clampf(s.cpu * (i % 3 ? 1 : 1.5f), 0, 1);
        if (at == 0)
            t->init(w, h, &s);
        for (int i = 0; i < w * h; i++)
            c.cells[i] = (Cell){ ' ', 0, 0 };
        t->frame(&c, &s, dt);
        draw_status(&c, &s, at * 9, unicode);
        if (fmodf(at, 4) < 1 && !draw_help(&c, name, &s, at * 9, unicode)) {
            printf("no explanation of %s in src/help.c\n", name);
            exit(1);
        }
        for (int i = 0; i < w * h; i++) {
            Cell p = c.cells[i];
            seen += p.ch + p.fg + p.bg;
            if (p.ch < 32 || p.ch > 0xffff || (!unicode && (p.ch > 126 || (p.fg | p.bg) > 255))) {
                printf("bad character %x, colours %x %x\n", p.ch, p.fg, p.bg);
                exit(1);
            }
        }
    }
    free(c.cells);
    free(core);
}

int main(int argc, char **argv)
{
    static const int cores[] = { 1, 24, 300 };

    rnd_seed(4321);
    for (size_t i = 0; i < NTHEMES; i++) {
        if (argc > 1 && strcmp(argv[1], themes[i].name) != 0)
            continue;
        for (int u = 0; u < 2; u++) {
            const Theme *t = u ? themes[i].unicode : themes[i].ascii;
            const Theme *other = u ? themes[(i + 1) % NTHEMES].unicode : themes[(i + 1) % NTHEMES].ascii;
            for (size_t z = 0; z < sizeof sizes / sizeof *sizes; z++) {     /* resizes */
                int w = sizes[z][0], h = sizes[z][1];
                play(themes[i].name, t, u, w, h, cores[z % 3], 12, 1.0f / (float)t->fps);
                play(themes[i].name, t, u, w, h, cores[(z + 1) % 3], 40, 1);                /* unseen */
            }
            t->release();                                                   /* theme changes */
            play(themes[(i + 1) % NTHEMES].name, other, u, 90, 30, 24, 1, 0.1f);
            other->release();
            play(themes[i].name, t, u, 100, 30, 24, 60, 0.1f);
            t->release();
        }
        printf("ok   %s: %zu window sizes, idle to full load, and theme changes\n",
               themes[i].name, sizeof sizes / sizeof *sizes);
    }
    return seen == 1;
}
