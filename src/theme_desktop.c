/* ASCII desktop. See desktop.h for what drives it. */
#include "desktop.h"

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
    desktop_draw(c, s, &skin);
}

static void desktop_release(void)
{
}

const Theme theme_desktop = { 15, ascii_desktop_init, desktop_frame, desktop_release };
