#include "desktop.h"

#include <string.h>

#include "noise.h"

Desktop desktop;
static float act_due, bar_due, sample_due;
static int   next_id = 1, layout, pending = -1, pending_window;
static float pending_age, bar_to;
static bool  bar_on_top;

enum { OPEN, CLOSE, MINIMISE, RESTORE, MAXIMISE, RETILE, PROMOTE, DETACH, DRAG, FOCUS };

#define WORDS 90                    /* the vocabulary: first keywords, then names */
#define KEYWORDS 12

/* ---- Language ---------------------------------------------------------------------- */

int alien_word(int id, uint8_t *glyphs, int most)
{
    int len = id < KEYWORDS ? 2 + (int)(hash(id, 1) * 3.99f) : 3 + (int)(hash(id, 1) * 6.99f);
    if (len > most)
        len = most;
    for (int i = 0; i < len; i++)
        glyphs[i] = (uint8_t)(LETTER + (int)(hash(id, i + 10) * 39.99f));
    return len;
}

static void new_line(Window *w)
{
    w->line++;
    w->len = 0;
    w->typed = 0;
    memset(w->text[w->line % LINES], 0, sizeof w->text[0]);
}

static void add(Window *w, int glyph, int kind)
{
    if (w->len < COLUMNS)
        w->text[w->line % LINES][w->len++] = (Letter){ (uint8_t)glyph, (uint8_t)kind };
}

static void gap(Window *w, int n)
{
    while (n-- > 0)
        add(w, BLANK, PLAIN);
}

static void word(Window *w, int id, int kind)
{
    uint8_t g[12];
    int     n = alien_word(id, g, 12);
    for (int i = 0; i < n; i++)
        add(w, g[i], kind);
}

static int name(void) { return KEYWORDS + rndi(WORDS - KEYWORDS); }

static void number(Window *w, int digits, int kind)
{
    for (int i = 0; i < digits; i++)
        add(w, DIGIT + rndi(10), kind);
}

static void path(Window *w, int kind)
{
    for (int n = 1 + rndi(3); n > 0; n--) {
        word(w, name(), kind);
        add(w, n > 1 ? OPERATOR + 7 : OPERATOR + 8, FAINT);
    }
    word(w, rndi(4), kind);
}

static void sentence(Window *w, int words, int kind)
{
    for (int i = 0; i < words; i++) {
        word(w, rndi(4) ? name() : rndi(KEYWORDS), rndi(9) ? kind : ACCENT);
        gap(w, 1);
    }
}

static void all_at_once(Window *w) { w->typed = w->len; }

/* ---- Editor: code with a grammar ---------------------------------------------------- */

static void expression(Window *w, int deep)
{
    for (int n = 1 + rndi(3 - deep); n > 0; n--) {
        int r = rndi(10);
        if (r < 4)
            word(w, name(), NAME);
        else if (r < 6)
            number(w, 1 + rndi(4), NUMBER);
        else if (r < 7) {
            add(w, QUOTE, STRING);
            for (int k = 1 + rndi(2); k > 0; k--) {
                word(w, name(), STRING);
                if (k > 1)
                    gap(w, 1);
            }
            add(w, QUOTE, STRING);
        } else if (deep < 2) {
            word(w, name(), CALL);
            add(w, OPEN_CALL, PUNCT);
            expression(w, deep + 1);
            add(w, CLOSE_CALL, PUNCT);
        } else
            word(w, name(), NAME);
        if (n > 1) {
            gap(w, 1);
            add(w, OPERATOR + 9 + rndi(3), PUNCT);
            gap(w, 1);
        }
    }
}

