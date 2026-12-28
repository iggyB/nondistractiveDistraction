#include "help.h"

#include <stdio.h>
#include <string.h>

#include "status.h"
#include "theme.h"

static const Help helps[] = {
    { "city", {
        [CPU] = "Every building is a core. The more windows are lit, the busier it is.",
        [MEMORY] = "Lit windows in the distance.",
        [DISK] = "Trains.",
        [DOWNLOAD] = "Cars driving right.",
        [UPLOAD] = "Cars driving left." },
      "A red light blinks on the roof when a core is above 90%. The number on a building is its core; in a "
      "narrow window, neighbours share one.",
      NULL, "The sky glows with the total load." },
    { "mountains", {
        [CPU] = "The weather: a clear night, then clouds and wind, then a storm.",
        [MEMORY] = "The level of the lake.",
        [DISK] = "Boats on the lake.",
        [DOWNLOAD] = "Snow, or rain when the CPU is busy.",
        [UPLOAD] = "Birds." },
      "Lightning means a load above about 60%. Snow turns into rain between about 15% and 40%.",
      NULL, "Daylight follows your clock. Northern lights mean a night with little to do." },
    { "shooter", {
        [CPU] = "The speed of the game.",
        [MEMORY] = "Asteroids.",
        [DISK] = "Freighters passing by.",
        [DOWNLOAD] = "Enemies.",
        [UPLOAD] = "How fast the ship fires." },
      "Without upload the ship cannot shoot, and gets out of the way instead.",
      NULL, "More upload also brings better weapons. A boss comes when download stays above about 16 MB/s." },
    { "plasma", {
        [CPU] = "Heat: from calm blue to wild red.",
        [MEMORY] = "How fine the pattern is.",
        [DISK] = "Drops that spread in rings.",
        [DOWNLOAD] = "Ripples from the left.",
        [UPLOAD] = "Ripples from the right." },
      NULL, NULL, NULL },
    { "kart", {
        [CPU] = "The speed of the race.",
        [MEMORY] = "How much stands beside the road.",
        [DISK] = "Balloons in the sky.",
        [DOWNLOAD] = "Coins, gifts and boost pads on the road.",
        [UPLOAD] = "Shots at the karts ahead." },
      "Every lap is on another course. Place and coins are just for fun.",
      "On the road: o\u00a0coin, #\u00a0gift, ^^^\u00a0boost\u00a0pad, (@)\u00a0shot, A\u00a0banana\u00a0peel.", NULL },
    { "aquarium", {
        [CPU] = "Every fish is a core, and swims faster when it is busy.",
        [MEMORY] = "How much grows on the sea floor.",
        [DISK] = "Crabs digging in the sand.",
        [DOWNLOAD] = "Food sinking down.",
        [UPLOAD] = "Bubbles." },
      "With many cores or a small window, some share a fish. Turtle, shark and submarine only visit.",
      NULL, "The light follows your clock." },
    { "world", {
        [CPU] = "How fast history goes, and how hot the core of the planet glows.",
        [MEMORY] = "The number of people.",
        [DISK] = "Building work.",
        [DOWNLOAD] = "Trade by land and sea.",
        [UPLOAD] = "Explorers setting out." },
      "From the first fires to the stars takes about 45 minutes on an idle computer, and 4 on a busy one. "
      "Then it ends, and the next people build on what is left in the ground.",
      NULL, NULL },
    { "dungeon", {
        [CPU] = "How many monsters there are.",
        [MEMORY] = "How full the backpack is.",
        [DISK] = "Doors that open by themselves.",
        [DOWNLOAD] = "Treasure.",
        [UPLOAD] = "Spells." },
      "The hero finds the way without your help, and goes down the stairs when done with a level.",
      "@\u00a0hero, letters are monsters, $\u00a0coins, *\u00a0gem, !\u00a0potion, ?\u00a0scroll, =\u00a0chest, +\u00a0door, >\u00a0stairs.", NULL },
    { "dream", {
        [CPU] = "How restless the sleep is. Under high load come the nightmares.",
        [MEMORY] = "How many dreams there are at a time.",
        [DISK] = "The eyes moving under their lids.",
        [DOWNLOAD] = "Sparks that bring new dreams.",
        [UPLOAD] = "Words mumbled in the sleep." },
      NULL, NULL, NULL },
    { "station", {
        [CPU] = "Every module is a core. Load brings light and work into it.",
        [MEMORY] = "Cargo on the truss.",
        [DISK] = "Robots working on the hull.",
        [DOWNLOAD] = "Ships that come to dock.",
        [UPLOAD] = "Rockets, satellites and capsules launched." },
      "The station is a ring, so all modules pass by in time.",
      "<8>\u00a0robot, =#>\u00a0rocket, #-o-#\u00a0satellite, (_)\u00a0capsule.",
      "The crew sleeps where a core has nothing to do. On the planet, lights come on when your clock says night." },
    { "volcano", {
        [CPU] = "From a wisp of smoke to an eruption.",
        [MEMORY] = "The tide.",
        [DISK] = "Lava reaching the sea, on the right.",
        [DOWNLOAD] = "Rain.",
        [UPLOAD] = "Seabirds." },
      "The other five streams of lava are your cores in order, a fifth of them each, from left to right. Ash covers "
      "the woods while the CPU is busy, and rain washes it off. The sky follows your clock.",
      NULL, NULL },
    { "earth", {
        [CPU] = "Every satellite is a core, faster under load. Storms and polar lights show the total.",
        [MEMORY] = "The ring of small satellites.",
        [DISK] = "Shooting stars.",
        [DOWNLOAD] = "Capsules coming home.",
        [UPLOAD] = "Rockets from real spaceports." },
      "Day, night and the phase of the moon are the real ones, right now.",
      "=o=\u00a0satellite, (^)\u00a0capsule, A\u00a0rocket, $\u00a0rocket\u00a0to\u00a0the\u00a0moon.", NULL },
    { "dna", {
        [CPU] = "How fast the strand is read.",
        [MEMORY] = "How many loose bases float around.",
        [DISK] = "DNA wound on spools, to be stored.",
        [DOWNLOAD] = "Fuel for the motor that unzips it.",
        [UPLOAD] = "Ions leaving through the pore." },
      "The strand spells your numbers from some seconds ago. After every ATG come CPU, memory, disk, down and up, four bases each: digits "
      "with A=0, C=1, G=2 and T=3, worth 64, 16, 4 and 1. So CGAT is 64+32+0+3 = 99. For CPU and memory that is percent.",
      "*\u00a0fuel, +\u00a0ion, (/|\\)\u00a0spool.", NULL },
    { "desktop", {
        [CPU] = "How fast everything is typed and moved.",
        [MEMORY] = "How many windows are open.",
        [DISK] = "The speed of the compiler.",
        [DOWNLOAD] = "The dump that scrolls by.",
        [UPLOAD] = "How fast the locks are picked." },
      "Bars, graphs and the clock are real. To read the numbers, these are the digits 0 to 9:",
      ". : ; ! | ^ ~ \" ' `",
      "\u22a2 \u22a3 \u22a4 \u22a5 \u228f \u2290 \u2293 \u2294 \u22c4 \u2016" },
};

