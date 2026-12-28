/* Draws the desktop for both themes; what differs is in the Skin. */
#include <string.h>

#include "desktop.h"
#include "noise.h"

#define TURN 6.2831853f

typedef uint32_t Rgb;                           /* 0xRRGGBB, for both skins */

static Canvas     *out;
static const Skin *skin;

/* The inside of the window being drawn. */
static struct { int x, y, w, h; Rgb paper, accent; } in;

static const Rgb ink[NKINDS] = {
    [PLAIN] = 0xc8ccd8, [KEYWORD] = 0xc586f0, [NAME] = 0x8cd0f8, [CALL] = 0xf0dc90, [STRING] = 0xa0d080, [NUMBER] = 0xf0a060,
    [COMMENT] = 0x687890, [PUNCT] = 0x98a0b4, [FAINT] = 0x5a6478, [GOOD] = 0x58e090, [BAD] = 0xff6464, [WARN] = 0xffc850,
    [ACCENT] = 0, [BRIGHT] = 0xffffff, [ADDED] = 0xc8f4d0, [REMOVED] = 0xf8ccc8, [QUOTED] = 0xe8e8f0, [CHOSEN] = 0x101018,
};
static const struct { Rgb paper, accent; } look[NAPPS] = {
    [EDITOR] = { 0x12141e, 0x50b8f0 }, [BUILD] = { 0x14131a, 0xf0b050 }, [MONITOR] = { 0x0e161c, 0x50e0c8 }, [TRAFFIC] = { 0x101626, 0x70a0ff },
    [CRACKER] = { 0x04120a, 0x40f088 }, [AGENT] = { 0x1a1716, 0xe08058 }, [SHELL] = { 0x181222, 0xd070e0 }, [HOLOGRAM] = { 0x060c1a, 0x40d8ff },
};

/* ---- Colours --------------------------------------------------------------------- */

static Rgb blend(Rgb a, Rgb b, float t)
{
    Rgb c = 0;
    t = clampf(t, 0, 1);
    for (int s = 0; s <= 16; s += 8)
        c |= (Rgb)lerpf((float)(a >> s & 255), (float)(b >> s & 255), t) << s;
    return c;
}

static uint32_t shown(Rgb c)                    /* as the terminal wants it */
{
    if (skin->fine)
        return COLOUR_RGB | c;
    int r = (int)(c >> 16 & 255), g = (int)(c >> 8 & 255), b = (int)(c & 255);
    return (uint32_t)(16 + 36 * ((r + 25) / 51) + 6 * ((g + 25) / 51) + (b + 25) / 51);
}

static uint32_t ground(Rgb c)                   /* the background of a window; none in ASCII */
{
    return skin->fine ? COLOUR_RGB | c : 0;
}

static Rgb heat_colour(float load)
{
    return load < 0.5f ? blend(0x40c888, 0xf0d050, load * 2) : blend(0xf0d050, 0xff5040, load * 2 - 1);
}

/* ---- Writing in the window ---------------------------------------------------------- */

static void cell_at(int x, int y, uint32_t ch, Rgb fg, uint32_t bg)
{
    if (x >= 0 && y >= 0 && x < in.w && y < in.h)
        put_bg(out, in.x + x, in.y + y, ch, shown(fg), bg);
}

static void write_at(int x, int y, uint32_t ch, Rgb fg) { cell_at(x, y, ch, fg, ground(in.paper)); }
static void sign_at(int x, int y, int glyph, Rgb fg) { write_at(x, y, skin->glyph[glyph], fg); }

static void letter_at(int x, int y, Letter l, bool lifted)
{
    Rgb      fg = l.kind == ACCENT ? in.accent : ink[l.kind];
    uint32_t bg = ground(lifted ? blend(in.paper, 0x8090b0, 0.14f) : in.paper);

    if (l.glyph == EYE)
        cell_at(x, y, skin->glyph[EYE], skin->fine ? 0x201010 : 0xffffff, skin->fine ? shown(in.accent) : 0);
    else if (l.kind == ADDED || l.kind == REMOVED)
        cell_at(x, y, skin->glyph[l.glyph], skin->fine ? fg : l.kind == ADDED ? 0x50d070 : 0xf05050, ground(l.kind == ADDED ? 0x1c4a2c : 0x5a2026));
    else if (l.kind == QUOTED)
        cell_at(x, y, skin->glyph[l.glyph], fg, ground(0x3a3840));
    else
        cell_at(x, y, skin->glyph[l.glyph], fg, bg);
}