static void code(Window *w)
{
    int r = rndi(100);

    new_line(w);
    w->since++;
    if (w->depth == 0) {
        if (w->since > 1 && r < 40) {           /* a blank line first */
            w->since = 0;
            return;
        }
        if (r < 25) {
            add(w, OPERATOR + 7, COMMENT), add(w, OPERATOR + 7, COMMENT), gap(w, 1);
            sentence(w, 3 + rndi(5), COMMENT);
            for (int i = 0; i < w->len; i++)
                w->text[w->line % LINES][i].kind = COMMENT;
        } else if (r < 40) {
            word(w, 0, KEYWORD), gap(w, 1), add(w, QUOTE, STRING), path(w, STRING), add(w, QUOTE, STRING);
        } else {
            word(w, 1 + rndi(3), KEYWORD), gap(w, 1), word(w, name(), CALL), add(w, OPEN_CALL, PUNCT);
            for (int n = rndi(4); n > 0; n--) {
                word(w, 4 + rndi(3), KEYWORD), gap(w, 1), word(w, name(), NAME);
                if (n > 1)
                    add(w, STOP, PUNCT), gap(w, 1);
            }
            add(w, CLOSE_CALL, PUNCT), gap(w, 1), add(w, OPEN_BLOCK, PUNCT);
            w->depth = 1;
            w->since = 0;
        }
        return;
    }
    if (w->since > 2 && r < 17 + 4 * w->depth) {
        w->depth--;
        w->since = w->depth ? 1 : 0;
        gap(w, 4 * w->depth);
        add(w, CLOSE_BLOCK, PUNCT);
        return;
    }
    gap(w, 4 * w->depth);
    if (r < 42 && w->depth < 4) {
        word(w, 7 + rndi(3), KEYWORD), gap(w, 1), add(w, OPEN_CALL, PUNCT);
        expression(w, 1);
        add(w, CLOSE_CALL, PUNCT), gap(w, 1), add(w, OPEN_BLOCK, PUNCT);
        w->depth++;
        w->since = 0;
    } else if (r < 50) {
        add(w, OPERATOR + 7, COMMENT), add(w, OPERATOR + 7, COMMENT), gap(w, 1);
        for (int n = 2 + rndi(4); n > 0; n--)
            word(w, name(), COMMENT), gap(w, 1);
    } else if (r < 57) {
        word(w, 10, KEYWORD), gap(w, 1), expression(w, 1), add(w, STOP, PUNCT);
    } else {
        if (rndi(3) == 0)
            word(w, 4 + rndi(3), KEYWORD), gap(w, 1);
        word(w, name(), NAME), gap(w, 1), add(w, ASSIGN, PUNCT), gap(w, 1);
        expression(w, 0);
        add(w, STOP, PUNCT);
    }
}

static void edit(Window *w, float dt)
{
    w->wait -= dt;
    if (w->wait > 0)
        return;
    w->due += dt * lerpf(7, 130, desktop.heat);
    for (int n = 0; w->due >= 1 && n < 400; n++) {
        w->due -= 1;
        if (w->typed < w->len) {
            w->typed++;
            while (w->typed < w->len && w->text[w->line % LINES][w->typed - 1].glyph == BLANK && w->text[w->line % LINES][w->typed].glyph == BLANK)
                w->typed++;                     /* the editor indents by itself */
            continue;
        }
        code(w);
        if (rndi(7) == 0) {                     /* time to think, or to paste something */
            w->wait = lerpf(1.2f, 0.15f, desktop.heat);
            for (int k = rndi(6); k > 0; k--)
                all_at_once(w), code(w);
            w->due = 0;
            return;
        }
    }
}

/* ---- Compiler ------------------------------------------------------------------------ */

static void compile(Window *w, float dt)
{
    if ((w->wait -= dt) > 0)
        return;
    w->due += dt * (lerpf(0.8f, 26, w->stage_age) + 3 * desktop.heat);
    for (int n = 0; w->due >= 1 && n < 60; n++) {
        w->due -= 1;
        new_line(w);
        if (w->left > 0) {                      /* the code a warning is about */
            gap(w, 4), number(w, 3, FAINT), gap(w, 1), add(w, WALL_V, FAINT), gap(w, 1 + 2 * rndi(4));
            if (w->left == 1)
                for (int k = 3 + rndi(9); k > 0; k--)
                    add(w, OPERATOR + 9, WARN);
            else
                expression(w, 0);
            w->left--;
        } else if (w->done >= w->total) {
            bool good = rndi(5) > 0;
            add(w, good ? CHECK : CROSS, good ? GOOD : BAD), gap(w, 1);
            sentence(w, 2, good ? GOOD : BAD), number(w, 2, NUMBER), add(w, OPERATOR + 8, FAINT), number(w, 1, NUMBER);
            all_at_once(w);
            new_line(w);
            w->done = 0;
            w->total = 40 + rndi(90);
            w->wait = 1.4f;
            w->due = 0;
        } else if (rndi(16) == 0) {
            add(w, TRIANGLE, WARN), gap(w, 1), word(w, 11, WARN), gap(w, 1), path(w, PLAIN), gap(w, 1), sentence(w, 2, FAINT);
            w->left = 2 + rndi(2);
        } else {
            static const int tone[] = { GOOD, ACCENT, CALL };
            int kind = rndi(8) ? 0 : 1 + rndi(2);
            w->done++;
            gap(w, 2), word(w, 3 + kind * 2, tone[kind]), gap(w, 1), path(w, PLAIN), gap(w, 2), number(w, 1 + rndi(3), FAINT);
        }
        all_at_once(w);
    }
}

