/* ASCII kart race. See kart.h for what the CPU, memory, network and disks do. */
#include <stdio.h>
#include <string.h>

#include "kart.h"
#include "noise.h"

/* Colours of a course: ground, its texture, road edge, background, scenery. */
static const struct {
    uint8_t ground, tuft, kerb1, kerb2, hills, plant, trunk;
    const char *texture;
    char shape;                     /* of the scenery: see draw_scenery */
} look[NCOURSES] = {
    [MEADOW] = { 28, 34, 196, 255, 65, 34, 94, "\"',", 't' },
    [DESERT] = { 136, 178, 202, 230, 130, 71, 71, ".,:", 'c' },
    [SNOW]   = { 250, 255, 33, 255, 146, 79, 94, ".*'", 'p' },
    [CITY]   = { 237, 240, 201, 51, 61, 228, 244, ".:.", 'b' },
    [BEACH]  = { 180, 223, 208, 255, 37, 40, 137, ".o,", 'l' },
    [LAVA]   = { 88, 202, 214, 160, 124, 240, 238, "~.^", 'r' },
    [STARS]  = { 55, 141, 201, 226, 55, 226, 0, ".+*", 's' },
};

static const uint8_t driver[] = { 196, 40, 220, 75, 208, 177, 51, 213 };

static void ascii_kart_init(int w, int h, const Stats *s)
{
    (void)s;
    kart_init(w, h);
}

static void draw_background(Canvas *c)
{
    int w = kart.w, shift = cell(kart.heading), slow = cell(kart.heading / 2);

    for (int i = 0; i < w * kart.horizon / 50; i++) {
        int x = wrap((int)(hash(i, 1) * (float)w) - slow, w);
        put(c, x, (int)(hash(i, 2) * (float)kart.horizon), i % 5 ? '.' : '*', i % 3 ? 240 : 250);
    }
    for (int x = 0; x < w; x++) {               /* hills on the horizon */
        float here = noise1((float)(x + shift) / 13, 700 + kart.course);
        float next = noise1((float)(x + shift + 1) / 13, 700 + kart.course);
        int   tall = (int)(here * (float)kart.horizon * 0.5f), then = (int)(next * (float)kart.horizon * 0.5f);
        int   top = kart.horizon - 1 - tall;
        for (int y = top; y < kart.horizon; y++)
            put(c, x, y, y > top ? ' ' : then > tall ? '/' : then < tall ? '\\' : '_', look[kart.course].hills);
    }
    for (int i = 0; i < MAX_BALLOONS; i++) {
        static const char *const art[] = { " .-. ", "(:::)", " \\_/ ", "  u  " };
        const Balloon *b = &kart.balloon[i];
        int x, y;
        kart_balloon(b, &x, &y);
        for (int row = 0; b->alive && row < 4 && y + row - 2 < kart.horizon; row++)
            for (int k = 0; k < 5; k++)
                if (art[row][k] != ' ')
                    put(c, x + k - 2, y + row - 2, art[row][k], driver[b->id % 8]);
    }
}

static void draw_road(Canvas *c)
{
    for (int y = kart.horizon; y < kart.h; y++) {
        float z = kart.row_z[y], place, mid = kart.row_mid[y], half = kart.row_half[y];
        int   course = kart_course_at(z < VIEW ? z : VIEW, &place);
        int   left = cell(mid - half), right = cell(mid + half);
        bool  stripe = (int)(place / 5) % 2;
        int   along = (int)(place * 1.2f);      /* texture is fixed to the ground */

        for (int x = 0; x < kart.w; x++) {
            if (x > left && x < right)
                continue;
            int   across = cell(((float)x - mid) / half * 14);
            float h = hash(across, along + 7000);
            if (h < 0.16f)
                put(c, x, y, look[course].texture[(int)(h * 18.7f)],
                    stripe ? look[course].ground : look[course].tuft);
        }
        int kerb = 1 + (int)(half / 14);
        for (int k = 0; k < kerb; k++) {
            put(c, left - k, y, stripe ? '#' : '=', stripe ? look[course].kerb1 : look[course].kerb2);
            put(c, right + k, y, stripe ? '#' : '=', stripe ? look[course].kerb1 : look[course].kerb2);
        }
        if ((int)(place / 4) % 2 && z < 90)
            put(c, cell(mid), y, half > 20 ? '|' : ':', 250);
        if (course == STARS)                    /* a road of coloured light */
            for (int lane = 1; lane < 6; lane++)
                put(c, cell(mid - half + 2 * half * (float)lane / 6), y, '|',
                    (uint8_t[]){ 196, 208, 226, 46, 51, 129 }[(lane + (int)(place / 6)) % 6]);
        if (place < 3 && z < VIEW)              /* finish line */
            for (int x = left + 1; x < right; x++)
                put(c, x, y, (x / 2 + y) % 2 ? '#' : ' ', 255);
    }
}

