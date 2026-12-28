#include "status.h"

#include <stdio.h>
#include <string.h>

#include "theme.h"

void format_rate(char *buf, size_t n, double rate)
{
    static const char *const unit[] = { "B/s", "KB/s", "MB/s", "GB/s" };
    int u = 0;
    while (rate >= 999.5 && u < 3) {
        rate /= 1000;
        u++;
    }
    snprintf(buf, n, u > 0 && rate < 9.95 ? "%.1f %s" : "%.0f %s", rate, unit[u]);
}

/* The longest of the texts that fits the width, or else the last. */
static int choose(char *buf, size_t size, const char *const *text, int n, int width)
{
    int i = 0;
    while (i < n - 1 && (int)strlen(text[i]) > width)
        i++;
    return snprintf(buf, size, "%s", text[i]);
}

typedef struct { char full[160], plain[128], brief[96], cpu[16]; } Texts;

/* down, up: how to mark the two directions of network traffic. */
static void write_texts(Texts *t, const Stats *s, const char *down, const char *up)
{
    char rx[24], tx[24], io[24];
    int  cpu = (int)(s->cpu * 100 + 0.5f), mem = (int)(s->mem * 100 + 0.5f);

    format_rate(rx, sizeof rx, s->rx);
    format_rate(tx, sizeof tx, s->tx);
    format_rate(io, sizeof io, s->io);
    snprintf(t->plain, sizeof t->plain, " cpu %3d%%  mem %3d%%  disk %8s  %s %8s  %s %8s ",
             cpu, mem, io, down, rx, up, tx);
    snprintf(t->full, sizeof t->full, "%s [?] help  [i] hide ", t->plain);
    snprintf(t->brief, sizeof t->brief, " %d%% %d%% %s %s%s %s%s ", cpu, mem, io, down, rx, up, tx);
    snprintf(t->cpu, sizeof t->cpu, "%d%%", cpu);
}

static void draw_ascii(Canvas *c, const Stats *s, float t)
{
    char  line[160];
    Texts w;
    int   x, y;

    write_texts(&w, s, "down", "up");
    const char *text[] = { w.full, w.plain, w.cpu };
    int n = choose(line, sizeof line, text, 3, c->w);
    roam(t, 0, c->w, c->h, n, &x, &y);
    put_str(c, x, y, line, 244);
}

/* The Unicode version adds a small bar for every core. */
static void draw_unicode(Canvas *c, const Stats *s, float t)
{
    const uint32_t fg = COLOUR_RGB | 0xa8b0c0, bg = COLOUR_RGB | 0x10131c;
    char  line[160];
    Texts w;
    int   x, y, bars = s->ncores;

    /* < and > stand for the arrows, so that strlen is the width on screen. */
    write_texts(&w, s, "<", ">");
    const char *text[] = { w.full, w.plain, w.brief, w.cpu };
    if (bars + 1 + (int)strlen(w.plain) > c->w)
        bars = 0;                               /* the numbers matter more */
    int before = bars ? bars + 1 : 0;
    int n = choose(line, sizeof line, text, 4, c->w - before);

    roam(t, 0, c->w, c->h, n + before, &x, &y);
    if (bars)
        put_bg(c, x++, y, ' ', fg, bg);
    for (int i = 0; i < bars; i++) {
        int   h = clampi((int)(s->core[i] * 8), 0, 7);
        float v = s->core[i];
        uint32_t bar = v > 0.9f ? 0xff5a4a : v > 0.5f ? 0xf0b840 : v > 0.1f ? 0x6cc070 : 0x48607a;
        put_bg(c, x++, y, 0x2581u + (uint32_t)h, COLOUR_RGB | bar, bg);
    }
    for (int i = 0; i < n; i++) {
        uint32_t ch = (unsigned char)line[i];
        put_bg(c, x++, y, ch == '<' ? 0x2193 : ch == '>' ? 0x2191 : ch, fg, bg);
    }
}

void draw_status(Canvas *c, const Stats *s, float t, bool unicode)
{
    if (unicode)
        draw_unicode(c, s, t);
    else
        draw_ascii(c, s, t);
}
