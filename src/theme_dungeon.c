/* ASCII dungeon, in the old style. See dungeon.h for what drives it. */
#include <stdio.h>

#include "dungeon.h"
#include "noise.h"

/* Dark to bright, for walls and for the floor. */
static const struct { uint8_t wall[4], floor[4]; } look[NLOOKS] = {
    { { 95, 137, 180, 223 }, { 237, 94, 137, 179 } },     /* stone */
    { { 60, 97, 140, 183 },  { 237, 60, 97, 140 } },      /* crypt */
    { { 22, 64, 107, 150 },  { 237, 22, 64, 107 } },      /* moss */
    { { 24, 67, 110, 153 },  { 237, 24, 67, 110 } },      /* ice */
    { { 88, 124, 166, 215 }, { 237, 52, 88, 130 } },      /* embers */
    { { 58, 100, 143, 186 }, { 237, 58, 100, 143 } },     /* library */
};
static const struct { char ch; uint8_t colour; } monster[NMONSTERS] = {
    [RAT] = { 'r', 137 }, [BAT] = { 'b', 140 }, [SLIME] = { 's', 83 }, [SPIDER] = { 'x', 203 },
    [SKELETON] = { 'k', 255 }, [GOBLIN] = { 'g', 113 }, [GHOST] = { 'G', 159 }, [OGRE] = { 'O', 208 },
};
static const struct { char ch; uint8_t colour; } item[NITEMS] = {
    [COINS] = { '$', 220 }, [GEM] = { '*', 87 }, [POTION] = { '!', 205 }, [SCROLL] = { '?', 230 }, [CHEST] = { '=', 214 },
};
static const uint8_t spell[NSPELLS] = { 208, 123, 227 };

static void ascii_dungeon_init(int w, int h, const Stats *s)
{
    (void)w, (void)h, (void)s;
    dungeon_init();
}

static void draw_spot(Canvas *c, int sx, int sy, int x, int y)
{
    const Spot *p = dungeon_spot(x, y);
    float grain = hash(x, y);
    bool  lit = p->light > 0.02f;
    int   level = clampi((int)(p->light * 3.6f + grain * 0.8f), 0, 3);
    uint8_t wall = lit ? look[dungeon.look].wall[level] : grain < 0.5f ? 238 : 239;
    uint8_t ground = lit ? look[dungeon.look].floor[clampi(level + 1, 1, 3)] : 236;

    if (!p->seen)
        return;
    switch (p->tile) {
    case WALL: put(c, sx, sy, grain < 0.12f ? '%' : '#', wall); break;
    case FLOOR: put(c, sx, sy, grain < 0.86f ? '.' : grain < 0.92f ? ',' : grain < 0.96f ? '\'' : '`', ground); break;
    case DOOR: put(c, sx, sy, p->open > 0.5f ? '/' : '+', lit ? 215 : 94); break;
    case POOL: put(c, sx, sy, hash(x + (int)(dungeon.clock * 2), y) < 0.4f ? '-' : '~',
                   dungeon.look == 4 ? (lit ? 208 : 88) : lit ? 39 : 24); break;
    case PILLAR: put(c, sx, sy, 'I', lit ? 252 : 241); break;
    case STAIRS: put(c, sx, sy, '>', lit ? 231 : 246); break;
    }
}

static void dungeon_frame(Canvas *c, const Stats *s, float dt)
{
    float reach = clampf((float)c->h * 0.27f, 4, 10);
    dungeon_step(s, dt, reach * 2, reach);

    const Hero *h = &dungeon.hero;
    int left = cell(dungeon.cam_x + 0.5f) - c->w / 2, top = cell(dungeon.cam_y + 0.5f) - c->h / 2;

    for (int y = 0; y < c->h; y++)
        for (int x = 0; x < c->w; x++)
            draw_spot(c, x, y, left + x, top + y);

    for (int i = 0; i < MAX_ITEMS; i++) {
        const Item *k = &dungeon.item[i];
        if (k->alive && dungeon.map[k->y][k->x].seen)
            put(c, k->x - left, k->y - top, item[k->type].ch,
                fmodf(dungeon.clock + (float)i * 0.3f, 1.2f) < 0.15f ? 231 : item[k->type].colour);
    }
    for (int i = 0; i < MAX_MONSTERS; i++) {
        const Monster *m = &dungeon.monster[i];
        if (m->alive && dungeon.map[m->ty][m->tx].light > 0.02f)
            put(c, cell(m->x + 0.5f) - left, cell(m->y + 0.5f) - top, monster[m->type].ch,
                m->hurt > 0 ? 196 : monster[m->type].colour);
    }

    int hx = cell(h->x + 0.5f) - left, hy = cell(h->y + 0.5f) - top;
    if (h->dead >= 0)
        put(c, hx, hy, '+', 250);
    else
        put(c, hx, hy, '@', h->hurt > 0 ? 196 : 231);
    if (h->swing > 0)
        put(c, hx + h->aim_x, hy + h->aim_y, h->aim_x ? '-' : '|', 231);

    for (int i = 0; i < MAX_SPELLS; i++) {
        const Spell *b = &dungeon.spell[i];
        for (int k = 0; b->alive && k < 3; k++)
            put(c, cell(b->x - b->vx * 0.05f * (float)k + 0.5f) - left, cell(b->y - b->vy * 0.05f * (float)k + 0.5f) - top,
                "*+."[k], spell[b->type]);
    }
    for (int i = 0; i < MAX_BURSTS; i++) {
        const Burst *b = &dungeon.burst[i];
        if (b->age <= 0 || b->age > 0.5f)
            continue;
        for (int k = 0; k < 8; k++) {
            float a = (float)k * 0.7854f, r = b->age * 7;
            put(c, cell(b->x + 0.5f + 2 * r * cosf(a)) - left, cell(b->y + 0.5f + r * sinf(a)) - top, b->age < 0.25f ? '*' : '.',
                b->type < NSPELLS ? spell[b->type] : b->type == NSPELLS ? 160 : 229);
        }
    }

    char line[160];
    int  x, y, n = dungeon_caption(line, sizeof line);
    if (n > c->w)
        n = snprintf(line, sizeof line, "HP %d", (int)h->hp);
    roam(dungeon.clock, 1, c->w, c->h, n, &x, &y);
    put_str(c, x, y, line, 250);
}

static void dungeon_release(void)
{
}

const Theme theme_dungeon = { 12, ascii_dungeon_init, dungeon_frame, dungeon_release };