static int word_at(int x, int y, int id, Rgb fg, uint32_t bg)
{
    uint8_t g[12];
    int     n = alien_word(id, g, 12);
    for (int i = 0; i < n; i++)
        cell_at(x + i, y, skin->glyph[g[i]], fg, bg);
    return x + n + 1;
}

static void number_at(int x, int y, int value, int digits, Rgb fg, uint32_t bg)
{
    for (int i = digits - 1; i >= 0; i--, value /= 10)
        cell_at(x + i, y, skin->glyph[DIGIT + value % 10], fg, bg);
}

static void meter(int x, int y, int w, float level, Rgb full)
{
    int on = (int)(clampf(level, 0, 1) * (float)w + 0.5f);
    for (int i = 0; i < w; i++)
        sign_at(x + i, y, i < on ? FULL : SHADE, blend(i < on ? full : 0x2c3448, i < on ? 0xffffff : 0x68748c, 0.45f * powf(0.5f + 0.5f * sinf((float)i * 0.22f - desktop.clock * 1.6f), 3)));
}

/* The newest lines, the last one on row `bottom`. Returns the column after it. */
static int text_at(const Window *w, int x, int top, int bottom, bool numbers)
{
    int gutter = numbers ? 6 : 0;
    for (int y = bottom, line = w->line; y >= top && line > w->line - LINES && line > 0; y--, line--) {
        const Letter *t = w->text[line % LINES];
        bool newest = line == w->line, lifted = newest && numbers;
        int  n = newest ? w->typed : COLUMNS;
        if (numbers) {
            number_at(x, y, line + w->id * 137, 4, newest ? 0xc0c8d8 : 0x454e62, ground(in.paper));
            for (int i = gutter; lifted && i < in.w - x; i++)
                cell_at(x + i, y, ' ', 0, ground(blend(in.paper, 0x8090b0, 0.14f)));
        }
        for (int i = 0; i < n && x + gutter + i < in.w; i++)
            if (t[i].glyph != BLANK || t[i].kind != PLAIN)
                letter_at(x + gutter + i, y, t[i], lifted);
    }
    return x + gutter + w->typed;
}

static void cursor_at(int x, int y)
{
    if (fmodf(desktop.clock, 0.9f) < 0.6f)
        sign_at(clampi(x, 0, in.w - 1), y, FULL, blend(in.accent, 0xffffff, 0.4f));
}

/* ---- Programs ------------------------------------------------------------------------- */

