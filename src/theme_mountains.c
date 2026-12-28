/* Mountains and weather. CPU load turns a clear night into a storm, download falls
 * as snow or rain, upload rises as birds. The lake fills up with memory in use, and
 * its boats are disk traffic. */
#include "noise.h"
#include "theme.h"

#define MAX_BIRDS 48
#define MAX_BOLT 200
#define MAX_BOATS 12
#define NLAYERS 3

typedef struct { int x, y; float phase; } Star;
typedef struct { float x, y, speed, kind; } Drop;       /* kind: 0..1, see draw_drops */
typedef struct { float x, y, vx, vy, phase; bool alive; } Bird;
typedef struct { float x, speed, deep; int type; bool alive; } Boat;    /* deep: 0..1 */

typedef struct {
    float base, relief;         /* lowest ridge height and extra, as part of the screen */
    float scale;                /* width of a mountain, relative to the screen height */
    float speed;                /* scroll speed in cells per second */
    uint8_t line, fill;
} Layer;

static const Layer layer[NLAYERS] = {
    { 0.32f, 0.38f, 0.55f, 0.8f, 103, 237 },
    { 0.18f, 0.26f, 0.42f, 1.4f,  66, 236 },
    { 0.09f, 0.14f, 0.35f, 2.2f,  71,  22 },
};

static int    W, H;
static Star  *star;
static int    nstar;
static Drop  *drop;
static int    ndrop;
static Bird   bird[MAX_BIRDS];
static int   *near_top;                 /* row of the nearest ridge, or of the lake */
static Boat   boat[MAX_BOATS];
static float  boat_due;
static int    lake;                     /* its first row */
static float  scroll[NLAYERS], cloud_x, clock_, bird_due;
static int    bolt_x[MAX_BOLT], bolt_top, bolt_len;
static float  bolt_age;

static int ridge(int l, int world_x)
{
    const Layer *m = &layer[l];
    float x = (float)world_x / (m->scale * (float)(H + 4));
    float n = 0.75f * noise1(x, 100 + l) + 0.25f * noise1(x * 3.1f, 200 + l);
    /* The camera bobs slowly, so that a long flat ridge does not stay put. */
    return H - 1 - (int)((m->base + m->relief * n) * (float)H) - bounce(clock_ / 9, 2);
}

static void mountains_init(int w, int h, const Stats *s)
{
    (void)s;
    W = w;
    H = h;
    near_top = renew(near_top, (size_t)w, sizeof *near_top);

    nstar = w * h / 60;
    star = renew(star, (size_t)nstar, sizeof *star);
    for (int i = 0; i < nstar; i++)
        star[i] = (Star){ rndi(w), rndi(h * 2 / 3 + 1), rndf(0, 60) };

    ndrop = w * h / 14;
    drop = renew(drop, (size_t)ndrop, sizeof *drop);
    for (int i = 0; i < ndrop; i++)
        drop[i] = (Drop){ rndf(0, (float)w), rndf(0, (float)h), rndf(0.7f, 1.3f), rndf(0, 1) };

    for (int i = 0; i < NLAYERS; i++)
        if (scroll[i] == 0)
            scroll[i] = rndf(0, 5000);
    for (int i = 0; i < MAX_BIRDS; i++)
        bird[i].alive = false;
    for (int i = 0; i < MAX_BOATS; i++)
        boat[i].alive = false;
    bolt_len = 0;
}

static void draw_sky(Canvas *c, float heat)
{
    static const char *const moon[] = { " _.. ", "( ` )", " `-' " };
    int deck = H * 2 / 5;               /* rows that can hold clouds */

    for (int i = 0; i < nstar; i++) {
        float p = fmodf(clock_ + star[i].phase, 60);
        int   x = wrap(star[i].x - (int)(clock_ * 0.2f), W);
        if (p < 0.4f)
            put(c, x, star[i].y, '*', 255);
        else
            put(c, x, star[i].y, '.', i % 3 ? 240 : 248);
    }
    if (W >= 40 && H >= 16) {                   /* the moon crosses the sky */
        int x = W - wrap((int)(clock_ * 0.4f) + W * 4 / 5, W + 6);
        for (int i = 0; i < 3; i++)
            put_str(c, x, 2 + i, moon[i], 230);
    }

    /* More load lowers the bar, so clouds grow and join up. */
    float bar = lerpf(0.86f, 0.22f, heat);
    int   shift = cell(cloud_x);
    for (int y = 0; y < deck; y++) {
        float edge = 0.35f * (float)y / (float)deck;    /* thinner towards the bottom */
        for (int x = 0; x < W; x++) {
            float wx = (float)(x - shift);
            float n = 0.7f * noise2(wx / 17, (float)y / 3.5f, 1000)
                    + 0.3f * noise2(wx / 6, (float)y / 1.7f, 3000) - edge;
            if (n <= bar)
                continue;
            int d = clampi((int)((n - bar) * 14), 0, 4);
            put(c, x, y, ".-~=%"[d], (uint8_t)(lerpf(247, 239, heat) + (float)(d / 2)));
        }
    }
}

