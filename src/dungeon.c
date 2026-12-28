#include "dungeon.h"

#include <stdio.h>
#include <string.h>

#include "noise.h"

#define ROOMS_X 5
#define ROOMS_Y 4
#define FAR 9999

typedef struct { int x, y, w, h; } Room;        /* the floor, without the walls */

Dungeon dungeon;
static int      dist[MAPH][MAPW];               /* steps from the hero */
static uint8_t  from[MAPH][MAPW];               /* direction the step came from */
static float    spawn_due, item_due, spell_due, door_due;
static int      next_burst;

static const int step_x[4] = { 1, -1, 0, 0 }, step_y[4] = { 0, 0, 1, -1 };

static bool inside(int x, int y)
{
    return x >= 0 && y >= 0 && x < MAPW && y < MAPH;
}

const Spot *dungeon_spot(int x, int y)
{
    static const Spot nothing;
    return inside(x, y) ? &dungeon.map[y][x] : &nothing;
}

static bool can_walk(int x, int y)
{
    int t = dungeon_spot(x, y)->tile;
    return t == FLOOR || t == DOOR || t == STAIRS;
}

/* Walking distance from the hero to everywhere. */
static void measure(void)
{
    static int queue[MAPW * MAPH];
    int head = 0, tail = 0;

    for (int y = 0; y < MAPH; y++)
        for (int x = 0; x < MAPW; x++)
            dist[y][x] = FAR;
    dist[dungeon.hero.ty][dungeon.hero.tx] = 0;
    queue[tail++] = dungeon.hero.ty * MAPW + dungeon.hero.tx;
    while (head < tail) {
        int x = queue[head] % MAPW, y = queue[head] / MAPW;
        head++;
        for (int d = 0; d < 4; d++) {
            int nx = x + step_x[d], ny = y + step_y[d];
            if (can_walk(nx, ny) && dist[ny][nx] == FAR) {
                dist[ny][nx] = dist[y][x] + 1;
                from[ny][nx] = (uint8_t)d;
                queue[tail++] = ny * MAPW + nx;
            }
        }
    }
}

/* ---- Building a level ------------------------------------------------------ */

static void carve(int x, int y)
{
    if (dungeon.map[y][x].tile == ROCK)
        dungeon.map[y][x].tile = FLOOR;
}

static void dig(const Room *a, const Room *b)   /* a passage from middle to middle */
{
    int x = a->x + a->w / 2, y = a->y + a->h / 2, tx = b->x + b->w / 2, ty = b->y + b->h / 2;
    bool sideways = abs(tx - x) > abs(ty - y);
    int  half = sideways ? (x + tx) / 2 : (y + ty) / 2;     /* bends half way */

    if (sideways) {
        for (; x < half; x++) carve(x, y);
        for (; y != ty; y += ty > y ? 1 : -1) carve(x, y);
        for (; x <= tx; x++) carve(x, y);
    } else {
        for (; y < half; y++) carve(x, y);
        for (; x != tx; x += tx > x ? 1 : -1) carve(x, y);
        for (; y <= ty; y++) carve(x, y);
    }
}

static void furnish(const Room *r)
{
    if (r->w < 9 || r->h < 7)
        return;
    int kind = rndi(5);
    if (kind == 0) {                            /* a pool, with room to walk around it */
        for (int y = 2; y < r->h - 2; y++)
            for (int x = 2; x < r->w - 2; x++) {
                float u = ((float)x + 0.5f - (float)r->w / 2) / ((float)r->w / 2 - 1.5f);
                float v = ((float)y + 0.5f - (float)r->h / 2) / ((float)r->h / 2 - 1.5f);
                if (u * u + v * v < 1)
                    dungeon.map[r->y + y][r->x + x].tile = POOL;
            }
    } else if (kind < 3) {                      /* columns */
        for (int y = 2; y < r->h - 1; y += 3)
            for (int x = 2; x < r->w - 1; x += 3)
                dungeon.map[r->y + y][r->x + x].tile = PILLAR;
    }
}