static void draw_editor(const Window *w)
{
    int  side = in.w >= 74 ? 19 : 0, top = in.h > 7, bottom = in.h - 1 - (in.h > 5), blocks = clampi(w->depth, 0, in.h / 4);
    Rgb  strip = blend(in.paper, 0x8090b0, 0.12f);

    for (int i = 0; top && i < in.w; i++)
        cell_at(i, 0, ' ', 0, ground(strip));
    for (int k = 0, x = 1; top && k < 4 && x < in.w - 10; k++) {
        bool open = k == w->id % 3;
        for (int i = -1; open && i < 10; i++)
            cell_at(x + i, 0, ' ', 0, ground(in.paper));
        x = word_at(x, 0, 12 + (w->id * 7 + k * 5) % 70, open ? 0xffffff : 0x707a90, ground(open ? in.paper : strip)) + 2;
    }
    for (int y = top; side && y < bottom + 1; y++) {            /* files */
        int  id = w->id * 3 + y, deep = (int)(hash(id, 3) * 2.99f);
        bool here = y == top + 1 + (w->line / 40 + w->id) % clampi(bottom - top, 1, 14);
        for (int i = 0; i < side - 1; i++)
            cell_at(i, y, ' ', 0, ground(here ? 0x2c3a58 : blend(in.paper, 0, 0.3f)));
        sign_at(side - 1, y, WALL_V, 0x343c50);
        if (here || hash(id, 5) < 0.86f)
            word_at(2 + 2 * deep, y, 12 + id * 13 % 70, here ? 0xffffff : deep ? 0x8a94aa : 0xb8c4e0, ground(here ? 0x2c3a58 : blend(in.paper, 0, 0.3f)));
    }
    int last = bottom - blocks, x = text_at(w, side, top, last, true);
    for (int k = 0; k < blocks; k++) {                          /* blocks that are still open */
        number_at(side, last + 1 + k, w->line + k + 1 + w->id * 137, 4, 0x454e62, ground(in.paper));
        sign_at(side + 6 + 4 * (w->depth - 1 - k), last + 1 + k, CLOSE_BLOCK, ink[PUNCT]);
    }
    cursor_at(x, last);

    /* Now and then it knows better. */
    float far = w->len ? (float)w->typed / (float)w->len : 0;
    if (hash(w->line, w->id) < 0.4f && far > 0.35f && far < 0.8f && last > top + 6)
        for (int k = 0; k < 5; k++) {
            Rgb box = k == 1 ? 0x35558c : 0x262c40;
            for (int i = 0; i < 16; i++)
                cell_at(x + 1 + i, last - 5 + k, skin->fine ? ' ' : i == 0 || i == 15 ? '|' : ' ', 0x8090a8, ground(box));
            word_at(x + 3, last - 5 + k, 12 + (w->line * 7 + k * 11) % 70, k == 1 ? 0xffffff : 0xa8b4cc, ground(box));
        }
    if (in.h > 5) {
        for (int i = 0; i < in.w; i++)
            cell_at(i, in.h - 1, ' ', 0, ground(0x24407a));
        word_at(1, in.h - 1, 82, 0xffffff, ground(0x24407a)), word_at(10, in.h - 1, 12 + w->id % 60, 0xb0c4ec, ground(0x24407a));
        number_at(in.w - 11, in.h - 1, w->line + w->id * 137, 5, 0xe0e8ff, ground(0x24407a));
        number_at(in.w - 4, in.h - 1, w->typed, 3, 0xe0e8ff, ground(0x24407a));
    }
}

static void draw_build(const Window *w)
{
    text_at(w, 1, 0, in.h - 1 - 2 * (in.h > 5), false);
    if (in.h <= 5)
        return;
    float done = w->total ? (float)w->done / (float)w->total : 0;
    meter(1, in.h - 1, in.w - 7, done, blend(in.accent, 0x50e080, done));
    number_at(in.w - 5, in.h - 1, (int)(done * 100), 3, 0xffffff, ground(in.paper));
    sign_at(in.w - 2, in.h - 1, OPERATOR + 11, in.accent);
}

/* A column of the given height in eighths of a cell, from row `base` up. */
static void column(int x, int base, int high, float level, Rgb c)
{
    int eighths = clampi((int)(level * (float)high * 8 + 0.5f), 1, high * 8);
    for (int k = 0; k < high; k++) {
        int fill = clampi(eighths - 8 * k, 0, 8);
        if (fill)
            write_at(x, base - k, skin->bar[fill - 1], blend(c, 0xffffff, 0.25f * (float)k / (float)high));
    }
}

static void draw_monitor(const Window *w, const Stats *s)
{
    int cores = clampi(s->ncores, 1, 512), high = clampi(in.h / 3, 1, 7), groups = clampi(cores, 1, clampi(in.w - 2, 1, 512));
    int wide = clampi((in.w - 2) / groups, 1, 8);

    for (int k = 0; k < groups; k++) {                          /* every core, for real */
        float load = 0;
        int   from = k * cores / groups, to = clampi((k + 1) * cores / groups, from + 1, cores);
        for (int i = from; i < to; i++)
            load = fmaxf(load, s->core ? s->core[i] : 0);
        for (int i = 0; i < clampi(wide - 1, 1, 8); i++)
            column(1 + k * wide + i, high - 1, high, load, heat_colour(load));
        if (in.h > 8 && wide > 1)
            sign_at(1 + k * wide, high, DIGIT + k % 10, 0x4c586c);
    }
    int y = high + (in.h > 8);
    word_at(1, y, 84, in.accent, ground(in.paper));
    meter(9, y, in.w - 16, s->mem, blend(0x50a0f0, 0xf06080, s->mem));
    number_at(in.w - 5, y, (int)(s->mem * 100), 3, 0xffffff, ground(in.paper)), sign_at(in.w - 2, y, OPERATOR + 11, in.accent);
    y++;
    uint32_t head = skin->fine ? shown(blend(in.accent, 0, 0.35f)) : 0;
    for (int i = 0; i < in.w; i++)
        cell_at(i, y, ' ', 0, head);
    word_at(1, y, 13, 0xffffff, head), word_at(14, y, 14, 0xffffff, head), word_at(24, y, 15, 0xffffff, head);
    text_at(w, 1, y + 1, in.h - 1, false);
}