/* ---- Shell, dump and process list ------------------------------------------------------ */

static void shell(Window *w, float dt)
{
    if ((w->wait -= dt) > 0)
        return;
    if (w->typed < w->len) {
        w->due += dt * lerpf(8, 40, desktop.heat);
        for (; w->due >= 1 && w->typed < w->len; w->due -= 1)
            w->typed++;
        if (w->typed == w->len)
            w->wait = 0.4f, w->left = 3 + rndi(14), w->stage = rndi(3);
        return;
    }
    if (w->left > 0) {
        w->wait = lerpf(0.16f, 0.02f, desktop.heat);
        w->left--;
        new_line(w);
        if (w->stage == 0) {                    /* a listing */
            for (int k = 0; k < 9; k++)
                add(w, hash(k, w->line) < 0.6f ? LETTER + k % 3 : MINUS, FAINT);
            gap(w, 1), number(w, 1 + rndi(5), NUMBER);
            while (w->len < 18)
                gap(w, 1);
            word(w, name(), rndi(3) ? PLAIN : ACCENT), add(w, OPERATOR + 8, FAINT), word(w, rndi(4), PLAIN);
        } else if (w->stage == 1) {             /* a tree */
            int deep = rndi(4);
            for (int k = 0; k < deep; k++)
                add(w, WALL_V, FAINT), gap(w, 2);
            add(w, ELBOW, FAINT), gap(w, 1), word(w, name(), deep % 2 ? PLAIN : CALL);
        } else                                  /* columns */
            for (int k = 0; k < 6; k++) {
                word(w, name(), k % 3 == 0 ? STRING : PLAIN);
                while (w->len % 14)
                    gap(w, 1);
            }
        all_at_once(w);
        if (!w->left)
            w->wait = lerpf(2, 0.3f, desktop.heat);
        return;
    }
    new_line(w);
    word(w, 80 + w->id % 9, GOOD), gap(w, 1), add(w, PROMPT, ACCENT), gap(w, 1);
    w->typed = w->len;
    word(w, name(), BRIGHT);
    for (int n = rndi(3); n > 0; n--)
        gap(w, 1), add(w, MINUS, PUNCT), add(w, LETTER + rndi(40), PUNCT);
    gap(w, 1), path(w, STRING);
}

static void crack(Window *w, const Stats *s, float dt)
{
    w->due += dt * lerpf(1.0f, 26, s->down);
    for (int n = 0; w->due >= 1 && n < 60; n++) {
        bool out = s->up > 0 && rndf(0, 1) < s->up * 0.35f;
        w->due -= 1;
        new_line(w);
        number(w, 4, out ? WARN : FAINT), gap(w, 1), add(w, out ? ARROW_OUT : ARROW_IN, out ? WARN : GOOD), gap(w, 1);
        for (int k = 0; k < 38; k++) {
            int kind = rndi(14) == 0 ? BRIGHT : rndi(5) == 0 ? FAINT : GOOD;
            add(w, DIGIT + rndi(10), kind), add(w, DIGIT + rndi(10), kind);
            gap(w, k % 4 == 3 ? 2 : 1);
        }
        all_at_once(w);
    }
    w->stage_age += dt;
    if (w->locked < LOCKS) {
        w->wait -= dt * lerpf(0.4f, 5, s->up) * (1 + desktop.heat);
        if (w->wait <= 0)
            w->locked++, w->wait = rndf(0.5f, 1.4f), w->stage_age = 0;
    } else if (w->stage_age > 2.5f)
        w->locked = 0, w->id = next_id++, w->stage_age = 0;
}

static void processes(Window *w, float dt)
{
    int from = w->line;
    if ((w->due -= dt) > 0 && w->line >= 40)
        return;
    w->due = lerpf(0.9f, 0.25f, desktop.heat);
    for (int k = from >= 40 ? 6 : 40; k > 0; k--) {     /* a few rows change places and values */
        int keep = w->line;
        if (from >= 40)
            w->line = keep - (k > 3 ? rndi(40) : (w->stage = (w->stage + 1) % 40));
        else
            w->line++;
        memset(w->text[w->line % LINES], 0, sizeof w->text[0]);
        w->len = 0;
        number(w, 4, FAINT), gap(w, 1), word(w, 80 + rndi(9), ACCENT);
        while (w->len < 15)
            gap(w, 1);
        number(w, 1 + rndi(2), rndi(5) ? PLAIN : WARN), add(w, OPERATOR + 8, FAINT), number(w, 1, PLAIN);
        while (w->len < 23)
            gap(w, 1);
        word(w, name(), rndi(4) ? PLAIN : GOOD), gap(w, 1), path(w, FAINT);
        if (from >= 40)
            w->line = keep;
    }
    w->typed = COLUMNS;
}