static void new_level(void)
{
    Room room[ROOMS_Y][ROOMS_X];

    memset(dungeon.map, 0, sizeof dungeon.map);
    memset(dungeon.monster, 0, sizeof dungeon.monster);
    memset(dungeon.item, 0, sizeof dungeon.item);
    memset(dungeon.spell, 0, sizeof dungeon.spell);
    dungeon.here = 0;
    dungeon.look = (dungeon.depth - 1) % NLOOKS;

    for (int j = 0; j < ROOMS_Y; j++)
        for (int i = 0; i < ROOMS_X; i++) {
            Room *r = &room[j][i];
            r->w = 6 + rndi(10);
            r->h = 4 + rndi(7);
            r->x = i * 19 + 2 + rndi(17 - r->w);
            r->y = j * 15 + 2 + rndi(13 - r->h);
        }
    for (int j = 0; j < ROOMS_Y; j++)           /* every room is joined to the next */
        for (int i = 0; i < ROOMS_X; i++) {
            if (i + 1 < ROOMS_X && (j % 2 == 0 || rndi(3)))
                dig(&room[j][i], &room[j][i + 1]);
            if (j + 1 < ROOMS_Y && (j % 2 == 0 || i == 2 || rndi(3) == 0))
                dig(&room[j][i], &room[j + 1][i]);
        }

    for (int j = 0; j < ROOMS_Y; j++)           /* doors: single openings in a room's edge */
        for (int i = 0; i < ROOMS_X; i++) {
            const Room *r = &room[j][i];
            for (int y = r->y - 1; y <= r->y + r->h; y++)
                for (int x = r->x - 1; x <= r->x + r->w; x++) {
                    bool side = x == r->x - 1 || x == r->x + r->w, end = y == r->y - 1 || y == r->y + r->h;
                    Spot *p = &dungeon.map[y][x];
                    if (side == end || p->tile != FLOOR)
                        continue;
                    const Spot *a = side ? p - MAPW : p - 1, *b = side ? p + MAPW : p + 1;
                    if (a->tile == ROCK && b->tile == ROCK)
                        p->tile = DOOR;
                }
        }
    for (int j = 0; j < ROOMS_Y; j++)
        for (int i = 0; i < ROOMS_X; i++) {
            const Room *r = &room[j][i];
            for (int y = 0; y < r->h; y++)
                for (int x = 0; x < r->w; x++)
                    dungeon.map[r->y + y][r->x + x].tile = FLOOR;
            furnish(r);
        }
    for (int y = 0; y < MAPH; y++)
        for (int x = 0; x < MAPW; x++)
            for (int k = 0; k < 9 && dungeon.map[y][x].tile == ROCK; k++)
                if (dungeon_spot(x + k % 3 - 1, y + k / 3 - 1)->tile > WALL)
                    dungeon.map[y][x].tile = WALL;

    /* Start in the corner of a room, and put the stairs as far away as possible. */
    const Room *r = &room[rndi(ROOMS_Y)][rndi(ROOMS_X)];
    dungeon.hero.tx = r->x;
    dungeon.hero.ty = r->y;
    dungeon.hero.x = dungeon.cam_x = (float)r->x;
    dungeon.hero.y = dungeon.cam_y = (float)r->y;
    measure();
    int best = 0, sx = r->x + 1, sy = r->y;
    dungeon.spots = 0;
    for (int y = 0; y < MAPH; y++)
        for (int x = 0; x < MAPW; x++) {
            if (dist[y][x] == FAR)
                continue;
            dungeon.spots++;
            if (dungeon.map[y][x].tile == FLOOR && dist[y][x] > best) {
                best = dist[y][x];
                sx = x;
                sy = y;
            }
        }
    dungeon.map[sy][sx].tile = STAIRS;
}

static void new_hero(void)
{
    static const char *const first[] = { "BOR", "ELD", "MAR", "THO", "GWEN", "AL", "FIN", "ROW", "KEL", "SIG", "UL", "BRI" };
    static const char *const last[] = { "IN", "RA", "WYN", "RIC", "DA", "MUND", "A", "ETH", "NAR", "LA" };
    static const char *const known[] = { "BOLD", "UNREADY", "LUCKY", "QUIET", "HUNGRY", "BRAVE", "LOST", "CURIOUS",
                                         "TALL", "SECOND", "LATE", "STUBBORN" };
    Hero *h = &dungeon.hero;

    memset(h, 0, sizeof *h);
    snprintf(h->name, sizeof h->name, "%s%s THE %s", first[rndi(12)], last[rndi(10)], known[rndi(12)]);
    h->hp = HERO_HP;
    h->dead = -1;
    h->way = 1;
    dungeon.depth = 1;
    new_level();
}

