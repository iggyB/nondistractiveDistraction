/* Terminal handling: raw mode, cell buffer, and output of changed cells only. */
#ifndef TERM_H
#define TERM_H

#include <stdbool.h>
#include <stdint.h>

/* A colour is an xterm 256-colour index, or 0xRRGGBB with COLOUR_RGB set.
 * As a background, 0 means the terminal's own background. */
#define COLOUR_RGB 0x1000000u

/* One character cell; ch is a Unicode code point one column wide. */
typedef struct {
    uint32_t ch, fg, bg;
} Cell;

typedef struct {
    int   w, h;
    Cell *cells;
} Canvas;

/* Draw one character; anything outside the screen is ignored. */
static inline void put_bg(Canvas *c, int x, int y, uint32_t ch, uint32_t fg, uint32_t bg)
{
    if (x < 0 || y < 0 || x >= c->w || y >= c->h)
        return;
    c->cells[y * c->w + x] = (Cell){ ch, fg, bg };
}

static inline void put(Canvas *c, int x, int y, char ch, uint8_t fg)
{
    put_bg(c, x, y, (unsigned char)ch, fg, 0);
}

static inline void put_str(Canvas *c, int x, int y, const char *s, uint8_t fg)
{
    for (; *s; s++, x++)
        put(c, x, y, *s, fg);
}

/* Whether the environment says that the terminal shows the Unicode version as it is
 * meant to be: in full colour, and with text in UTF-8. */
bool term_suits_unicode(void);

/* Enter screensaver mode. Terminals that can will report focus: ESC [ I when the
 * window gains it, ESC [ O when it loses it. Returns false (with a message) if not on a terminal.
 * sync: ask the terminal to show each frame in one go; use for large updates. */
bool term_open(bool sync);

/* Restore the terminal. Safe to call more than once. */
void term_close(void);

/* Re-read the window size and force a full redraw. */
void term_resize(void);

/* The canvas to draw the next frame on. */
Canvas *term_canvas(void);

/* Blank the canvas. */
void term_clear(void);

/* Send the differences since the last frame. Returns false if the terminal is gone. */
bool term_present(void);

#endif