/* ---- The agent ------------------------------------------------------------------------- */

static void greeting(Window *w)
{
    static const struct { uint8_t glyph[9]; } face[3] = {
        { { BLANK, HORN_1, BLANK, BLANK, BLANK, BLANK, BLANK, HORN_2, BLANK } },
        { { BLANK, FULL, EYE, FULL, EYE, FULL, EYE, FULL, BLANK } },
        { { BLANK, BLANK, FOOT, FULL, FULL, FULL, FOOT, BLANK, BLANK } },
    };
    for (int y = 0; y < 5; y++) {
        new_line(w);
        if (y == 0 || y == 4) {
            add(w, y ? CORNER_3 : CORNER_1, ACCENT);
            for (int i = 0; i < 38; i++)
                add(w, WALL_H, ACCENT);
            add(w, y ? CORNER_4 : CORNER_2, ACCENT);
        } else {
            add(w, WALL_V, ACCENT), gap(w, 1);
            for (int i = 0; i < 9; i++)
                add(w, face[y - 1].glyph[i], face[y - 1].glyph[i] == EYE ? QUOTED : ACCENT);
            gap(w, 2);
            if (y == 1)
                word(w, 20, BRIGHT), gap(w, 1), word(w, 33, BRIGHT);
            else
                sentence(w, 2, FAINT);
            w->len = w->len > 38 ? 38 : w->len;
            while (w->len < 39)
                gap(w, 1);
            add(w, WALL_V, ACCENT);
        }
        all_at_once(w);
    }
    new_line(w);
    all_at_once(w);
}

static void ask(Window *w)
{
    Window *tmp = w;
    int     line = w->line, len = w->len, typed = w->typed;

    new_line(tmp);                              /* composed in the text, then moved to the prompt */
    sentence(tmp, 3 + rndi(4), PLAIN);
    w->input_len = clampi(tmp->len, 0, 60);
    memcpy(w->input, w->text[w->line % LINES], sizeof w->input);
    for (int i = 0; i < w->input_len; i++)
        w->input[i].kind = PLAIN;
    memset(w->text[w->line % LINES], 0, sizeof w->text[0]);
    w->line = line, w->len = len, w->typed = typed;
    w->input_typed = 0;
    w->stage = ASKED;
    w->total = 2 + rndi(4);                     /* rounds of work */
    w->wait = lerpf(1.5f, 0.3f, desktop.heat);
}

static void agent_line(Window *w)               /* the next one of a round */
{
    new_line(w);
    if (w->stage == TELLING || w->stage == SUMMING_UP) {
        if (w->since++ == 0)
            add(w, BULLET, BRIGHT), gap(w, 1);
        else
            gap(w, 2);
        if (w->stage == SUMMING_UP && w->since > 2)
            gap(w, 1), add(w, rndi(4) ? BOX_ON : BOX_OFF, GOOD), gap(w, 1), sentence(w, 3 + rndi(2), PLAIN);
        else
            sentence(w, 5 + rndi(4), PLAIN);
        return;
    }
    if (w->since++ == 0) {
        add(w, BULLET, GOOD), gap(w, 1), word(w, 24 + rndi(4), BRIGHT), add(w, OPEN_CALL, PLAIN), path(w, PLAIN), add(w, CLOSE_CALL, PLAIN);
        return;
    }
    if (w->since == 2) {
        gap(w, 2), add(w, ELBOW, FAINT), gap(w, 2), sentence(w, 2, FAINT), number(w, 2, BRIGHT);
        return;
    }
    int r = rndi(5), kind = r < 2 ? ADDED : r == 2 ? REMOVED : PLAIN, from;
    gap(w, 5), number(w, 3, FAINT), gap(w, 1);
    from = w->len;
    add(w, kind == ADDED ? PLUS : kind == REMOVED ? MINUS : BLANK, kind), gap(w, 1 + 2 * rndi(4));
    expression(w, 0);
    add(w, STOP, PUNCT);
    if (kind != PLAIN) {
        while (w->len < 90)
            gap(w, 1);
        for (int i = from; i < w->len; i++)
            w->text[w->line % LINES][i].kind = (uint8_t)kind;
    }
}