static void draw_traffic(const Stats *s)
{
    int up = clampi((in.h - 1) / 2, 1, 40), down = clampi(in.h - 1 - up, 0, 40), axis = up;

    for (int x = 0; x < in.w; x++) {
        int   k = desktop.sample - (in.w - 1 - x), at = wrap(k, HISTORY);
        float sent = x > in.w - HISTORY ? desktop.up[at] : 0, got = x > in.w - HISTORY ? desktop.down[at] : 0;
        float ripple = 0.5f + 0.5f * sinf((float)(k + HISTORY) * 0.5f) * sinf((float)(k + HISTORY) * 0.13f);
        if (sent > 0)
            column(x, axis - 1, up, sent * (0.90f + 0.1f * ripple), blend(0xc85830, 0xffa870, ripple));
        for (int j = 0; j < down && got > 0; j++) {             /* hanging from the axis */
            int fill = clampi((int)(got * (0.90f + 0.1f * ripple) * (float)down * 8 + 0.5f) - 8 * j, 0, 8);
            Rgb c = blend(blend(0x2058c0, 0x50a8ff, ripple), 0x70e0ff, 0.6f * (float)j / (float)down);
            if (fill == 8)
                write_at(x, axis + 1 + j, skin->bar[7], c);
            else if (fill && skin->fine)
                cell_at(x, axis + 1 + j, skin->bar[7 - fill], in.paper, shown(c));
            else if (fill)
                write_at(x, axis + 1 + j, '\'', c);
        }
        bool tick = (desktop.sample + x) % 8 == 0;
        sign_at(x, axis, tick ? PLUS : (desktop.sample + x) % 8 % 3 ? WALL_H : MINUS, tick ? 0x90a4cc : 0x4a5674);
    }
    uint32_t bg = ground(in.paper);
    sign_at(1, 0, ARROW_OUT, 0xf08050), number_at(3, 0, (int)clampf((float)(s->tx / 1024), 0, 9999999), 7, 0xffd0b0, bg);
    if (in.h > 3)
        sign_at(1, in.h - 1, ARROW_IN, 0x50a8ff), number_at(3, in.h - 1, (int)clampf((float)(s->rx / 1024), 0, 9999999), 7, 0xb0dcff, bg);
}

static void draw_cracker(const Window *w)
{
    int  top = in.h > 9 ? 5 : in.h > 5 ? 2 : 0, step = in.w >= LOCKS * 4 + 2 ? 4 : in.w >= LOCKS * 3 ? 3 : 2, x0 = (in.w - LOCKS * step) / 2;
    int  row = top == 5 ? 1 : 0, spin = (int)(desktop.clock * 14);
    bool open = w->locked >= LOCKS;

    text_at(w, 1, top, in.h - 1, false);
    for (int k = 0; top && k < LOCKS; k++) {
        bool held = k < w->locked;
        int  glyph = LETTER + (int)(hash(k, held ? w->id * 50 : spin + 999 * k) * 39.99f);
        Rgb  c = held ? (open && spin / 4 % 2 ? 0xffffff : 0x60ffa0) : 0xb04040;
        uint32_t bg = held && skin->fine ? shown(open ? 0x1c8048 : 0x0e4a2a) : ground(in.paper);
        if (step >= 3)
            cell_at(x0 + k * step, row, skin->fine ? ' ' : '[', c, bg), cell_at(x0 + k * step + 2, row, skin->fine ? ' ' : ']', c, bg);
        cell_at(x0 + k * step + (step >= 3), row, skin->glyph[glyph], c, bg);
    }
    if (top == 5) {
        if (open && spin / 5 % 2) {
            uint32_t bg = skin->fine ? shown(0x40f088) : 0;
            for (int i = 0; i < 26; i++)
                cell_at(in.w / 2 - 13 + i, 3, skin->fine ? ' ' : '=', 0x40f088, bg);
            word_at(word_at(in.w / 2 - 8, 3, 21, skin->fine ? 0x04120a : 0xffffff, bg), 3, 37, skin->fine ? 0x04120a : 0xffffff, bg);
        } else
            meter(x0, 3, LOCKS * step - 1, (float)w->locked / LOCKS, 0x40f088);
    }
}