void dungeon_init(void)
{
    if (dungeon.depth > 0)
        return;                                 /* only the window changed */
    new_hero();
    dungeon.depth = 1 + rndi(NLOOKS);
    new_level();
}

/* ---- Light ------------------------------------------------------------------ */

static bool blocks_light(int x, int y)
{
    const Spot *p = dungeon_spot(x, y);
    return p->tile <= WALL || (p->tile == DOOR && p->open < 0.5f);
}

static bool in_sight(int x0, int y0, int x1, int y1)
{
    int dx = abs(x1 - x0), dy = abs(y1 - y0), sx = x1 > x0 ? 1 : -1, sy = y1 > y0 ? 1 : -1, err = dx - dy;
    while (x0 != x1 || y0 != y1) {
        int twice = 2 * err;
        if (twice > -dy) err -= dy, x0 += sx;
        if (twice < dx) err += dx, y0 += sy;
        if ((x0 != x1 || y0 != y1) && blocks_light(x0, y0))
            return false;
    }
    return true;
}

static void shine(float x, float y, float rx, float ry, float strength, bool remember)
{
    int cx = (int)(x + 0.5f), cy = (int)(y + 0.5f);
    for (int j = cy - (int)ry; j <= cy + (int)ry; j++)
        for (int i = cx - (int)rx; i <= cx + (int)rx; i++) {
            float u = ((float)i - x) / rx, v = ((float)j - y) / ry, d = u * u + v * v;
            if (d >= 1 || !inside(i, j) || dungeon.map[j][i].tile == ROCK || !in_sight(cx, cy, i, j))
                continue;
            Spot *p = &dungeon.map[j][i];
            float l = strength * (1 - d);
            p->light = l > p->light ? l : p->light;
            p->seen = p->seen || remember;
        }
}

/* ---- Hero ------------------------------------------------------------------- */

static void burst(float x, float y, int type)
{
    dungeon.burst[next_burst] = (Burst){ x, y, 0, type };
    next_burst = (next_burst + 1) % MAX_BURSTS;
}

static void hit(Monster *m, int damage)
{
    m->hurt = 0.25f;
    m->hp -= damage;
    if (m->hp <= 0) {
        m->alive = false;
        dungeon.hero.kills++;
        burst(m->x, m->y, NSPELLS);
    }
}

/* One blow for everything within reach. */
static bool fight(void)
{
    Hero *h = &dungeon.hero;
    bool  any = false;
    for (int i = 0; i < MAX_MONSTERS; i++) {
        Monster *m = &dungeon.monster[i];
        if (!m->alive || abs(m->tx - h->tx) + abs(m->ty - h->ty) > 1)
            continue;
        if (m->tx != h->tx)
            h->way = m->tx > h->tx ? 1 : -1;
        h->aim_x = m->tx - h->tx;
        h->aim_y = m->ty - h->ty;
        h->swing = 0.22f;
        h->wait = 0.45f;
        hit(m, 1 + rndi(2));
        any = true;
    }
    return any;
}

static void pick_up(void)
{
    Hero *h = &dungeon.hero;
    static const int worth[NITEMS] = { 10, 50, 0, 5, 100 };
    for (int i = 0; i < MAX_ITEMS; i++) {
        Item *k = &dungeon.item[i];
        if (!k->alive || k->x != h->tx || k->y != h->ty)
            continue;
        k->alive = false;
        h->gold += worth[k->type] + (worth[k->type] ? rndi(10) : 0);
        if (k->type == POTION)
            h->hp = clampf(h->hp + 10, 0, HERO_HP);
        burst(h->x, h->y, NSPELLS + 1);
    }
}