static void agent(Window *w, float dt)
{
    w->stage_age += dt;
    if ((w->wait -= dt) > 0)
        return;
    if (w->stage == ASKED) {
        w->due += dt * lerpf(9, 45, desktop.heat);
        for (; w->due >= 1 && w->input_typed < w->input_len; w->due -= 1)
            w->input_typed++;
        if (w->input_typed < w->input_len)
            return;
        new_line(w);
        add(w, PROMPT, QUOTED), add(w, BLANK, QUOTED);
        for (int i = 0; i < w->input_len; i++)
            add(w, w->input[i].glyph, QUOTED);
        add(w, BLANK, QUOTED);
        all_at_once(w);
        new_line(w);
        w->input_len = w->input_typed = 0;
        w->stage = THINKING;
        w->stage_age = 0;
        w->wait = rndf(2, 5) * lerpf(1, 0.35f, desktop.heat);
        return;
    }
    if (w->stage == THINKING) {
        w->stage = w->total <= 0 ? SUMMING_UP : rndi(3) ? WORKING : TELLING;
        w->total--;
        w->since = 0;
        w->left = w->stage == WORKING ? 3 + rndi(11) : w->stage == TELLING ? 1 + rndi(3) : 4 + rndi(3);
        w->due = 0;
        agent_line(w);
        return;
    }
    w->due += dt * lerpf(35, 260, desktop.heat);
    for (int n = 0; w->due >= 1 && n < 900; n++) {
        w->due -= 1;
        if (w->typed < w->len)
            w->typed++;
        else if (--w->left > 0)
            agent_line(w);
        else {
            new_line(w);                        /* a blank one */
            w->due = 0;
            if (w->stage == SUMMING_UP) {
                if (++w->tasks % 3 == 0) {      /* a new session, on a clean screen */
                    memset(w->text, 0, sizeof w->text);
                    greeting(w);
                }
                ask(w);
            }
            else
                w->stage = THINKING, w->wait = rndf(0.6f, 2.5f) * lerpf(1, 0.4f, desktop.heat);
            return;
        }
    }
}

/* ---- Programs --------------------------------------------------------------------------- */

static void start(Window *w, int app)
{
    memset(w, 0, sizeof *w);
    w->app = app;
    w->id = next_id++;
    w->state = SHOWN;
    w->total = 40 + rndi(90);
    if (app == EDITOR)                          /* a file that is already half written */
        for (int i = 0; i < 70; i++)
            code(w), all_at_once(w);
    if (app == AGENT)
        greeting(w), ask(w);
    if (app == BUILD || app == CRACKER)
        w->due = 14;
}

static void run(Window *w, const Stats *s, float dt)
{
    w->age += dt;
    switch (w->app) {
    case EDITOR: edit(w, dt); break;
    case BUILD: w->stage_age = s->disk; compile(w, dt); break;
    case MONITOR: processes(w, dt); break;
    case CRACKER: crack(w, s, dt); break;
    case AGENT: agent(w, dt); break;
    case SHELL: shell(w, dt); break;
    default: break;
    }
}

/* ---- Window manager ------------------------------------------------------------------------ */

static bool in_sight(const Window *w)
{
    return w->state == SHOWN;
}

static int count(int state)
{
    int n = 0;
    for (int i = 0; i < MAX_WINDOWS; i++)
        n += desktop.window[i].state == state;
    return n;
}

int desktop_chip(int window)
{
    int x = 9;
    for (int i = 0; i < window; i++)
        x += desktop.window[i].state != GONE ? 6 : 0;
    return x;
}

static void place(Window *w, float x, float y, float width, float height)
{
    w->to_x = x, w->to_y = y, w->to_w = width, w->to_h = height;
}

