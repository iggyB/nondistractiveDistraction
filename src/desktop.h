/* The desktop behind both desktop themes: a window manager that never rests, and the
 * programs in its windows, written in a script nobody can read.
 *
 * CPU load is how fast everything is typed and moved around, memory in use is how many
 * windows are open, disk traffic is the compiler, download is the dump that scrolls by,
 * and upload is how fast locks are picked. The meters show the real numbers. */
#ifndef DESKTOP_H
#define DESKTOP_H

#include "theme.h"

#define MAX_WINDOWS 9
#define LINES 100                   /* remembered per window */
#define COLUMNS 132
#define HISTORY 256                 /* samples for the graphs, five a second */
#define LOCKS 12

/* What is written: letters, digits, operators and signs. How they look is up to a Skin. */
enum {
    BLANK, LETTER, DIGIT = LETTER + 40, OPERATOR = DIGIT + 10, SIGN = OPERATOR + 12,
    OPEN_CALL = OPERATOR, CLOSE_CALL, OPEN_BLOCK, CLOSE_BLOCK, STOP, ASSIGN, QUOTE, /* and five more */
    BULLET = SIGN, ELBOW, CHECK, CROSS, PROMPT, PLUS, MINUS, FULL, SHADE, BOX_ON, BOX_OFF, WALL_V, WALL_H,
    CORNER_1, CORNER_2, CORNER_3, CORNER_4, ARROW_IN, ARROW_OUT, TRIANGLE, EYE, FOOT, HORN_1, HORN_2, NGLYPHS
};
/* Colours. */
enum {
    PLAIN, KEYWORD, NAME, CALL, STRING, NUMBER, COMMENT, PUNCT, FAINT, GOOD, BAD, WARN, ACCENT, BRIGHT,
    ADDED, REMOVED, QUOTED, CHOSEN, NKINDS
};

enum { EDITOR, BUILD, MONITOR, TRAFFIC, CRACKER, AGENT, SHELL, HOLOGRAM, NAPPS };
enum { GONE, SHOWN, SHRINKING, HIDDEN, CLOSING };
enum { ASKED, THINKING, TELLING, WORKING, SUMMING_UP };     /* stages of the agent */

typedef struct { uint8_t glyph, kind; } Letter;

typedef struct {
    int    app, state, id;
    bool   floating, big;
    float  x, y, w, h;              /* now, and where it is going */
    float  to_x, to_y, to_w, to_h;
    float  raised, placed, age, due;
    Letter text[LINES][COLUMNS];
    int    line, len, typed;        /* the newest line: number, length, and how much is shown */
    int    depth, since;            /* editor: open blocks, lines since something happened */
    int    stage, left;             /* where in its script a program is */
    float  stage_age, wait;
    int    done, total;             /* build: progress */
    Letter input[64];               /* agent: what is typed at the prompt */
    int    input_len, input_typed;
    int    tasks;                   /* agent: done in this session */
    int    locked;                  /* cracker */
} Window;

typedef struct {
    int    w, h;
    float  clock, heat, full;
    Window window[MAX_WINDOWS];
    int    order[MAX_WINDOWS];      /* for tiling */
    int    focus;
    float  mouse_x, mouse_y, click; /* click: seconds since */
    float  bar_x, bar_y;            /* the task bar slides about */
    int    bar_w;
    float  down[HISTORY], up[HISTORY], cpu[HISTORY];
    int    sample;                  /* the newest one */
} Desktop;

extern Desktop desktop;

void desktop_init(int w, int h, const Stats *s);
void desktop_step(const Stats *s, float dt);
int  desktop_stack(int *list);      /* windows from back to front; returns how many */
int  desktop_chip(int window);      /* column of its button on the bar, from bar_x */

/* Words: the same number is always the same word. Returns the length. */
int  alien_word(int id, uint8_t *glyphs, int most);

/* ---- Drawing ---- */
typedef struct {
    bool     fine;                  /* Unicode: true colour and Braille dots */
    uint32_t glyph[NGLYPHS];
    uint32_t bar[8];                /* a column that fills from below */
    uint32_t spinner[6];
    uint32_t pointer;
} Skin;

void desktop_draw(Canvas *c, const Stats *s, const Skin *skin);

#endif
