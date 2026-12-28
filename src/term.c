#include "term.h"

#include <errno.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

/* Worst case per cell: cursor move (12) + two colours (19 each) + character (4). */
#define BYTES_PER_CELL 56
#define MAX_W 1000
#define MAX_H 500

static struct termios saved;
static bool   is_open;
static Canvas canvas;      /* frame being drawn */
static Cell  *shown;       /* what the terminal currently displays */
static char  *out;
static size_t out_len;
static bool   full_redraw;
static bool   truecolour;  /* otherwise RGB is mapped to the 256 colours */
static bool   sync_frames;

static bool write_all(const char *p, size_t n)
{
    while (n > 0) {
        ssize_t r = write(STDOUT_FILENO, p, n);
        if (r > 0) {
            p += r;
            n -= (size_t)r;
        } else if (r < 0 && errno == EAGAIN) {
            struct pollfd pfd = { .fd = STDOUT_FILENO, .events = POLLOUT };
            poll(&pfd, 1, 100);
        } else if (r < 0 && errno != EINTR) {
            return false;
        }
    }
    return true;
}

static bool write_str(const char *s)
{
    return write_all(s, strlen(s));
}

static bool has_truecolour(void)
{
    const char *ct = getenv("COLORTERM");
    return ct && (strcmp(ct, "truecolor") == 0 || strcmp(ct, "24bit") == 0);
}

bool term_suits_unicode(void)
{
    static const char *const names[] = { "LC_ALL", "LC_CTYPE", "LANG" };    /* the first one set counts */
    const char *locale = NULL;

    for (int i = 0; i < 3 && !(locale && *locale); i++)
        locale = getenv(names[i]);
    return has_truecolour() && locale && (strcasestr(locale, "UTF-8") || strcasestr(locale, "UTF8"));
}

bool term_open(bool sync)
{
    truecolour = has_truecolour();
    sync_frames = sync;

    if (!isatty(STDIN_FILENO) || !isatty(STDOUT_FILENO)) {
        fprintf(stderr, "ndd: needs to run in a terminal\n");
        return false;
    }
    if (tcgetattr(STDIN_FILENO, &saved) != 0) {
        perror("ndd: tcgetattr");
        return false;
    }

    struct termios raw = saved;
    cfmakeraw(&raw);
    raw.c_cc[VMIN]  = 0;
    raw.c_cc[VTIME] = 0;
    if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw) != 0) {
        perror("ndd: tcsetattr");
        return false;
    }
    is_open = true;
    atexit(term_close);

    /* Alternate screen, hide cursor, no auto-wrap, report focus changes. */
    write_str("\x1b[?1049h\x1b[?25l\x1b[?7l\x1b[?1004h");
    term_resize();
    return true;
}

void term_close(void)
{
    if (!is_open)
        return;
    is_open = false;
    write_str("\x1b[?1004l\x1b[0m\x1b[2J\x1b[?7h\x1b[?25h\x1b[?1049l");
    /* TCSAFLUSH also drops unread key bytes, so they do not reach the shell. */
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &saved);
}

void term_resize(void)
{
    struct winsize ws;
    int w = 80, h = 24;

    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_col && ws.ws_row) {
        w = ws.ws_col;
        h = ws.ws_row;
    }
    if (w > MAX_W) w = MAX_W;
    if (h > MAX_H) h = MAX_H;

    size_t n = (size_t)w * (size_t)h;
    free(canvas.cells);
    free(shown);
    free(out);
    canvas.w = w;
    canvas.h = h;
    canvas.cells = malloc(n * sizeof(Cell));
    shown = malloc(n * sizeof(Cell));
    out = malloc(n * BYTES_PER_CELL + 128);
    if (!canvas.cells || !shown || !out) {
        term_close();
        fprintf(stderr, "ndd: out of memory\n");
        exit(1);
    }
    term_clear();
    full_redraw = true;
}

Canvas *term_canvas(void)
{
    return &canvas;
}

void term_clear(void)
{
    size_t n = (size_t)canvas.w * (size_t)canvas.h;
    for (size_t i = 0; i < n; i++)
        canvas.cells[i] = (Cell){ ' ', 0, 0 };
}

static void emit(const char *s)
{
    while (*s)
        out[out_len++] = *s++;
}