/* Put all windows that are not floating next to each other. */
static void tile(bool other_layout)
{
    int list[MAX_WINDOWS], n = 0;
    for (int i = 0; i < MAX_WINDOWS; i++) {
        const Window *w = &desktop.window[desktop.order[i]];
        if (in_sight(w) && !w->floating)
            list[n++] = desktop.order[i];
    }
    if (!n)
        return;
    if (other_layout)
        layout = (layout + 1 + rndi(4)) % 5;

    /* The margins differ from the last time, so that no window ever stays where it was. */
    static int margin[4];
    int  room_x = desktop.w >= 60 ? 4 : desktop.w >= 24 ? 2 : 1, room_y = desktop.h >= 20 ? 3 : desktop.h >= 9 ? 2 : 1;
    for (int i = 0; i < 4; i++) {
        int room = i < 2 ? room_x : room_y;
        margin[i] = room > 1 ? (margin[i] + 1 + rndi(room - 1)) % room : 0;
    }
    float left = (float)margin[0], right = (float)(desktop.w - margin[1]), top = (float)margin[2], bottom = (float)(desktop.h - margin[3]);
    float jog = (float)(margin[2] - margin[3]) * 0.5f;
    float share = rndf(0.42f, 0.62f);

    if (bar_on_top)
        top += 1;
    else
        bottom -= 1;
    if (layout == 2 || (layout == 4 && n > 3)) {        /* a grid */
        int across = (int)ceilf(sqrtf((float)n)), k = 0;
        if (desktop.w < 26 * across)
            across = clampi(desktop.w / 26, 1, n);
        int rows = (n + across - 1) / across;
        for (int r = 0; r < rows; r++) {
            int   here = r == rows - 1 ? n - k : across;
            float skew = rndf(-0.12f, 0.12f), x = left, y0 = floorf(lerpf(top, bottom, (float)r / (float)rows) + (r ? jog : 0)),
                  y1 = floorf(lerpf(top, bottom, (float)(r + 1) / (float)rows) + (r < rows - 1 ? jog : 0));
            for (int i = 0; i < here; i++) {
                float to = i == here - 1 ? right : floorf(lerpf(left, right, ((float)(i + 1) + skew) / (float)here));
                place(&desktop.window[list[k++]], x, y0, to - x - (i < here - 1), y1 - y0);
                x = to;
            }
        }
        return;
    }
    bool turn = layout == 1;                            /* ever smaller halves */
    bool side = (right - left) > 2.2f * (bottom - top);
    for (int k = 0; k < n; k++) {
        Window *w = &desktop.window[list[k]];
        if (k == n - 1) {
            place(w, left, top, right - left, bottom - top);
            break;
        }
        float part = k == 0 ? share : layout == 0 ? 1 / (float)(n - k) : 0.5f;
        if (side) {
            float cut = floorf(lerpf(left, right, turn && k == 0 ? 1 - part : part));
            if (turn && k == 0)
                place(w, cut, top, right - cut, bottom - top), right = cut - 1;
            else
                place(w, left, top, cut - left - 1, bottom - top), left = cut;
        } else {
            float cut = floorf(lerpf(top, bottom, part));
            place(w, left, top, right - left, cut - top);
            top = cut;
        }
        side = layout == 0 || layout == 1 ? false : (right - left) > 2.2f * (bottom - top);
    }
}

static void set_free(Window *w)                 /* floating, on top of the others */
{
    float width = floorf((float)desktop.w * rndf(0.38f, 0.62f)), height = floorf((float)desktop.h * rndf(0.40f, 0.68f));
    w->floating = true;
    w->raised = w->placed = desktop.clock;
    place(w, floorf(rndf(0, (float)desktop.w - width)), floorf(rndf(1, (float)desktop.h - height - 1)), width, height);
}

static int pick(int state)
{
    int n = count(state), k = rndi(n);
    for (int i = 0; i < MAX_WINDOWS; i++)
        if (desktop.window[i].state == state && k-- == 0)
            return i;
    return -1;
}

static void open_one(void)
{
    int slot = 0, app = 0;
    while (slot < MAX_WINDOWS && desktop.window[slot].state != GONE)
        slot++;
    if (slot == MAX_WINDOWS)
        return;
    for (int tries = 0; tries < 40; tries++) {  /* one of each before a second one */
        static const uint8_t liked[] = { EDITOR, AGENT, MONITOR, BUILD, CRACKER, HOLOGRAM, TRAFFIC, SHELL, EDITOR };
        int same = 0;
        app = liked[tries < 9 ? tries : rndi(9)];
        for (int i = 0; i < MAX_WINDOWS; i++)
            same += desktop.window[i].state != GONE && desktop.window[i].app == app;
        if (!same && rndi(10) < 7)
            break;
    }
    Window *w = &desktop.window[slot];
    start(w, app);
    w->x = w->to_x = desktop.mouse_x, w->y = w->to_y = desktop.mouse_y;
    w->raised = desktop.clock;
    desktop.focus = slot;
    if (rndi(5) == 0 && count(SHOWN) > 2)
        set_free(w);
}