const char *const help_label[HELP_ROWS] = { "CPU", "Memory", "Disk", "Download", "Upload" };

typedef struct { uint32_t text, soft, title, edge, empty, row[HELP_ROWS]; } Paint;
static const Paint paints[2] = {
    { 252, 245, 231, 240, 238, { 209, 75, 179, 114, 176 } },
    { COLOUR_RGB | 0xd4d8e4, COLOUR_RGB | 0x98a0b4, COLOUR_RGB | 0xffffff, COLOUR_RGB | 0x505c7c, COLOUR_RGB | 0x323a50,
      { COLOUR_RGB | 0xff8c5a, COLOUR_RGB | 0x64b0ff, COLOUR_RGB | 0xe0b460, COLOUR_RGB | 0x78d68c, COLOUR_RGB | 0xd08cf0 } },
};

/* The page: where writing goes, or, without a canvas, only how much room it takes. */
static struct {
    Canvas      *c;
    int          x, y, w, h;        /* the inside of the panel */
    bool         unicode;
    uint32_t     bg;
    const Paint *paint;
} page;

static void mark(int x, int y, uint32_t ch, uint32_t colour)
{
    if (page.c && x >= 0 && x < page.w && y < page.h)
        put_bg(page.c, page.x + x, page.y + y, ch == 0xa0 ? ' ' : ch, colour, page.bg);
}

/* One character of UTF-8, up to three bytes; moves on to the next one. A no-break space
 * (\u00a0) keeps a symbol and its name on one line. */
static uint32_t next_char(const char **p)
{
    const unsigned char *s = (const unsigned char *)*p;
    int n = s[0] < 0x80 || !s[1] ? 1 : s[0] < 0xe0 || !s[2] ? 2 : 3;

    *p += n;
    return n == 1 ? s[0] : n == 2 ? (s[0] & 31u) << 6 | (s[1] & 63u) : (s[0] & 15u) << 12 | (s[1] & 63u) << 6 | (s[2] & 63u);
}

/* Write text between column x and the right edge, in as many rows as it needs.
 * Returns the row after it. */
static int write_text(int x, int y, const char *text, uint32_t colour)
{
    int at = x;

    while (*text) {
        const char *end = text;
        int len = 0;
        while (*end && *end != ' ')
            next_char(&end), len++;
        if (at > x && at + len > page.w)
            at = x, y++;
        while (text < end) {
            uint32_t ch = next_char(&text);
            if (at >= page.w)                   /* a word longer than the line */
                at = x, y++;
            mark(at++, y, ch, colour);
        }
        for (; *text == ' '; text++)
            at++;
    }
    return y + 1;
}