/* Put text centred on x with its last line at y. */
static void stamp(Canvas *c, float x, int y, const char *const *art, int n, uint8_t colour)
{
    int w = 0;
    for (int i = 0; i < n; i++)
        w = (int)strlen(art[i]) > w ? (int)strlen(art[i]) : w;
    for (int i = 0; i < n; i++)
        for (int k = 0; art[i][k]; k++)
            if (art[i][k] != ' ')
                put(c, cell(x) - w / 2 + k, y - n + 1 + i, art[i][k] == '~' ? ' ' : art[i][k], colour);
}

static void draw_kart(Canvas *c, float x, int y, float scale, int id, float spin, float lean)
{
    /* '~' is a blank that covers what is behind. */
    static const char *const big[4][5] = {
        { "  /\\_/\\  ", " (~o~o~) ", " _/###\\_ ", "[]#####[]", "[]=vVv=[]" },
        { "   ___   ", "  (~~~)  ", " _/###\\_ ", "[]#####[]", "[]=vVv=[]" },
        { "  ()_()  ", "  (~~~)  ", " _/###\\_ ", "[]#####[]", "[]=vVv=[]" },
        { "    !    ", "  [~~~]  ", " _/###\\_ ", "[]#####[]", "[]=vVv=[]" },
    };
    static const char *const side[] = { "   ___   ", "  (~~o)  ", " _/###\\=>", "(@)###(@)" };
    static const char *const mid[]  = { " (_) ", "[###]", "[]=[]" };
    static const char *const small[] = { " o ", "[#]" };
    uint8_t colour = driver[id % 8];

    if (scale > 3.4f) {
        if (spin > 0 && fmodf(spin * 4, 1) < 0.5f)
            stamp(c, x, y, side, 4, colour);
        else
            stamp(c, x + lean * 1.4f, y, big[id % 4], 5, colour);
    } else if (scale > 1.4f) {
        stamp(c, x, y, spin > 0 && fmodf(spin * 4, 1) < 0.5f ? small : mid,
              spin > 0 && fmodf(spin * 4, 1) < 0.5f ? 2 : 3, colour);
    } else {
        stamp(c, x, y, small, scale > 0.8f ? 2 : 1, colour);
    }
}

static void draw_scenery(Canvas *c, const Visible *v, float x, int y, float scale)
{
    int     tall = clampi((int)(scale * (1.4f + (float)(v->id % 5) * 0.22f)), 1, 14), cx = cell(x);
    uint8_t leaf = look[v->course].plant, trunk = look[v->course].trunk;

    switch (look[v->course].shape) {
    case 't': case 'l': {                       /* round tree, palm */
        bool palm = look[v->course].shape == 'l';
        for (int i = 0; i < (tall + 1) / 2; i++)
            put(c, cx, y - i, '|', trunk);
        for (int i = (tall + 1) / 2; i <= tall; i++) {
            int half = palm ? (i == tall ? 1 : (tall - i) * 2 + 1) : tall / 2 + (i == tall ? 0 : 1);
            if (palm && i < tall - 1)
                put(c, cx, y - i, '|', trunk);
            else
                for (int k = -half; k <= half; k++)
                    put(c, cx + k, y - i, palm ? (k < 0 ? '/' : k > 0 ? '\\' : 'Y') : (k + i + v->id) % 3 ? '&' : '@', leaf);
        }
        break;
    }
    case 'p':                                   /* fir */
        put(c, cx, y, '|', trunk);
        for (int i = 1; i <= tall; i++)
            for (int k = -(tall - i); k <= tall - i; k++)
                put(c, cx + k, y - i, k == -(tall - i) ? '/' : k == tall - i ? '\\' : '^', leaf);
        put(c, cx, y - tall, 'A', 255);
        break;
    case 'c':                                   /* cactus */
        for (int i = 0; i < tall; i++)
            put(c, cx, y - i, '#', leaf);
        if (tall > 3) {
            put(c, cx - 1, y - tall / 2, '=', leaf), put(c, cx - 2, y - tall / 2 - 1, '#', leaf);
            put(c, cx + 1, y - tall / 2 - 1, '=', leaf), put(c, cx + 2, y - tall / 2 - 2, '#', leaf);
        }
        break;
    case 'b':                                   /* tower with lights */
        tall = tall * 3 / 2;
        for (int i = 0; i < tall; i++)
            for (int k = -tall / 3; k <= tall / 3; k++) {
                bool wall = abs(k) == tall / 3, lit = hash(k + v->id, i) < 0.45f;
                put(c, cx + k, y - i, i == tall - 1 ? '_' : wall ? '|' : lit ? '#' : ' ', wall ? trunk : leaf);
            }
        break;
    case 'r':                                   /* rock with a glowing top */
        for (int i = 0; i < tall; i++)
            for (int k = -(tall - i) / 2; k <= (tall - i) / 2; k++)
                put(c, cx + k, y - i, i == tall - 1 ? '*' : k < 0 ? '/' : k > 0 ? '\\' : '#', i >= tall - 2 ? 208 : leaf);
        break;
    default:                                    /* hovering star */
        put(c, cx, y - tall, '*', leaf);
        if (tall > 2) {
            put(c, cx - 1, y - tall, '-', leaf), put(c, cx + 1, y - tall, '-', leaf);
            put(c, cx, y - tall - 1, '|', leaf), put(c, cx, y - tall + 1, '|', leaf);
        }
    }
}

