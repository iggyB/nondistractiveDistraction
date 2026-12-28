/* ASCII aquarium. See aqua.h for what lives in it, and why. */
#include <string.h>

#include "aqua.h"
#include "noise.h"

/* Facing right, then left. '~' hides what is behind. */
#define ROWS 3
typedef struct { const char *art[2][ROWS]; } Shape;

static const Shape fish_shape[NSPECIES] = {
    { { { "", "><>", "" },                          { "", "<><", "" } } },
    { { { "", "><))o>", "" },                       { "", "<o((><", "" } } },
    { { { "  __ ", "\\/~o\\", "/\\__/" },           { " __  ", "/o~\\/", "\\__/\\" } } },
    { { { "", ">=={{{o>", "" },                     { "", "<o}}}==<", "" } } },
    { { { "  ,/| ", "}=)~o>", "  `\\| " },          { " |\\. ", "<o~(={", " |/' " } } },
    { { { "", ">->", "" },                          { "", "<-<", "" } } },
    { { { "  _____  ", "\\/~)))~o\\", "/\\_____/" },
        { "  _____  ", "/o~(((~\\/", "\\_____/\\" } } },
    { { { "", "=#|#|o>", "" },                      { "", "<o|#|#=", "" } } },
};
static const uint8_t fish_colour[] = { 208, 220, 75, 213, 156, 203, 117, 229, 183, 114 };

static const Shape visitor_shape[NVISITORS] = {
    { { { "    _____  __ ", "  /#=#=#\\/~o)", " ~\\\\~~~//~~~" },
        { " __  _____    ", "(o~\\/#=#=#\\  ", " ~~~\\\\~~~//~ " } } },
    { { { "        /|       ", "\\~_____/~|_____  ", "/~______________o>" },
        { "       |\\        ", "  _____|~\\_____~/", "<o______________~\\" } } },
    { { { "       _|_      ", " _____|___|____ ", "*(__o__o__o__o_)" },
        { "      _|_       ", " ____|___|_____ ", "(_o__o__o__o__)*" } } },
};
static const uint8_t visitor_colour[NVISITORS] = { 65, 66, 136 };

static void stamp(Canvas *c, const Shape *shape, float x, float y, int way, uint8_t colour)
{
    const char *const *art = shape->art[way < 0];
    int left = cell(x) - (int)strlen(art[1]) / 2;

    for (int row = 0; row < ROWS; row++)
        for (int k = 0; art[row][k]; k++)
            if (art[row][k] != ' ')
                put(c, left + k, cell(y) - 1 + row, art[row][k] == '~' ? ' ' : art[row][k], colour);
}

static void draw_water(Canvas *c)
{
    for (int x = 0; x < aqua.w; x++) {
        float wave = sinf((float)x * 0.35f + aqua.clock * 1.7f) + sinf((float)x * 0.13f - aqua.clock * 1.1f);
        put(c, x, wave > 0.4f ? 0 : 1, wave > 1.2f || wave < -1.2f ? '-' : '~', wave > 0.4f ? 45 : 38);
    }
    for (int i = 0; i < aqua.w * aqua.h / 90; i++) {    /* specks in the water */
        int x = wrap((int)(hash(i, 1) * 997) - (int)(aqua.clock * (0.5f + hash(i, 2))), aqua.w);
        put(c, x, 2 + (int)(hash(i, 3) * (float)(aqua.h - 2)), '.', 24);
    }
}

/* What grows: one plant per slot, and the more memory is in use the more slots are
 * taken, and the taller it all is. */