static void meter(int x, int y, int w, float level, uint32_t colour)
{
    int halves = (int)(clampf(level, 0, 1) * (float)(2 * w) + 0.5f);

    for (int i = 0; i < w; i++) {
        int part = clampi(halves - 2 * i, 0, 2);
        if (page.unicode)
            mark(x + i, y, part == 2 ? 0x2501 : part ? 0x2578 : 0x2500, part ? colour : page.paint->empty);
        else
            mark(x + i, y, part ? '#' : '.', part ? colour : page.paint->empty);
    }
}

/* Writes everything and returns the number of rows. brief: 1 = no empty rows, 2 = only
 * the readings. */
static int write_page(const Help *help, const Stats *s, int brief)
{
    const Paint *p = page.paint;
    const float  level[HELP_ROWS] = { s->cpu, s->mem, s->disk, s->down, s->up };
    const double rate[HELP_ROWS] = { 0, 0, s->io, s->rx, s->tx };
    const char  *more[] = { help->note, page.unicode ? help->unicode : help->ascii };
    int meter_w = page.w >= 62 ? 8 : 0, value_w = page.w >= 44 ? 8 : 0;
    int meter_x = 9, value_x = meter_x + (meter_w ? meter_w + 1 : 0), text_x = value_x + (value_w ? value_w + 2 : 0);
    bool below = page.w - text_x < 16;          /* too narrow for text beside the labels */
    int y, title = (int)strlen(help->name);

    y = write_text(0, 0, "How to read ", p->soft);
    if (12 + title <= page.w)
        write_text(12, 0, help->name, p->title);
    y += !brief;
    for (int i = 0; i < HELP_ROWS; i++) {
        char value[24];
        if (i < DISK)
            snprintf(value, sizeof value, "%.0f%%", level[i] * 100);
        else
            format_rate(value, sizeof value, rate[i]);
        write_text(0, y, help_label[i], p->row[i]);
        if (meter_w)
            meter(meter_x, y, meter_w, level[i], p->row[i]);
        if (value_w)
            write_text(value_x + value_w - (int)strlen(value), y, value, p->title);
        y = write_text(below ? 1 : text_x, y + below, help->row[i], p->text);
    }
    if (brief < 2) {
        for (int i = 0; i < 2; i++)
            if (more[i])
                y = write_text(0, y + (!brief && (i == 0 || !more[0])), more[i], p->soft);
        y = write_text(0, y + !brief, "[?] close  [n] next theme  [q] exit", p->edge);
    }
    return y;
}

const Help *help_for(const char *theme)
{
    for (size_t i = 0; i < sizeof helps / sizeof *helps; i++)
        if (strcmp(helps[i].name, theme) == 0)
            return &helps[i];
    return NULL;
}

bool draw_help(Canvas *c, const char *theme, const Stats *s, float t, bool unicode)
{
    /* Near the corners: the middle is where the scene is. */
    static const float spot_x[] = { 1, 0, 0.85f, 0.15f }, spot_y[] = { 0, 1, 0.75f, 0.25f };
    static const uint32_t line[2][6] = { { '-', '|', '.', '.', '`', '\'' }, { 0x2500, 0x2502, 0x256d, 0x256e, 0x2570, 0x256f } };
    const Help *help = help_for(theme);
    int brief = 0, rows, turn = (int)(t / 20) % 4;

    if (!help)
        return false;

    /* The frame takes two columns and a row on every side, if there is room. */
    int side = c->w >= 30 ? 2 : 0, edge = c->h >= 12 ? 1 : 0;
    page.c = NULL;
    page.w = clampi(c->w - 2 * side - (c->w >= 60 ? 10 : 0), 1, 68);    /* room to move further than a meter is wide */
    page.unicode = unicode;
    page.bg = unicode ? COLOUR_RGB | 0x10131c : 0;
    page.paint = &paints[unicode];
    while ((rows = write_page(help, s, brief)) > c->h - 2 * edge && brief < 2)
        brief++;
    page.h = clampi(rows, 1, clampi(c->h - 2 * edge, 1, c->h));

    /* Out of the way of the status line, if there is room. */
    int w = page.w + 2 * side, h = page.h + 2 * edge, free_y = c->h - h, keep = free_y >= 8 ? 3 : 0;
    int x0 = (int)(spot_x[turn] * (float)(c->w - w) + 0.5f), y0 = keep + (int)(spot_y[turn] * (float)(free_y - 2 * keep) + 0.5f);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            bool end_x = side && (x == 0 || x == w - 1), end_y = edge && (y == 0 || y == h - 1);
            int  kind = end_x && end_y ? 2 + (x > 0) + 2 * (y > 0) : end_x ? 1 : 0;
            put_bg(c, x0 + x, y0 + y, end_x || end_y ? line[unicode][kind] : ' ', page.paint->edge, page.bg);
        }
    page.c = c;
    page.x = x0 + side;
    page.y = y0 + edge;
    write_page(help, s, brief);
    return true;
}
