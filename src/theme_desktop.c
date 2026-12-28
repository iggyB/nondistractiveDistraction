/* ASCII desktop. See desktop.h for what drives it. */
#include "desktop.h"
#include "noise.h"

static const Skin skin = {
    .glyph = {
        [BLANK] = ' ',
        [LETTER] = '{', '}', '[', ']', '<', '>', '?', '!', '$', '%', '&', '@', '#', '^', '~', '=', '+', '*', ':', ';',
                   '|', '/', '\\', '%', '&', '$', '@', '#', '?', '^', '!', '~', '<', '>', '[', ']', '{', '}', '=', '*',
        [DIGIT] = '.', ':', ';', '!', '|', '^', '~', '"', '\'', '`',
        [OPERATOR] = '(', ')', '{', '}', ';', '=', '"', '/', '.', '^', '+', '*',
        [BULLET] = '*', [ELBOW] = '\\', [CHECK] = '+', [CROSS] = '*', [PROMPT] = '>', [PLUS] = '+', [MINUS] = '-',
        [FULL] = '#', [SHADE] = '.', [BOX_ON] = '#', [BOX_OFF] = '+', [WALL_V] = '|', [WALL_H] = '-',
        [CORNER_1] = '.', [CORNER_2] = '.', [CORNER_3] = '`', [CORNER_4] = '\'', [ARROW_IN] = '<', [ARROW_OUT] = '>',
        [TRIANGLE] = '>', [EYE] = 'o', [FOOT] = '"', [HORN_1] = '\\', [HORN_2] = '/',
    },
    .bar = { '.', '.', ':', '-', '=', '+', '*', '#' },
    .spinner = { '.', '+', '*', '#', '*', '+' },
    .pointer = '^',
};

static void ascii_desktop_init(int w, int h, const Stats *s)
{
    desktop_init(w, h, s);
}

static void desktop_frame(Canvas *c, const Stats *s, float dt)
{
    desktop_step(s, dt);
    for (int i = 0; i < c->w * c->h / 14; i++)          /* the wallpaper: a slow drift of dust */
        put(c, wrap(cell(hash(i, 1) * (float)c->w + desktop.clock * (0.3f + 0.6f * hash(i, 2))), c->w), (int)(hash(i, 3) * (float)c->h), i % 5 ? '.' : ':', (uint8_t)(17 + i % 4));
    desktop_draw(c, s, &skin);
}

static void desktop_release(void)
{
}

const Theme theme_desktop = { 15, ascii_desktop_init, desktop_frame, desktop_release };
