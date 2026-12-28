/* Night city. One building per CPU core: the share of lit windows is that core's
 * load. Cars driving right are download traffic, cars driving left are upload.
 * Lit windows in the distance are memory in use, and trains are disk traffic. */
#include <stdio.h>

#include "noise.h"
#include "theme.h"
#include "traffic.h"

#define MIN_SLOT 6      /* narrowest building plus gap */
#define MAX_WIDTH 15
#define ROAD_ROWS 5     /* kerb, lane, divider, lane, railway */

typedef struct {
    int    x, width, height;
    int    cols, rows;              /* windows */
    int    first_core, ncores;
    float *threshold;               /* a window is lit when load exceeds this */
    uint8_t *tint;
    float  blink;
} Building;

typedef struct { int x, y; float phase; } Star;

static const char *const car_right[] = { "[oo>", "(_o>", "[####]=o>", "[==|==]=o>" };
static const char *const car_left[]  = { "<oo]", "<o_)", "<o=[####]", "<o=[==|==]" };
static const int     car_len[]    = { 4, 4, 9, 10 };
static const uint8_t car_colour[] = { 75, 114, 180, 146, 173, 109, 252 };
static const uint8_t lit_colour[] = { 220, 221, 228, 214, 222, 229 };

static int       W, H, ground;      /* ground = row just below the buildings */
static int       max_lift, pan;     /* camera: how far up it may go, and sideways */
static Building *bld;
static int       nbld;
static float    *thresholds;
static uint8_t  *tints;
static int      *far_top;           /* distant skyline */
static Star     *star;
static int       nstar;
static Lane      right, left, rail;
static float     clock_;
static bool      numbered;          /* every core has its own building */

static void city_init(int w, int h, const Stats *s)
{
    W = w;
    H = h;
    max_lift = clampi(h / 6, 0, 8);
    ground = h - ROAD_ROWS - max_lift;  /* room for buildings at the highest lift */
    clock_ = 0;
    right.n = left.n = rail.n = 0;
    right.gap = left.gap = rail.gap = 0;

    nbld = clampi(s->ncores, 1, w / MIN_SLOT > 0 ? w / MIN_SLOT : 1);
    numbered = nbld == s->ncores;
    bld = renew(bld, (size_t)nbld, sizeof *bld);

    int sky = ground > 0 ? ground : 0;
    int total = 0;
    for (int i = 0; i < nbld; i++) {
        Building *b = &bld[i];
        int x0 = i * w / nbld, slot = (i + 1) * w / nbld - x0;
        int widest = clampi(slot - 1, 1, MAX_WIDTH);

        b->width = widest - (widest > 7 ? rndi(widest - 6) : 0);
        b->width -= (b->width + 1) % 2;             /* odd: windows sit evenly */
        b->x = x0 + (slot - b->width) / 2;
        b->height = clampi((int)((float)sky * rndf(0.35f, 0.8f)), 3, 60);
        b->cols = (b->width - 1) / 2;
        b->rows = b->height - 2;                    /* roof above, door row below */
        b->first_core = i * s->ncores / nbld;
        b->ncores = (i + 1) * s->ncores / nbld - b->first_core;
        b->blink = rndf(0, 1);
        total += b->cols * b->rows;
    }

    /* Thresholds are an even spread in random order, so the lit share matches the
     * load exactly and a window does not flicker while the load is steady. */
    thresholds = renew(thresholds, (size_t)total, sizeof *thresholds);
    tints = renew(tints, (size_t)total, sizeof *tints);
    int used = 0;
    for (int i = 0; i < nbld; i++) {
        Building *b = &bld[i];
        int n = b->cols * b->rows;
        b->threshold = thresholds + used;
        b->tint = tints + used;
        used += n;
        for (int k = 0; k < n; k++) {
            int j = rndi(k + 1);
            b->threshold[k] = b->threshold[j];
            b->threshold[j] = ((float)k + 0.5f) / (float)n;
            b->tint[k] = lit_colour[rndi(sizeof lit_colour)];
        }
    }

    far_top = renew(far_top, (size_t)w, sizeof *far_top);
    for (int x = 0; x < w;) {           /* heights above the ground */
        int top = (int)((float)sky * rndf(0.35f, 0.9f));
        for (int n = 4 + rndi(8); n > 0 && x < w; n--)
            far_top[x++] = top;
    }

    nstar = w * sky / 70;
    star = renew(star, (size_t)nstar, sizeof *star);
    for (int i = 0; i < nstar; i++)
        star[i] = (Star){ rndi(w), rndi(sky), rndf(0, 60) };
}

static void draw_sky(Canvas *c, float mem)
{
    static const char *const moon[] = { " _.. ", "( ` )", " `-' " };

    for (int i = 0; i < nstar; i++) {
        float p = fmodf(clock_ + star[i].phase, 60);
        int   x = wrap(star[i].x - (int)(clock_ * 0.2f), W);
        if (p < 0.4f)
            put(c, x, star[i].y, '*', 255);
        else
            put(c, x, star[i].y, '.', i % 3 ? 240 : 248);
    }
    if (W >= 40 && ground >= 14) {              /* the moon crosses the sky */
        int x = W - wrap((int)(clock_ * 0.4f) + W / 5, W + 6);
        for (int i = 0; i < 3; i++)
            put_str(c, x, 2 + i, moon[i], 230);
    }

    for (int x = 0; x < W; x++) {
        int wx = wrap(x + pan / 2, W), top = ground - far_top[wx];
        for (int y = top; y < ground; y++) {
            int  up = ground - y;
            bool window = wx % 2 && up % 2, lit = window && hash(wx, up) < mem;
            put(c, x, y, y == top ? '_' : window ? '.' : ' ', lit ? 137 : 236);
        }
    }
}