/* One step towards treasure close by, then to what has not been seen, then down. */
static void explore(void)
{
    Hero *h = &dungeon.hero;
    int   goal_x = -1, goal_y = -1, near = 11, unseen = FAR, seen = 0;
    int   ux = -1, uy = -1, sx = -1, sy = -1;

    measure();
    for (int y = 0; y < MAPH; y++)
        for (int x = 0; x < MAPW; x++) {
            const Spot *p = &dungeon.map[y][x];
            if (dist[y][x] == FAR)
                continue;
            seen += p->seen;
            if (!p->seen && dist[y][x] < unseen)
                unseen = dist[y][x], ux = x, uy = y;
            if (p->tile == STAIRS && (p->seen || dungeon.here > 170))
                sx = x, sy = y;
        }
    bool leave = sx >= 0 && (seen > dungeon.spots * 6 / 10 || dungeon.here > 120);
    if (leave)
        near = 3;                               /* no more detours */
    for (int i = 0; i < MAX_ITEMS; i++) {
        const Item *k = &dungeon.item[i];
        if (k->alive && dist[k->y][k->x] < near)
            near = dist[k->y][k->x], goal_x = k->x, goal_y = k->y;
    }
    if (goal_x < 0) {
        goal_x = leave || ux < 0 ? sx : ux;
        goal_y = leave || ux < 0 ? sy : uy;
    }
    if (dungeon.map[h->ty][h->tx].tile == STAIRS && (leave || ux < 0)) {
        dungeon.depth++;
        new_level();
        return;
    }
    if (goal_x < 0 || dist[goal_y][goal_x] == FAR || dist[goal_y][goal_x] == 0)
        return;
    while (dist[goal_y][goal_x] > 1) {          /* back along the path to the first step */
        int d = from[goal_y][goal_x];
        goal_x -= step_x[d];
        goal_y -= step_y[d];
    }
    if (goal_x != h->tx)
        h->way = goal_x > h->tx ? 1 : -1;
    h->tx = goal_x;
    h->ty = goal_y;
}

static bool arrive(float *x, int tx, float step)        /* returns true once there */
{
    *x += clampf((float)tx - *x, -step, step);
    return fabsf((float)tx - *x) < 0.001f;
}

static void move_hero(float heat, float dt)
{
    Hero *h = &dungeon.hero;

    h->wait -= dt, h->swing -= dt, h->hurt -= dt;
    if (h->dead >= 0) {
        if ((h->dead += dt) > 6)
            new_hero();
        return;
    }
    if (h->hp <= 0) {
        h->dead = 0;
        return;
    }
    h->hp = clampf(h->hp + 0.3f * dt, 0, HERO_HP);

    float step = lerpf(3.4f, 5.2f, heat) * dt;
    bool  there = arrive(&h->x, h->tx, step);
    there = arrive(&h->y, h->ty, step) && there;
    if (!there || h->wait > 0)
        return;
    pick_up();
    if (!fight())
        explore();
}

/* ---- Everything else ---------------------------------------------------------- */

static bool taken(int x, int y)
{
    if (x == dungeon.hero.tx && y == dungeon.hero.ty)
        return true;
    for (int i = 0; i < MAX_MONSTERS; i++)
        if (dungeon.monster[i].alive && dungeon.monster[i].tx == x && dungeon.monster[i].ty == y)
            return true;
    return false;
}

/* A floor tile within some steps of the hero, or false. lit: 1 = in the light, 0 = not. */
static bool find_floor(int least, int most, int lit, int *x, int *y)
{
    for (int tries = 0; tries < 80; tries++) {
        *x = dungeon.hero.tx + rndi(2 * most + 1) - most;
        *y = dungeon.hero.ty + rndi(2 * most + 1) - most;
        if (!inside(*x, *y) || dungeon.map[*y][*x].tile != FLOOR || taken(*x, *y))
            continue;
        int d = dist[*y][*x];
        if (d >= least && d <= most && (dungeon.map[*y][*x].light > 0.15f) == lit)
            return true;
    }
    return false;
}