#define SLOT 5
static void draw_garden(Canvas *c, float full)
{
    int pan = cell(aqua.pan);

    for (int n = pan / SLOT - 1; n <= (pan + aqua.w) / SLOT + 1; n++) {
        if (hash(n, 11) > 0.12f + 0.88f * full)
            continue;
        int   x = n * SLOT + (int)(hash(n, 12) * 4) - pan, y = cell(aqua_floor((float)x));
        float kind = hash(n, 13), grown = (0.35f + 0.65f * full) * (0.5f + 0.5f * hash(n, 14));

        if (kind < 0.55f) {                             /* weed */
            int tall = 1 + (int)(grown * (float)aqua.h * 0.45f);
            for (int k = 0; k < tall; k++) {
                float sway = sinf(aqua.clock * 0.9f + (float)k * 0.5f + (float)n);
                put(c, x + (int)(sway * 1.4f * (float)k / (float)tall), y - k, (k + n) % 2 ? ')' : '(',
                    kind < 0.3f ? 28 : 64);
            }
        } else if (kind < 0.75f) {                      /* branching coral */
            int tall = 1 + (int)(grown * 4);
            for (int k = 0; k <= tall; k++) {
                put(c, x, y - k, '|', 168);
                if (k > 0)
                    put(c, x - k, y - k, '\\', 168), put(c, x + k, y - k, '/', 168);
            }
        } else if (kind < 0.9f) {                       /* brain coral */
            put_str(c, x - 2, y - 1, ".---.", 173);
            put_str(c, x - 2, y, "(%&%)", 173);
        } else {
            put_str(c, x - 1, y, "\\*/", 209);          /* starfish */
        }
    }
}

static void draw_floor(Canvas *c)
{
    int pan = cell(aqua.pan);

    for (int x = 0; x < aqua.w; x++)
        for (int top = cell(aqua_floor((float)x)), y = top > 0 ? top : 0; y < aqua.h; y++) {
            float h = hash(x + pan, y - top + 900);
            put(c, x, y, h < 0.30f ? '.' : h < 0.42f ? ':' : h < 0.50f ? ',' : h < 0.53f ? 'o' : ' ',
                y == top ? 180 : 137);
        }
}

static void aquarium_frame(Canvas *c, const Stats *s, float dt)
{
    aqua_step(s, dt);
    draw_water(c);
    if (aqua.visitor.alive)
        stamp(c, &visitor_shape[aqua.visitor.kind], aqua.visitor.x, aqua.visitor.y, aqua.visitor.way,
              visitor_colour[aqua.visitor.kind]);
    draw_floor(c);
    draw_garden(c, s->full);

    for (int i = 0; i < MAX_FLAKES; i++)
        if (aqua.flake[i].alive)
            put(c, cell(aqua.flake[i].x), cell(aqua.flake[i].y), i % 3 ? '\'' : '*', i % 2 ? 214 : 180);
    for (int i = 0; i < aqua.nfish; i++) {
        const Fish *f = &aqua.fish[i];
        stamp(c, &fish_shape[f->species], f->x, f->y, f->way, fish_colour[f->id % (int)sizeof fish_colour]);
    }
    for (int i = 0; i < MAX_CRABS; i++) {
        const Crab *k = &aqua.crab[i];
        if (!k->alive)
            continue;
        int  x = cell(k->x) - 3, y = cell(aqua_floor(k->x));
        bool step = fmodf(aqua.clock * 3, 2) < 1;
        put_str(c, x, y - 1, k->digging && step ? "\\/o_o\\/" : "(\\o_o/)", 203);
        put_str(c, x + 1, y, step ? "/|\"|\\" : "\\|\"|/", 203);
    }
    for (int i = 0; i < MAX_GRAINS; i++)
        if (aqua.grain[i].life > 0)
            put(c, cell(aqua.grain[i].x), cell(aqua.grain[i].y), '.', 222);
    for (int i = 0; i < MAX_BUBBLES; i++) {
        const Bubble *b = &aqua.bubble[i];
        if (b->alive)
            put(c, cell(b->x), cell(b->y), b->size > 0.7f ? 'O' : b->size > 0.3f ? 'o' : '.', 159);
    }
}

static void aquarium_release(void)
{
}

const Theme theme_aquarium = { 12, aqua_init, aquarium_frame, aquarium_release };