static void draw_building(Canvas *c, const Building *b, int left_x, float load)
{
    int top = ground - b->height, r = left_x + b->width - 1;
    uint8_t wall = load > 0.9f ? 250 : 243;

    for (int x = left_x; x <= r; x++)
        put(c, x, top, x == left_x || x == r ? ' ' : '_', wall);

    for (int y = top + 1; y < ground; y++) {
        for (int x = left_x + 1; x < r; x++)
            put(c, x, y, ' ', 0);
        put(c, left_x, y, '|', wall);
        put(c, r, y, '|', wall);
    }
    for (int i = 0; i < b->cols * b->rows; i++) {
        int x = left_x + 1 + 2 * (i % b->cols), y = top + 1 + i / b->cols;
        if (load > b->threshold[i])
            put(c, x, y, '#', b->tint[i]);
        else
            put(c, x, y, '.', 237);
    }

    if (numbered && b->width >= 5) {                /* core number over the door */
        char num[12];
        int  n = snprintf(num, sizeof num, "%d", b->first_core);
        if (n <= b->width - 2)
            put_str(c, left_x + (b->width - n) / 2, ground - 1, num, 240);
    }
    int mid = left_x + b->width / 2;
    if (b->height % 3 == 0 || load > 0.9f)
        put(c, mid, top - 1, '|', wall);
    if (load > 0.9f && fmodf(clock_ + b->blink, 1) < 0.5f)
        put(c, mid, top - 2, '*', 196);
}

static void drive(Lane *l, float level, float dt)
{
    if (!lane_move(l, level, dt, W))
        return;
    int type = rndf(0, 1) < 0.1f + 0.5f * level ? 2 + rndi(2) : rndi(2);
    lane_add(l, level, (Car){ .type = type, .len = car_len[type],
                              .colour = car_colour[rndi(sizeof car_colour)] });
}

static void draw_lane(Canvas *c, const Lane *l, int y, bool to_right)
{
    for (int i = 0; i < l->n; i++) {
        const Car  *car = &l->car[i];
        int         n = car->len;
        const char *s = to_right ? car_right[car->type] : car_left[car->type];
        int         x = to_right ? cell(car->x) : W - n - cell(car->x);

        for (int k = 0; k < n; k++) {
            bool front = to_right ? k == n - 1 : k == 0;
            bool back  = to_right ? k == 0 : k == n - 1;
            put(c, x + k, y, s[k], front ? 230 : back ? 160 : (uint8_t)car->colour);
        }
    }
}

/* The railway is the near edge of the road. */
static void draw_trains(Canvas *c, float level, float dt, int y)
{
    static const char wagon[][7] = { "[###]-", "(===)-", "[|||]-", "\\ooo/-" };
    static const char engine[] = "[_##D>";
    static const uint8_t paint[] = { 67, 137, 101, 138 };

    if (lane_move(&rail, level, dt, W)) {
        int wagons = 1 + (int)(level * 7) + rndi(2);
        lane_add(&rail, level, (Car){ .type = rndi(1000), .len = 6 * (wagons + 1) });
        rail.gap += lerpf(60, 6, level);
    }
    for (int i = 0; i < rail.n; i++) {
        const Car *t = &rail.car[i];
        for (int k = 0; k < t->len; k++) {
            int  n = k / 6, x = cell(t->x) + k, kind = (int)(hash(t->type, n) * 4);
            bool front = k >= t->len - 6;
            put(c, x, y, front ? engine[k % 6] : wagon[kind][k % 6],
                k == t->len - 1 ? 230 : front ? 173 : paint[kind]);
        }
    }
}

static void city_frame(Canvas *c, const Stats *s, float dt)
{
    clock_ += dt;
    pan = (int)(clock_ / 1.5f);
    ground = H - ROAD_ROWS - bounce(clock_ / 8, max_lift);
    draw_sky(c, s->full);

    for (int i = 0; i < nbld; i++) {
        float load = 0;
        for (int k = 0; k < bld[i].ncores; k++)
            load += s->core[bld[i].first_core + k];
        load /= (float)bld[i].ncores;
        int x = wrap(bld[i].x - pan, W);
        draw_building(c, &bld[i], x, load);
        if (x + bld[i].width > W)               /* the ring's end is its start */
            draw_building(c, &bld[i], x - W, load);
    }

    for (int x = 0; x < W; x++) {
        put(c, x, ground, '=', 239);
        if ((x + pan) % 8 < 4)
            put(c, x, ground + 2, '-', 242);
        put(c, x, ground + 4, '=', 239);
        for (int y = ground + 5; y < H; y++) {  /* the river in front */
            int h = (x * 13 + y * 29 + (int)(clock_ * 1.5f) * (y % 2 ? 7 : 11)) % 17;
            if (h < 3)
                put(c, x, y, h ? '~' : '-', h ? 24 : 31);
        }
    }
    drive(&right, s->down, dt);
    drive(&left, s->up, dt);
    draw_lane(c, &right, ground + 1, true);
    draw_lane(c, &left, ground + 3, false);
    draw_trains(c, s->disk, dt, ground + 4);
}

static void city_release(void)
{
    FREE(bld);
    FREE(thresholds);
    FREE(tints);
    FREE(far_top);
    FREE(star);
}

const Theme theme_city = {
    10, city_init, city_frame, city_release,
};