static void draw_visible(Canvas *c, const Visible *v)
{
    static const char *const coin[2][2] = { { "/$\\", "\\_/" }, { " | ", " | " } };
    static const char *const gift[] = { ".-+-.", "|~|~|", "|-+-|", "'-+-'" };
    float x, fy, scale;

    kart_project(v->z, v->x, &x, &fy, &scale);
    int y = cell(fy);
    switch (v->type) {
    case RIVAL: draw_kart(c, x, y, scale, v->id, v->spin, 0); break;
    case SCENERY: draw_scenery(c, v, x, y, scale); break;
    case COIN:
        if (scale > 3)
            stamp(c, x, y, coin[(int)(kart.clock * 4 + v->z) % 2], 2, 220);
        else
            put(c, cell(x), y, scale > 1 ? 'o' : '.', 220);
        break;
    case GIFT: {
        uint8_t colour = (uint8_t[]){ 201, 51, 226, 46 }[(int)(kart.clock * 6 + v->x + 9) % 4];
        if (scale > 3)
            stamp(c, x, y, gift, 4, colour);
        else
            put(c, cell(x), y, scale > 0.8f ? '#' : '+', colour);
        break;
    }
    case PAD:
        for (int k = -(int)(scale * 1.3f); k <= (int)(scale * 1.3f); k++)
            put(c, cell(x) + k, y, '^', fmodf(kart.clock * 6, 2) < 1 ? 51 : 231);
        break;
    case PEEL: put(c, cell(x), y, scale > 2 ? 'A' : ',', 226); break;
    case SHOT:
        put(c, cell(x), y - 1, scale > 1.5f ? '@' : '*', 47);
        if (scale > 2.5f)
            put(c, cell(x) - 1, y - 1, '(', 40), put(c, cell(x) + 1, y - 1, ')', 40);
        break;
    case GATE: {                                /* start and finish */
        float half = 5.8f * scale;
        int   high = (int)(scale * 3.4f) + 1;
        for (int i = 0; i <= high; i++) {
            put(c, cell(x - half), y - i, '|', 255);
            put(c, cell(x + half), y - i, '|', 255);
        }
        for (int row = 0; row <= high / 5; row++)
            for (int px = cell(x - half); px <= cell(x + half); px++)
                put(c, px, y - high + row, (px / 2 + row) % 2 ? '#' : ' ', 255);
        break;
    }
    }
}

static void ascii_kart_frame(Canvas *c, const Stats *s, float dt)
{
    kart_step(s, dt);
    draw_background(c);
    draw_road(c);

    bool  drawn = false;
    float x, fy, scale;
    kart_project(kart.z, kart.x, &x, &fy, &scale);
    for (int i = 0; i <= kart.nseen; i++) {
        if (!drawn && (i == kart.nseen || kart.seen[i].z < kart.z)) {
            int y = clampi(cell(fy), 0, kart.h - 1);
            drawn = true;
            if (kart.boost > 0)
                for (int k = -2; k <= 2; k++)
                    put(c, cell(x) + k * 2, y + 1, rndi(2) ? '^' : '*', rndi(2) ? 214 : 226);
            draw_kart(c, x, y, scale > 3.5f ? scale : 3.5f, 0, kart.spin, kart.lean);
            if (kart.sparkle < 0.4f)
                for (int k = 0; k < 6; k++)
                    put(c, cell(x) - 7 + rndi(15), y - rndi(7), '+', 229);
        }
        if (i < kart.nseen)
            draw_visible(c, &kart.seen[i]);
    }

    char line[64];
    int  tx, ty, n = snprintf(line, sizeof line, " LAP %d  PLACE %d/8  COINS %d ",
                              kart.lap + 1, kart.place, kart.coins);
    roam(kart.clock, 1, c->w, c->h, n, &tx, &ty);
    put_str(c, tx, ty, line, 250);
}

const Theme theme_kart = { 15, ascii_kart_init, ascii_kart_frame, kart_release };