static void emit_num(int v)
{
    char tmp[12];
    int  n = 0;
    do {
        tmp[n++] = (char)('0' + v % 10);
        v /= 10;
    } while (v);
    while (n)
        out[out_len++] = tmp[--n];
}

static void emit_utf8(uint32_t ch)
{
    if (ch < 0x80) {
        out[out_len++] = (char)ch;
    } else if (ch < 0x800) {
        out[out_len++] = (char)(0xc0 | ch >> 6);
        out[out_len++] = (char)(0x80 | (ch & 0x3f));
    } else {
        out[out_len++] = (char)(0xe0 | (ch >> 12 & 0x0f));
        out[out_len++] = (char)(0x80 | (ch >> 6 & 0x3f));
        out[out_len++] = (char)(0x80 | (ch & 0x3f));
    }
}

/* layer: "38" for text, "48" for background. */
static void emit_colour(const char *layer, uint32_t c)
{
    emit("\x1b[");
    emit(layer);
    if (c & COLOUR_RGB) {
        emit(";2;");
        emit_num((int)(c >> 16 & 0xff));
        emit(";");
        emit_num((int)(c >> 8 & 0xff));
        emit(";");
        emit_num((int)(c & 0xff));
    } else {
        emit(";5;");
        emit_num((int)c);
    }
    emit("m");
}

/* Nearest of the 256 colours: the 6x6x6 cube or the grey ramp. */
static uint32_t to_256(uint32_t c)
{
    static const int step[6] = { 0, 95, 135, 175, 215, 255 };
    int v[3] = { (int)(c >> 16 & 0xff), (int)(c >> 8 & 0xff), (int)(c & 0xff) };
    int q[3], cube = 0, grey = 0;

    for (int i = 0; i < 3; i++) {
        q[i] = v[i] < 48 ? 0 : v[i] < 115 ? 1 : (v[i] - 35) / 40;
        cube += (step[q[i]] - v[i]) * (step[q[i]] - v[i]);
    }
    int g = ((v[0] + v[1] + v[2]) / 3 - 3) / 10;
    g = g < 0 ? 0 : g > 23 ? 23 : g;
    for (int i = 0; i < 3; i++)
        grey += (8 + 10 * g - v[i]) * (8 + 10 * g - v[i]);
    return (uint32_t)(grey < cube ? 232 + g : 16 + 36 * q[0] + 6 * q[1] + q[2]);
}

bool term_present(void)
{
    int      cx = -1, cy = -1;          /* cursor position, -1 = unknown */
    uint32_t fg = UINT32_MAX, bg = UINT32_MAX;

    out_len = 0;
    if (sync_frames)
        emit("\x1b[?2026h");
    if (full_redraw) {
        emit("\x1b[0m\x1b[2J");
        for (int i = 0; i < canvas.w * canvas.h; i++)
            shown[i] = (Cell){ ' ', 0, 0 };
        full_redraw = false;
    }

    size_t start = out_len;
    for (int y = 0; y < canvas.h; y++) {
        for (int x = 0; x < canvas.w; x++) {
            Cell  c = canvas.cells[y * canvas.w + x];
            Cell *s = &shown[y * canvas.w + x];

            if (c.ch == ' ')
                c.fg = 0;   /* the text colour of a blank is invisible */
            if (!truecolour) {
                if (c.fg & COLOUR_RGB) c.fg = to_256(c.fg);
                if (c.bg & COLOUR_RGB) c.bg = to_256(c.bg);
            }
            if (c.ch == s->ch && c.fg == s->fg && c.bg == s->bg)
                continue;
            *s = c;

            if (cy != y || cx < 0) {
                emit("\x1b[");
                emit_num(y + 1);
                emit(";");
                emit_num(x + 1);
                emit("H");
            } else if (cx != x) {
                emit("\x1b[");
                emit_num(x - cx);
                emit("C");
            }
            if (c.bg != bg) {
                if (c.bg)
                    emit_colour("48", c.bg);
                else
                    emit("\x1b[49m");
                bg = c.bg;
            }
            if (c.ch != ' ' && c.fg != fg) {
                emit_colour("38", c.fg);
                fg = c.fg;
            }
            emit_utf8(c.ch);

            cy = y;
            cx = x + 1 < canvas.w ? x + 1 : -1;
        }
    }
    if (out_len == start && start <= 8)
        return true;                    /* nothing changed */
    if (sync_frames)
        emit("\x1b[?2026l");
    return write_all(out, out_len);
}