static void draw_ridges(Canvas *c, bool flash)
{
    for (int l = 0; l < NLAYERS; l++) {
        const Layer *m = &layer[l];
        int offset = cell(scroll[l]);
        int here = ridge(l, offset);

        for (int x = 0; x < W; x++) {
            int next = ridge(l, offset + x + 1);
            int top = here < next ? here : next;
            int low = here < next ? next : here;
            char ch = next < here ? '/' : next > here ? '\\' : '_';
            uint8_t line = flash ? 255 : m->line;

            for (int y = top; y < H; y++) {
                int wx = offset + x;
                if (y == top || y < low) {
                    bool snow = l == 0 && y < H * 45 / 100;
                    put(c, x, y, ch, snow ? 255 : line);
                } else if (hash(wx, y * 31 + l) < (l == 2 ? 0.22f : 0.06f)) {
                    put(c, x, y, l == 2 ? '"' : '.', m->fill);
                } else {
                    put(c, x, y, ' ', 0);
                }
            }
            if (l == 2) {
                near_top[x] = top;
                if (hash(offset + x, 77) < 0.16f) {     /* trees */
                    put(c, x, top, '|', 94);
                    put(c, x, top - 1, 'A', 28);
                    if (hash(offset + x, 78) < 0.5f)
                        put(c, x, top - 2, '^', 34);
                }
            }
            here = next;
        }
    }
}

static void draw_lake(Canvas *c)
{
    for (int y = lake; y < H; y++)
        for (int x = 0; x < W; x++) {
            int h = (x * 13 + y * 29 + (int)(clock_ * 1.2f) * (y % 2 ? 7 : 11)) % 17;
            put(c, x, y, h > 3 ? ' ' : h ? '~' : '-', h ? 25 : 38);
        }
    for (int x = 0; x < W; x++)
        near_top[x] = near_top[x] < lake ? near_top[x] : lake;
}

static void draw_boats(Canvas *c, float level, float dt)
{
    /* '~' hides what is behind. Each boat is shown sailing right, then left. */
    static const char *const art[][2][3] = {
        { { "  |\\  ", "  |~\\ ", "\\____/" }, { "  /|  ", " /~|  ", "\\____/" } },
        { { "", " _[#][#][#]  ", " \\=========/" }, { "", "  [#][#][#]_ ", "\\=========/ " } },
    };

    boat_due -= dt;
    if (level > 0 && boat_due <= 0) {
        for (int i = 0; i < MAX_BOATS; i++) {
            if (boat[i].alive)
                continue;
            float speed = rndf(3, 5) * (1 + level) * (rndi(2) ? 1 : -1);
            boat[i] = (Boat){ speed > 0 ? -13 : (float)W, speed, rndf(0, 1), rndf(0, 1) < level, true };
            break;
        }
        boat_due = lerpf(22, 2, sqrtf(level)) * rndf(0.6f, 1.4f);
    }
    for (int i = 0; i < MAX_BOATS; i++) {
        Boat *b = &boat[i];
        if (!b->alive)
            continue;
        b->x += b->speed * dt;
        b->alive = b->x >= -13 && b->x <= (float)W;
        int y = lake + (int)(b->deep * (float)(H - lake));
        for (int row = 0; row < 3; row++) {
            const char *line = art[b->type][b->speed < 0][row];
            for (int k = 0; line[k]; k++)
                if (line[k] != ' ')
                    put(c, cell(b->x) + k, y - 2 + row, line[k] == '~' ? ' ' : line[k],
                        row == 2 ? 137 : b->type ? 109 : 253);
        }
    }
}

