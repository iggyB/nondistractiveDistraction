/* ndd for the web page: the themes as they are in the terminal version, with the load
 * set by the visitor instead of read from /proc, and the cells handed to screen.js
 * instead of a terminal. Takes the place of main.c, term.c and stats.c. */
#include <emscripten.h>
#include <stdlib.h>
#include <string.h>

#include "../src/help.h"
#include "../src/status.h"
#include "../src/themes.h"

#define MAX_CORES 64
#define EASE_RATE 4.0f      /* as in stats.c */

static Canvas canvas;
static Stats  st;
static float  core[MAX_CORES];
static float  want[HELP_ROWS];          /* what the sliders say, 0..1 */
static double level[HELP_ROWS];         /* what is shown; follows the sliders */
static int    theme = -1, next_theme;   /* index into themes[] */
static bool   unicode, next_unicode;
static float  covered = 1, now, help_since;
static bool   show_status = true, show_help;

static const Theme *current(void)
{
    return unicode ? themes[theme].unicode : themes[theme].ascii;
}

void term_close(void) { }               /* for renew(), when memory runs out */

/* Bytes per second for a place on the log scale of stats.h. */
static double rate_of(double v)
{
    return v > 0.005 ? 1e3 * pow(10, 6 * v) : 200 * v;
}

static void update_stats(float dt)
{
    double k = 1 - exp(-dt * EASE_RATE);

    for (int i = 0; i < HELP_ROWS; i++)
        level[i] += (want[i] - level[i]) * k;

    /* Cores differ from each other, but all are idle at 0 and all are busy at 1. */
    float sum = 0, cpu = (float)level[CPU];
    st.peak = 0;
    for (int i = 0; i < st.ncores; i++) {
        float phase = now / (float)(5 + i % 7) + (float)i * 2.4f;
        core[i] = powf(cpu, exp2f(1.6f * sinf(phase)));
        sum += core[i];
        st.peak = fmaxf(st.peak, core[i]);
    }
    st.cpu = sum / (float)st.ncores;
    st.heat = heat_of(st.cpu, st.peak);
    st.mem = (float)level[MEMORY];
    st.full = full_of(st.mem);
    st.disk = (float)level[DISK];
    st.down = (float)level[DOWNLOAD];
    st.up = (float)level[UPLOAD];
    st.io = rate_of(level[DISK]);
    st.rx = rate_of(level[DOWNLOAD]);
    st.tx = rate_of(level[UPLOAD]);
}

EMSCRIPTEN_KEEPALIVE void web_open(uint32_t seed, int ncores)
{
    rnd_seed(seed);
    st.core = core;
    st.ncores = clampi(ncores, 1, MAX_CORES);
}

EMSCRIPTEN_KEEPALIVE void web_size(int w, int h)
{
    canvas.w = w;
    canvas.h = h;
    canvas.cells = renew(canvas.cells, (size_t)w * (size_t)h, sizeof(Cell));
    if (theme >= 0)
        current()->init(w, h, &st);
}

/* Fades over to another theme, unless nothing is shown yet. */
EMSCRIPTEN_KEEPALIVE void web_theme(int index, bool in_unicode)
{
    next_theme = clampi(index, 0, nthemes - 1);
    next_unicode = in_unicode;
}

EMSCRIPTEN_KEEPALIVE void web_load(int row, float v)
{
    if (row >= 0 && row < HELP_ROWS)
        want[row] = clampf(v, 0, 1);
}

EMSCRIPTEN_KEEPALIVE void web_show(bool status, bool help)
{
    if (help && !show_help)
        help_since = now;
    show_status = status;
    show_help = help;
}

/* Draws the next frame: w x h cells of three 32-bit numbers (character, colour,
 * background; see term.h). hour: time of day, 0..24. */
EMSCRIPTEN_KEEPALIVE const Cell *web_frame(float dt, float hour)
{
    bool leaving = theme != next_theme || unicode != next_unicode;

    now += dt;
    st.hour = hour;
    update_stats(dt);
    covered = clampf(covered + (leaving ? dt : -dt) / FADE_TIME, 0, 1);
    if (leaving && (covered >= 1 || theme < 0)) {
        if (theme >= 0)
            current()->release();
        theme = next_theme;
        unicode = next_unicode;
        current()->init(canvas.w, canvas.h, &st);
    }
    for (int i = 0; i < canvas.w * canvas.h; i++)
        canvas.cells[i] = (Cell){ ' ', 0, 0 };
    current()->frame(&canvas, &st, dt);
    if (covered > 0)
        cover(&canvas, covered, unicode);
    if (show_status)
        draw_status(&canvas, &st, now, unicode);
    if (show_help)
        draw_help(&canvas, themes[theme].name, &st, fmodf(now - help_since, HELP_SECONDS), unicode);
    return canvas.cells;
}

EMSCRIPTEN_KEEPALIVE int web_fps(void)
{
    return theme >= 0 ? current()->fps : 10;
}