static void draw_agent(const Window *w)
{
    bool roomy = in.h > 9;
    int  box = roomy ? in.h - 4 : in.h - 1, last = box - 1 - 2 * roomy;

    text_at(w, 1, 0, w->stage == ASKED ? last + roomy : last - !roomy, false);
    if (w->stage != ASKED) {
        uint8_t g[12];
        int     y = box - 1 - roomy, n = alien_word(12 + (w->line / 5 + w->id) % 70, g, 12), glint = (int)(desktop.clock * 9) % 16;
        write_at(1, y, skin->spinner[(int)(desktop.clock * 7) % 6], in.accent);
        for (int i = 0; i < n; i++)
            sign_at(3 + i, y, g[i], blend(in.accent, 0xffffff, abs(i - glint) < 2 ? 0.6f : 0));
        for (int i = 0; i < 3; i++)
            sign_at(3 + n + i, y, OPERATOR + 8, in.accent);
        sign_at(7 + n, y, OPEN_CALL, ink[FAINT]), number_at(8 + n, y, (int)w->age, 3, ink[FAINT], ground(in.paper));
        sign_at(12 + n, y, ARROW_IN, ink[FAINT]), number_at(14 + n, y, (int)(w->age * 37) % 100000, 5, ink[FAINT], ground(in.paper)), sign_at(19 + n, y, CLOSE_CALL, ink[FAINT]);
    }
    if (roomy) {
        Rgb edge = blend(0x5c5650, in.accent, 0.25f + 0.25f * sinf(desktop.clock * 0.8f));
        for (int x = 1; x < in.w - 1; x++) {
            sign_at(x, box, x == 1 ? CORNER_1 : x == in.w - 2 ? CORNER_2 : WALL_H, edge);
            sign_at(x, box + 2, x == 1 ? CORNER_3 : x == in.w - 2 ? CORNER_4 : WALL_H, edge);
        }
        sign_at(1, box + 1, WALL_V, edge), sign_at(in.w - 2, box + 1, WALL_V, edge);
        word_at(word_at(3, box + 3, 16, 0x6c6660, ground(in.paper)), box + 3, 17, 0x6c6660, ground(in.paper));
        sign_at(in.w - 12, box + 3, TRIANGLE, 0xb080f0), word_at(in.w - 10, box + 3, 6, 0xb080f0, ground(in.paper));
    }
    int x = roomy ? 3 : 1, y = roomy ? box + 1 : box;
    sign_at(x, y, PROMPT, 0xd8d4d0);
    for (int i = 0; i < w->input_typed && x + 2 + i < in.w - 3; i++)
        letter_at(x + 2 + i, y, w->input[i], false);
    cursor_at(clampi(x + 2 + w->input_typed, 0, in.w - 3), y);
}

/* ---- The hologram ------------------------------------------------------------------------- */

typedef struct { float x, y, z; } Point;

static uint8_t dots[120][400];
static float   nearness[120][400];