static void act(int what, int i)
{
    Window *w = &desktop.window[i];

    for (int k = 0; k < MAX_WINDOWS; k++)               /* nothing stays maximised for long */
        if (desktop.window[k].big) {
            desktop.window[k].big = false;
            if (desktop.window[k].floating)
                set_free(&desktop.window[k]);
        } else if (desktop.window[k].floating && desktop.window[k].state == SHOWN && desktop.clock - desktop.window[k].placed > 12)
            set_free(&desktop.window[k]);
    switch (what) {
    case OPEN: open_one(); break;
    case CLOSE: w->state = CLOSING; break;
    case MINIMISE: w->state = SHRINKING; break;
    case RESTORE: w->state = SHOWN; w->raised = desktop.clock; desktop.focus = i; break;
    case MAXIMISE: w->big = true; w->raised = desktop.clock; desktop.focus = i; break;
    case DETACH: set_free(w); desktop.focus = i; break;
    case DRAG:
        if (w->floating && rndi(3) == 0)
            w->floating = false;                        /* back among the tiles */
        else
            set_free(w);
        desktop.focus = i;
        break;
    case PROMOTE:
        for (int k = 0; k < MAX_WINDOWS; k++)
            if (desktop.order[k] == i) {
                memmove(desktop.order + 1, desktop.order, (size_t)k * sizeof *desktop.order);
                desktop.order[0] = i;
            }
        desktop.focus = i;
        break;
    case FOCUS: desktop.focus = i; w->raised = desktop.clock; break;
    default: break;
    }
    tile(what == RETILE || rndi(3) == 0);
    if (w->big)
        place(w, 0, bar_on_top ? 1 : 0, (float)desktop.w, (float)desktop.h - 1);
    if (desktop.window[desktop.focus].state != SHOWN) {
        int other = pick(SHOWN);
        desktop.focus = other < 0 ? 0 : other;
    }
}

static int wanted(void)
{
    int most = clampi((desktop.w / 27) * (desktop.h / 8), 1, 8);
    return clampi((int)(1.6f + desktop.full * (float)(most - 1)), 1, most);
}

static void decide(void)
{
    int shown = count(SHOWN), hidden = count(HIDDEN), want = wanted(), r = rndi(100), what, i = pick(SHOWN);

    if (shown < want)
        what = hidden && (rndi(2) || shown + hidden >= MAX_WINDOWS - 1) ? RESTORE : OPEN;
    else if (shown > want)
        what = hidden < 2 && rndi(3) ? MINIMISE : CLOSE;
    else
        what = r < 30 ? RETILE : r < 45 ? PROMOTE : r < 56 ? MAXIMISE : r < 66 ? MINIMISE : r < 78 ? CLOSE : r < 90 ? DETACH : FOCUS;
    if (i < 0 && what != RESTORE)
        what = OPEN;
    if (what == RESTORE)
        i = pick(HIDDEN);
    for (int k = 0; k < MAX_WINDOWS; k++)
        if (what == DETACH && desktop.window[k].floating && in_sight(&desktop.window[k]))
            what = DRAG, i = k;                         /* one at a time */
    pending = what;
    pending_window = i < 0 ? 0 : i;
    pending_age = 0;
}

/* The pointer goes to the button that does it; tiling is done from the keyboard. */
static void follow_pointer(float dt)
{
    const Window *w = &desktop.window[pending_window];
    float x = desktop.mouse_x, y = desktop.mouse_y;
    bool  keys = pending == RETILE || pending == PROMOTE;

    if (pending < 0) {                                  /* no hurry */
        x = (float)desktop.w * (0.5f + 0.42f * sinf(desktop.clock * 0.23f));
        y = (float)desktop.h * (0.5f + 0.40f * sinf(desktop.clock * 0.31f));
        desktop.mouse_x += (x - desktop.mouse_x) * clampf(0.8f * dt, 0, 1);
        desktop.mouse_y += (y - desktop.mouse_y) * clampf(0.8f * dt, 0, 1);
        return;
    }
    pending_age += dt;
    if (pending == CLOSE || pending == MAXIMISE || pending == MINIMISE)
        x = w->x + w->w - (pending == CLOSE ? 3 : pending == MAXIMISE ? 5 : 7), y = w->y;
    else if (pending == RESTORE)
        x = desktop.bar_x + (float)desktop_chip(pending_window) + 2, y = desktop.bar_y;
    else if (pending == OPEN)
        x = desktop.bar_x + 2, y = desktop.bar_y;
    else
        x = w->x + w->w / 3, y = w->y;
    if (!keys) {
        desktop.mouse_x += (x - desktop.mouse_x) * clampf(9 * dt, 0, 1);
        desktop.mouse_y += (y - desktop.mouse_y) * clampf(9 * dt, 0, 1);
    }
    if (keys || pending_age > 1.2f || fabsf(x - desktop.mouse_x) + fabsf(y - desktop.mouse_y) < 0.7f) {
        if (!keys)
            desktop.click = 0;
        act(pending, pending_window);
        pending = -1;
    }
}