static void move_monsters(float heat, float dt)
{
    static const struct { int hp, bite; float pace; } kind[NMONSTERS] = {
        [RAT] = { 1, 1, 0.26f }, [BAT] = { 1, 1, 0.20f }, [SLIME] = { 3, 1, 0.60f }, [SPIDER] = { 2, 2, 0.24f },
        [SKELETON] = { 3, 2, 0.38f }, [GOBLIN] = { 3, 2, 0.32f }, [GHOST] = { 2, 3, 0.42f }, [OGRE] = { 7, 4, 0.55f },
    };
    Hero *h = &dungeon.hero;
    int   n = 0;

    for (int i = 0; i < MAX_MONSTERS; i++) {
        Monster *m = &dungeon.monster[i];
        if (!m->alive)
            continue;
        n++;
        m->wait -= dt, m->hurt -= dt;
        float step = dt / kind[m->type].pace;
        arrive(&m->x, m->tx, step);
        arrive(&m->y, m->ty, step);
        int d = dist[m->ty][m->tx];
        if (d > 40)
            m->alive = false;                   /* left behind */
        if (m->wait > 0 || h->dead >= 0)
            continue;
        if (abs(m->tx - h->tx) + abs(m->ty - h->ty) <= 1) {
            h->hp -= (float)(1 + rndi(kind[m->type].bite));
            h->hurt = 0.2f;
            m->wait = 0.9f;
            continue;
        }
        m->wait = kind[m->type].pace * rndf(1, 1.3f);
        bool wander = d > 26 || (m->type == BAT && rndi(3) == 0);
        int  first = rndi(4);
        for (int k = 0; k < 4; k++) {
            int dir = (first + k) % 4, x = m->tx + step_x[dir], y = m->ty + step_y[dir];
            if (!can_walk(x, y) || taken(x, y) || (!wander && dist[y][x] >= d))
                continue;
            m->tx = x;
            m->ty = y;
            break;
        }
    }

    spawn_due -= dt;
    if (spawn_due > 0 || h->dead >= 0)
        return;
    spawn_due = lerpf(3, 0.3f, heat);
    int x, y;
    if (n < (int)(1.4f + 13 * heat) && find_floor(6, 18, 0, &x, &y))
        for (int i = 0; i < MAX_MONSTERS; i++)
            if (!dungeon.monster[i].alive) {
                int type = rndi(clampi(2 + dungeon.depth, 3, NMONSTERS));
                dungeon.monster[i] = (Monster){ x, y, type, kind[type].hp, rndi(1000), (float)x, (float)y, 0, 0, true };
                break;
            }
}

static void drop_treasure(float level, float dt)
{
    int x, y;

    for (int i = 0; i < MAX_ITEMS; i++) {
        dungeon.item[i].age += dt;
        if (dungeon.item[i].age > 60)
            dungeon.item[i].alive = false;
    }
    item_due -= dt;
    if (level <= 0 || item_due > 0 || dungeon.hero.dead >= 0)
        return;
    item_due = lerpf(8, 0.5f, sqrtf(level)) * rndf(0.6f, 1.4f);
    if (!find_floor(2, 9, 1, &x, &y))
        return;
    for (int i = 0; i < MAX_ITEMS; i++)
        if (!dungeon.item[i].alive) {
            int type = rndf(0, 1) < 0.5f ? COINS : dungeon.hero.hp < HERO_HP / 2 ? POTION : rndi(NITEMS);
            dungeon.item[i] = (Item){ x, y, type, 0, true };
            return;
        }
}

static void cast_spells(float level, float dt)
{
    Hero *h = &dungeon.hero;

    for (int i = 0; i < MAX_SPELLS; i++) {
        Spell *b = &dungeon.spell[i];
        if (!b->alive)
            continue;
        b->x += b->vx * dt;
        b->y += b->vy * dt;
        b->life -= dt;
        int  x = (int)(b->x + 0.5f), y = (int)(b->y + 0.5f);
        bool stop = b->life <= 0 || blocks_light(x, y) || dungeon_spot(x, y)->tile == PILLAR;
        for (int k = 0; k < MAX_MONSTERS && !stop; k++) {
            Monster *m = &dungeon.monster[k];
            if (m->alive && fabsf(m->x - b->x) < 0.8f && fabsf(m->y - b->y) < 0.8f) {
                hit(m, 2);
                stop = true;
            }
        }
        if (stop) {
            b->alive = false;
            burst(b->x, b->y, b->type);
        }
    }

    spell_due -= dt;
    if (level <= 0 || spell_due > 0 || h->dead >= 0)
        return;
    spell_due = lerpf(5, 0.22f, sqrtf(level)) * rndf(0.7f, 1.3f);
    float turn = rndf(0, 6.283f), vx = cosf(turn), vy = sinf(turn), near = 12;
    for (int k = 0; k < MAX_MONSTERS; k++) {    /* at the closest monster in the light */
        const Monster *m = &dungeon.monster[k];
        float dx = m->x - h->x, dy = m->y - h->y, d = sqrtf(dx * dx + dy * dy);
        if (m->alive && d > 0.5f && d < near && dungeon.map[m->ty][m->tx].light > 0)
            near = d, vx = dx / d, vy = dy / d;
    }
    for (int i = 0; i < MAX_SPELLS; i++)
        if (!dungeon.spell[i].alive) {
            dungeon.spell[i] = (Spell){ h->x, h->y, vx * 11, vy * 11, 1.1f, rndi(NSPELLS), true };
            break;
        }
}