static void plot(float x, float y, float z)             /* -1..1 each */
{
    float size = 0.46f * fminf((float)in.w, 2 * (float)in.h), scale = size / (1.9f - 0.5f * z);
    float u = (float)in.w / 2 + 1.7f * x * scale, v = (float)in.h / 2 - 1.7f * y * scale / 2;
    int   cx = cell(u), cy = cell(v);
    if (cx < 0 || cy < 0 || cx >= in.w || cy >= in.h || cx >= 400 || cy >= 120)
        return;
    static const uint8_t bit[4][2] = { { 1, 8 }, { 2, 16 }, { 4, 32 }, { 64, 128 } };
    dots[cy][cx] |= bit[clampi((int)((v - (float)cy) * 4), 0, 3)][clampi((int)((u - (float)cx) * 2), 0, 1)];
    nearness[cy][cx] = fmaxf(nearness[cy][cx], (z + 1) / 2);
}

static Point turned(Point p, float a, float b)
{
    float x = p.x * cosf(a) + p.z * sinf(a), z = p.z * cosf(a) - p.x * sinf(a);
    return (Point){ x, p.y * cosf(b) - z * sinf(b), z * cosf(b) + p.y * sinf(b) };
}

static void edge(Point a, Point b)
{
    int n = clampi((int)((float)in.w * 1.6f), 12, 200);
    for (int i = 0; i <= n; i++) {
        float t = (float)i / (float)n;
        plot(lerpf(a.x, b.x, t), lerpf(a.y, b.y, t), lerpf(a.z, b.z, t));
    }
}

static void draw_hologram(const Window *w)
{
    static float spin, last;
    float now = desktop.clock, gone = clampf(now - last, 0, 1.2f);
    int   model = (w->id + (int)(w->age / 14)) % 3;

    last = now;
    spin += gone * lerpf(0.5f, 3.2f, desktop.heat);
    for (int y = 0; y < in.h && y < 120; y++) {
        memset(dots[y], 0, sizeof dots[y]);
        memset(nearness[y], 0, sizeof nearness[y]);
    }
    float b = 0.5f + 0.3f * sinf(spin * 0.37f);
    if (model == 0) {                                           /* twenty faces, with a core */
        Point p[12];
        for (int i = 0; i < 12; i++) {
            float u = (i & 1 ? 1 : -1) * 0.5257f, v = (i & 2 ? 1 : -1) * 0.8507f;
            p[i] = i < 4 ? (Point){ u, v, 0 } : i < 8 ? (Point){ 0, u, v } : (Point){ v, 0, u };
        }
        for (int i = 0; i < 12; i++)
            for (int k = 0; k < i; k++) {
                float dx = p[i].x - p[k].x, dy = p[i].y - p[k].y, dz = p[i].z - p[k].z;
                if (dx * dx + dy * dy + dz * dz < 1.2f) {
                    edge(turned(p[i], spin, b), turned(p[k], spin, b));
                    Point q = { p[i].x * 0.42f, p[i].y * 0.42f, p[i].z * 0.42f }, r = { p[k].x * 0.42f, p[k].y * 0.42f, p[k].z * 0.42f };
                    edge(turned(q, -1.7f * spin, b), turned(r, -1.7f * spin, b));
                }
            }
    } else if (model == 1) {                                    /* a knot */
        for (int i = 0; i < 1500; i++) {
            float a = (float)i / 1500 * 2 * TURN, r = 0.62f + 0.26f * cosf(1.5f * a), tube = (float)(i % 6) / 6 * TURN;
            Point p = { r * cosf(a) + 0.07f * cosf(tube), 0.42f * sinf(1.5f * a) + 0.07f * sinf(tube), r * sinf(a) };
            p = turned(p, spin, b);
            plot(p.x, p.y, p.z);
        }
    } else {                                                    /* a cube through its fourth side */
        Point p[16];
        for (int i = 0; i < 16; i++) {
            float x = i & 1 ? 1 : -1, y = i & 2 ? 1 : -1, z = i & 4 ? 1 : -1, q = i & 8 ? 1 : -1;
            float x2 = x * cosf(spin * 0.6f) - q * sinf(spin * 0.6f), q2 = x * sinf(spin * 0.6f) + q * cosf(spin * 0.6f), k = 0.95f / (2.6f - q2);
            p[i] = turned((Point){ x2 * k, y * k, z * k }, spin * 0.5f, b);
        }
        for (int i = 0; i < 16; i++)
            for (int k = 1; k < 16; k *= 2)
                if (!(i & k))
                    edge(p[i], p[i | k]);
    }
    for (int y = 0; y < in.h && y < 120; y++)
        for (int x = 0; x < in.w && x < 400; x++)
            if (dots[y][x]) {
                float n = nearness[y][x];
                write_at(x, y, skin->fine ? 0x2800u + dots[y][x] : (uint32_t)".:+*#"[clampi((int)(n * 5), 0, 4)], blend(0x144a80, blend(in.accent, 0xffffff, 0.4f), n));
            }
    uint32_t bg = ground(in.paper);
    for (int k = 0; k < 4 && k < in.h - 1; k++) {               /* readings */
        word_at(1, k, 40 + w->id % 9 + k, 0x3c7ca8, bg);
        number_at(in.w - 6, in.h - 1 - k, (int)(spin * (float)(311 + 170 * k)) % 10000, 4, 0x3c7ca8, bg);
    }
}