static void move_windows(float dt)
{
    float pace = clampf(8.5f * dt, 0, 1);
    for (int i = 0; i < MAX_WINDOWS; i++) {
        Window *w = &desktop.window[i];
        if (w->state == GONE || w->state == HIDDEN)
            continue;
        if (w->state == CLOSING)
            place(w, w->x + w->w / 2, w->y + w->h / 2, 0, 0);
        else if (w->state == SHRINKING)
            place(w, desktop.bar_x + (float)desktop_chip(i), desktop.bar_y, 5, 1);
        w->x += (w->to_x - w->x) * pace;
        w->y += (w->to_y - w->y) * pace;
        w->w += (w->to_w - w->w) * pace;
        w->h += (w->to_h - w->h) * pace;
        if (w->state == CLOSING && w->w < 3)
            w->state = GONE;
        else if (w->state == SHRINKING && w->w < 8 && w->h < 1.6f)
            w->state = HIDDEN;
    }
}

int desktop_stack(int *list)
{
    int n = 0;
    for (int i = 0; i < MAX_WINDOWS; i++) {
        const Window *w = &desktop.window[i];
        if (w->state == GONE || w->state == HIDDEN)
            continue;
        int   k = n++;
        float rank = (w->floating ? 1e6f : 0) + (w->big ? 2e6f : 0) + (w->state != SHOWN ? 4e6f : 0) + w->raised;
        for (; k > 0; k--) {
            const Window *o = &desktop.window[list[k - 1]];
            if ((o->floating ? 1e6f : 0) + (o->big ? 2e6f : 0) + (o->state != SHOWN ? 4e6f : 0) + o->raised <= rank)
                break;
            list[k] = list[k - 1];
        }
        list[k] = i;
    }
    return n;
}

static void move_bar(float dt)
{
    desktop.bar_w = desktop_chip(MAX_WINDOWS) + 13;
    if ((bar_due -= dt) <= 0) {
        bar_due = rndf(16, 24);
        bar_on_top = !bar_on_top;
        tile(false);
        for (int i = 0; i < MAX_WINDOWS; i++)
            if (desktop.window[i].big)
                place(&desktop.window[i], 0, bar_on_top ? 1 : 0, (float)desktop.w, (float)desktop.h - 1);
    }
    bar_to = bar_on_top ? 0 : (float)desktop.h - 1;
    desktop.bar_y += (bar_to - desktop.bar_y) * clampf(7 * dt, 0, 1);
    desktop.bar_x = (float)bounce(desktop.clock * 0.7f, desktop.w - desktop.bar_w);
}

void desktop_init(int w, int h, const Stats *s)
{
    bool first = desktop.clock <= 0;

    desktop.w = w;
    desktop.h = h;
    desktop.full = s->full;
    if (first) {
        desktop.heat = s->heat;
        for (int i = 0; i < MAX_WINDOWS; i++)
            desktop.order[i] = i;
        bar_due = 20;
    }
    pending = -1;
    while (count(SHOWN) + count(HIDDEN) < wanted())
        open_one();
    for (int i = 0; i < MAX_WINDOWS; i++) {
        Window *p = &desktop.window[i];
        p->big = false;
        if (p->floating)
            set_free(p);
    }
    tile(true);
    for (int i = 0; i < MAX_WINDOWS; i++) {
        Window *p = &desktop.window[i];
        p->x = p->to_x, p->y = p->to_y, p->w = p->to_w, p->h = p->to_h;
    }
    desktop.bar_y = bar_on_top ? 0 : (float)h - 1;
    act_due = 2;
}

void desktop_step(const Stats *s, float dt)
{
    desktop.full = s->full;
    while (dt > 0) {                            /* small steps, also at one frame per second */
        float d = dt < 0.1f ? dt : 0.1f;
        dt -= 0.1f;
        desktop.clock += d;
        desktop.click += d;
        desktop.heat += (s->heat - desktop.heat) * clampf(d, 0, 1);
        if ((sample_due -= d) <= 0) {
            sample_due += 0.2f;
            desktop.sample = (desktop.sample + 1) % HISTORY;
            desktop.down[desktop.sample] = s->down;
            desktop.up[desktop.sample] = s->up;
            desktop.cpu[desktop.sample] = s->cpu;
        }
        if (pending < 0 && (act_due -= d) <= 0) {
            act_due = lerpf(7.5f, 2.2f, desktop.heat) * rndf(0.6f, 1.3f);
            decide();
        }
        follow_pointer(d);
        move_bar(d);
        move_windows(d);
        for (int i = 0; i < MAX_WINDOWS; i++)
            if (desktop.window[i].state != GONE)
                run(&desktop.window[i], s, d);
    }
}