static void swing_doors(float level, float dt)
{
    const Hero *h = &dungeon.hero;

    door_due -= dt;
    bool any = level > 0 && door_due <= 0;
    if (any)
        door_due = lerpf(4, 0.15f, sqrtf(level)) * rndf(0.6f, 1.4f);

    int x0 = clampi(h->tx - 30, 0, MAPW - 1), x1 = clampi(h->tx + 30, 0, MAPW - 1), pick = rndi(12);
    for (int y = clampi(h->ty - 20, 0, MAPH - 1); y <= clampi(h->ty + 20, 0, MAPH - 1); y++)
        for (int x = x0; x <= x1; x++) {
            Spot *p = &dungeon.map[y][x];
            if (p->tile != DOOR)
                continue;
            if (any && pick-- == 0)
                p->hold = rndf(1.5f, 4);
            if (fabsf(h->x - (float)x) + fabsf(h->y - (float)y) < 1.6f || taken(x, y))
                p->hold = 0.8f;
            p->hold -= dt;
            p->open += clampf((p->hold > 0 ? 1.0f : 0.0f) - p->open, -3 * dt, 5 * dt);
        }
}

void dungeon_step(const Stats *s, float dt, float reach_x, float reach_y)
{
    dungeon.pack = s->full;
    while (dt > 0) {                            /* small steps, also at one frame per second */
        float d = dt < 0.1f ? dt : 0.1f;
        dt -= 0.1f;
        dungeon.clock += d;
        dungeon.here += d;
        move_hero(s->heat, d);
        move_monsters(s->heat, d);
        drop_treasure(s->down, d);
        cast_spells(s->up, d);
        swing_doors(s->disk, d);
        for (int i = 0; i < MAX_BURSTS; i++)
            dungeon.burst[i].age += d;

        /* The camera follows, and sways, so that long walls do not stay in one place. */
        float to_x = dungeon.hero.x + reach_x * 0.35f * sinf(dungeon.clock * 0.13f);
        float to_y = dungeon.hero.y + reach_y * 0.35f * sinf(dungeon.clock * 0.19f);
        dungeon.cam_x += (to_x - dungeon.cam_x) * clampf(2 * d, 0, 1);
        dungeon.cam_y += (to_y - dungeon.cam_y) * clampf(2 * d, 0, 1);

        for (int y = 0; y < MAPH; y++)
            for (int x = 0; x < MAPW; x++)
                dungeon.map[y][x].light = 0;
        shine(dungeon.hero.x, dungeon.hero.y, reach_x, reach_y, dungeon.hero.dead >= 0 ? 0.4f : 1, true);
        for (int i = 0; i < MAX_SPELLS; i++)
            if (dungeon.spell[i].alive)
                shine(dungeon.spell[i].x, dungeon.spell[i].y, reach_x * 0.5f, reach_y * 0.5f, 0.8f, true);
    }
}

int dungeon_caption(char *buf, size_t size)
{
    static const char thing[] = "$!?*%=&+o^\"/";
    const Hero *h = &dungeon.hero;
    char pack[PACK + 1];

    if (h->dead >= 0)
        return snprintf(buf, size, " HERE LIES %s  DEPTH %d  GOLD %d  MONSTERS %d ", h->name, dungeon.depth, h->gold, h->kills);
    for (int i = 0; i < PACK; i++)
        pack[i] = (float)i + 0.5f < dungeon.pack * PACK ? thing[(i * 7 + h->gold / 60) % (int)(sizeof thing - 1)] : '.';
    pack[PACK] = 0;
    return snprintf(buf, size, " %s  DEPTH %d  HP %d  GOLD %d  PACK [%s] ", h->name, dungeon.depth,
                    (int)(h->hp + 0.99f), h->gold, pack);
}