/* ---- Frames, bar and pointer ------------------------------------------------------------------ */

static void draw_window(const Window *w, const Stats *s, bool focused)
{
    int x0 = cell(w->x + 0.5f), y0 = cell(w->y + 0.5f), x1 = cell(w->x + w->w + 0.5f) - 1, y1 = cell(w->y + w->h + 0.5f) - 1, wide = x1 - x0, high = y1 - y0;
    Rgb accent = look[w->app].accent, paper = look[w->app].paper;

    if (wide < 1 || high < 0)
        return;
    if (skin->fine && (w->floating || w->state != SHOWN))       /* a shadow */
        for (int y = y0 + 1; y <= y1 + 1; y++)
            for (int x = x0 + 2; x <= x1 + 2; x++)
                if ((x > x1 || y > y1) && x >= 0 && y >= 0 && x < out->w && y < out->h) {
                    Cell *p = &out->cells[y * out->w + x];
                    p->fg = COLOUR_RGB | blend(p->fg & 0xffffff, 0, 0.6f), p->bg = COLOUR_RGB | blend(p->bg & 0xffffff, 0, 0.6f);
                }
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) {
            bool side = x == x0 || x == x1, end = y == y0 || y == y1;
            if (!side && !end) {
                put_bg(out, x, y, ' ', 0, ground(paper));
                continue;
            }
            /* Light runs around the window that has the keyboard. */
            float at = (float)(y == y0 ? x - x0 : x == x1 ? wide + 2 * (y - y0) : y == y1 ? 2 * wide + 2 * high - (x - x0) : 2 * wide + 4 * high - 2 * (y - y0));
            float wave = 0.5f + 0.5f * sinf(at / (float)(2 * wide + 4 * high + 1) * 2 * TURN - desktop.clock * (focused ? 2.4f : 0.7f));
            Rgb   c = focused ? blend(accent, blend(0xff60c0, 0xffffff, 0.3f), wave) : blend(0x343c52, blend(accent, 0x343c52, 0.55f), wave);
            int   g = !side ? WALL_H : !end ? WALL_V : y == y0 ? (x == x0 ? CORNER_1 : CORNER_2) : x == x0 ? CORNER_3 : CORNER_4;
            put_bg(out, x, y, skin->glyph[g], shown(c), ground(paper));
        }

    in.x = x0, in.y = y0, in.w = wide + 1, in.h = high + 1, in.paper = paper, in.accent = accent;
    if (wide > 22) {                                            /* title and buttons */
        write_at(2, 0, ' ', 0);
        int x = word_at(3, 0, 12 + w->id * 17 % 70, focused ? 0xffffff : 0x8890a4, ground(paper));
        write_at(x - 1, 0, ' ', 0);
        for (int i = 0; i < 7; i++)
            write_at(wide - 8 + i, 0, ' ', 0);
        sign_at(wide - 7, 0, MINUS, 0xf0c050), sign_at(wide - 5, 0, BOX_OFF, 0x60d080), sign_at(wide - 3, 0, CROSS, 0xff6860);
    }
    in.x++, in.y++, in.w -= 2, in.h -= 2;
    if (in.w < 6 || in.h < 1)
        return;
    switch (w->app) {
    case EDITOR: draw_editor(w); break;
    case BUILD: draw_build(w); break;
    case MONITOR: draw_monitor(w, s); break;
    case TRAFFIC: draw_traffic(s); break;
    case CRACKER: draw_cracker(w); break;
    case AGENT: draw_agent(w); break;
    case HOLOGRAM: draw_hologram(w); break;
    default: cursor_at(text_at(w, 1, 0, in.h - 1, false), in.h - 1); break;
    }
}