static void draw_drops(Canvas *c, const Stats *s, float dt, float wind)
{
    int   active = (int)((float)ndrop * s->down);
    float rain = clampf((s->heat - 0.3f) / 0.3f, 0, 1);     /* share that is rain */

    for (int i = 0; i < active; i++) {
        Drop *d = &drop[i];
        bool  wet = d->kind < rain;
        float vy = d->speed * (wet ? 24 : 3.5f);
        float vx = wet ? wind * 12 : wind * 6 + 1.5f * sinf(clock_ + d->kind * 40);

        d->y += vy * dt;
        d->x += vx * dt;
        if (d->y >= (float)H) {
            d->y = fmodf(d->y, (float)H);
            d->x = rndf(0, (float)W);
        }
        if (d->x >= (float)W) d->x -= (float)W;
        if (d->x < 0)         d->x += (float)W;

        int x = clampi(cell(d->x), 0, W - 1), y = cell(d->y);
        if (y >= near_top[x])
            continue;                       /* landed */
        if (wet)
            put(c, x, y, wind > 0.45f ? '\\' : '|', d->speed > 1 ? 75 : 67);
        else
            put(c, x, y, d->speed > 1 ? '*' : '.', d->speed > 1 ? 255 : 250);
    }
}

static void draw_birds(Canvas *c, float level, float dt)
{
    bird_due -= dt;
    if (level > 0 && bird_due <= 0) {
        for (int i = 0; i < MAX_BIRDS; i++) {
            if (bird[i].alive)
                continue;
            int x = rndi(W);
            bird[i] = (Bird){ (float)x, (float)near_top[x] - 1, rndf(1.5f, 6) * (rndi(3) ? 1 : -1),
                              rndf(-3.2f, -1.6f), rndf(0, 1), true };
            break;
        }
        bird_due = lerpf(6, 0.12f, sqrtf(level)) * rndf(0.6f, 1.4f);
    }
    for (int i = 0; i < MAX_BIRDS; i++) {
        Bird *b = &bird[i];
        if (!b->alive)
            continue;
        b->x += b->vx * dt;
        b->y += b->vy * dt;
        if (b->y < 0 || b->x < 0 || b->x >= (float)W) {
            b->alive = false;
            continue;
        }
        bool up = fmodf(clock_ * 2.5f + b->phase, 1) < 0.5f;
        put(c, cell(b->x), cell(b->y), up ? 'v' : '-', 223);
    }
}

static void strike(void)
{
    int x = rndi(W);
    bolt_top = H / 5;
    bolt_len = 0;
    for (int y = bolt_top; y < H && bolt_len < MAX_BOLT; y++) {
        x = clampi(x + rndi(3) - 1, 0, W - 1);
        if (y >= near_top[x])
            break;
        bolt_x[bolt_len++] = x;
    }
    bolt_age = 0;
}

static void mountains_frame(Canvas *c, const Stats *s, float dt)
{
    float wind = 0.15f + 0.85f * s->heat;

    clock_ += dt;
    cloud_x += dt * lerpf(0.6f, 7, s->heat * s->heat);
    for (int i = 0; i < NLAYERS; i++)
        scroll[i] += layer[i].speed * dt;

    bolt_age += dt;
    if (bolt_len && bolt_age > 0.35f)
        bolt_len = 0;

    draw_sky(c, s->heat);
    draw_ridges(c, bolt_len && bolt_age < 0.12f);
    lake = clampi(H - 1 - (int)(s->full * 0.21f * (float)H), 0, H - 1);
    draw_lake(c);

    if (!bolt_len && s->heat > 0.75f && rndf(0, 1) < (s->heat - 0.7f) * 2.5f * dt)
        strike();
    for (int i = 0; i < bolt_len; i++) {
        int  dx = i + 1 < bolt_len ? bolt_x[i + 1] - bolt_x[i] : 0;
        put(c, bolt_x[i], bolt_top + i, dx > 0 ? '\\' : dx < 0 ? '/' : '|', 229);
    }

    draw_boats(c, s->disk, dt);
    draw_drops(c, s, dt, wind);
    draw_birds(c, s->up, dt);
}

static void mountains_release(void)
{
    FREE(star);
    FREE(drop);
    FREE(near_top);
}

const Theme theme_mountains = {
    10, mountains_init, mountains_frame, mountains_release,
};