static void draw_bar(const Stats *s)
{
    int  seconds = (int)(s->hour * 3600), y = cell(desktop.bar_y + 0.5f);
    Rgb  paper = 0x20263a;
    uint32_t bg = skin->fine ? shown(paper) : 0;

    in.x = (int)desktop.bar_x, in.y = y, in.w = desktop.bar_w, in.h = 1, in.paper = paper, in.accent = 0x60b0ff;
    for (int x = 0; x < in.w; x++)
        cell_at(x, 0, ' ', 0, bg);
    if (!skin->fine)
        write_at(0, 0, '[', 0x7080a0), write_at(in.w - 1, 0, ']', 0x7080a0);
    sign_at(2, 0, BULLET, blend(0x60b0ff, 0xff70c0, 0.5f + 0.5f * sinf(desktop.clock * 2)));
    for (int k = 0; k < 3; k++)                                 /* what the computer does */
        write_at(4 + k, 0, skin->bar[clampi((int)(8 * (k == 0 ? s->cpu : k == 1 ? s->mem : fmaxf(s->down, s->up))), 0, 7)], k == 0 ? heat_colour(s->cpu) : k == 1 ? 0x70a0ff : 0xe080e0);
    for (int i = 0; i < MAX_WINDOWS; i++) {
        const Window *w = &desktop.window[i];
        if (w->state == GONE)
            continue;
        bool     away = w->state == HIDDEN || w->state == SHRINKING, here = i == desktop.focus && !away;
        uint8_t  g[12];
        uint32_t paint = here && skin->fine ? shown(blend(paper, look[w->app].accent, 0.45f)) : bg;
        int      x = desktop_chip(i);
        alien_word(12 + w->id * 17 % 70, g, 12);
        for (int k = 0; k < 5; k++)
            cell_at(x + k, 0, k == 0 && !skin->fine ? (here ? '<' : ' ') : k == 4 && !skin->fine ? (here ? '>' : ' ') : k == 0 || k == 4 ? ' ' : skin->glyph[g[k - 1]],
                    away ? 0x566080 : here ? 0xffffff : look[w->app].accent, paint);
    }
    for (int k = 0; k < 3; k++) {                               /* the time, in their digits */
        int part = k == 0 ? seconds / 3600 % 24 : k == 1 ? seconds / 60 % 60 : seconds % 60;
        number_at(in.w - 10 + 3 * k, 0, part, 2, 0xe0e8ff, bg);
        if (k < 2)
            cell_at(in.w - 8 + 3 * k, 0, ':', 0x7080a0, bg);
    }
}

void desktop_draw(Canvas *c, const Stats *s, const Skin *with)
{
    int list[MAX_WINDOWS], n = desktop_stack(list);

    out = c;
    skin = with;
    for (int i = 0; i < n; i++)
        draw_window(&desktop.window[list[i]], s, list[i] == desktop.focus);
    draw_bar(s);

    int x = cell(desktop.mouse_x + 0.5f), y = cell(desktop.mouse_y + 0.5f);
    if (x < 0 || y < 0 || x >= c->w || y >= c->h)
        return;
    if (desktop.click < 0.35f)
        for (int k = -1; k <= 1; k += 2) {
            int r = 1 + (int)(desktop.click * 8);
            if (x + k * r >= 0 && x + k * r < c->w)
                c->cells[y * c->w + x + k * r].ch = '-', c->cells[y * c->w + x + k * r].fg = shown(0xffffff);
        }
    c->cells[y * c->w + x].ch = skin->pointer;
    c->cells[y * c->w + x].fg = shown(0xffffff);
}
