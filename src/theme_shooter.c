/* A space shooter that plays itself. Download sends enemies, upload is the ship's
 * fire rate, CPU load is the speed of the game. The asteroid belt is memory in use,
 * and the passing freighters are disk traffic. */
#include <stdio.h>
#include <string.h>

#include "space.h"
#include "theme.h"

#define MAX_ENEMIES 96
#define MAX_SHOTS   64
#define MAX_SPARKS  256
#define SHIP_NOSE   (ship_x + 6)
#define SHOT_SPEED  70.0f

typedef struct { float x, y, wobble, speed; int type, hp; bool alive; } Enemy;
typedef struct { float x; int y; bool alive; } Shot;
typedef struct { float x, y, vx, vy, life; } Spark;
typedef struct { float x; int y, depth; } Star;

static const struct {
    const char *sprite;
    int len, hp, points;
    uint8_t colour;
} kind[] = {
    { "<o>",     3, 1,  10, 114 },
    { "<=(",     3, 1,  15, 180 },
    { "(X)",     3, 2,  25, 176 },
    { "<{##}=",  6, 5, 100, 203 },
};

static int    W, H;
static Enemy  enemy[MAX_ENEMIES];
static Shot   shot[MAX_SHOTS];
static Spark  spark[MAX_SPARKS];
static int    next_spark;
static Star  *star;
static int    nstar;
static int    ship_x = 5;
static float  ship_y, clock_, enemy_due, shot_due, shield;
static long   score;

static void shooter_init(int w, int h, const Stats *s)
{
    W = w;
    H = h;
    memset(enemy, 0, sizeof enemy);
    memset(shot, 0, sizeof shot);
    memset(spark, 0, sizeof spark);
    ship_y = (float)h / 2;
    space_init(w, h, s->full);

    nstar = w * h / 45;
    star = renew(star, (size_t)nstar, sizeof *star);
    for (int i = 0; i < nstar; i++)
        star[i] = (Star){ rndf(0, (float)w), rndi(h), rndi(3) };
}

static void explode(float x, float y, int n)
{
    while (n-- > 0) {
        spark[next_spark] = (Spark){ x, y, rndf(-14, 14), rndf(-6, 6), rndf(0.25f, 0.8f) };
        next_spark = (next_spark + 1) % MAX_SPARKS;
    }
}

static float enemy_row(const Enemy *e)
{
    return clampf(e->y + 1.5f * sinf(clock_ * 2 + e->wobble), 1, (float)H - 2);
}

/* Aim at the closest enemy when armed, otherwise slip out of the way. */
static void steer(float up, float dt)
{
    const Enemy *near = NULL;
    float target = (float)H / 2 + (float)H / 4 * sinf(clock_ * 0.4f);

    for (int i = 0; i < MAX_ENEMIES; i++)
        if (enemy[i].alive && enemy[i].x > SHIP_NOSE && (!near || enemy[i].x < near->x))
            near = &enemy[i];

    if (near) {
        float y = enemy_row(near), gap = near->x - SHIP_NOSE;
        bool  armed = up > 0.15f;
        if (armed && gap > 6)
            target = y;
        else if (gap < 25 && fabsf(y - ship_y) < 4)
            target = y > (float)H / 2 ? y - 5 : y + 5;
        else
            target = ship_y;
    }
    float most = lerpf(14, 32, up) * dt;
    ship_y += clampf(target - ship_y, -most, most);
    ship_y = clampf(ship_y, 2, (float)H - 3 > 2 ? (float)H - 3 : 2);
}

static void spawn_enemy(float down)
{
    for (int i = 0; i < MAX_ENEMIES; i++) {
        if (enemy[i].alive)
            continue;
        int t = rndf(0, 1) < 0.12f * down ? 3 : rndi(3);
        enemy[i] = (Enemy){ (float)W, rndf(2, (float)H - 3), rndf(0, 6), rndf(8, 16),
                            t, kind[t].hp, true };
        return;
    }
}

static void fire(void)
{
    for (int i = 0; i < MAX_SHOTS; i++) {
        if (shot[i].alive)
            continue;
        shot[i] = (Shot){ SHIP_NOSE, cell(ship_y), true };
        return;
    }
}

static void move_shots(float dt)
{
    float step = SHOT_SPEED * dt;

    for (int i = 0; i < MAX_SHOTS; i++) {
        Shot *b = &shot[i];
        if (!b->alive)
            continue;
        Enemy *hit = NULL;
        for (int k = 0; k < MAX_ENEMIES; k++) {     /* first enemy along this step */
            Enemy *e = &enemy[k];
            if (e->alive && abs(cell(enemy_row(e)) - b->y) <= 1 &&
                e->x + (float)kind[e->type].len >= b->x && e->x <= b->x + step + 1 &&
                (!hit || e->x < hit->x))
                hit = e;
        }
        b->x += step;
        if (hit) {
            b->alive = false;
            if (--hit->hp <= 0) {
                hit->alive = false;
                score += kind[hit->type].points;
                explode(hit->x + 1, enemy_row(hit), hit->type == 3 ? 24 : 9);
            } else {
                explode(hit->x, enemy_row(hit), 2);
            }
        } else if (b->x >= (float)W) {
            b->alive = false;
        }
    }
}

static void move_enemies(float pace, float dt)
{
    for (int i = 0; i < MAX_ENEMIES; i++) {
        Enemy *e = &enemy[i];
        if (!e->alive)
            continue;
        e->x -= e->speed * pace * dt;
        if (e->x < -8) {
            e->alive = false;
        } else if (e->x <= SHIP_NOSE && e->x + (float)kind[e->type].len >= ship_x &&
                   fabsf(enemy_row(e) - ship_y) < 1.6f) {
            e->alive = false;
            shield = 0.6f;
            explode(e->x, enemy_row(e), 14);
        }
    }
}

static void draw_ship(Canvas *c, float heat)
{
    static const char *const hull[] = { "|\\__  ", "|[=o=>", "|/~~  " };
    int y = cell(ship_y), flame = 1 + (int)(heat * 3.5f);

    for (int i = 0; i < 3; i++)
        for (int k = 0; hull[i][k]; k++)
            if (hull[i][k] != ' ')
                put(c, ship_x + k, y - 1 + i, hull[i][k], k > 3 ? 231 : 117);
    for (int i = 0; i < flame; i++)
        put(c, ship_x - 1 - i, y, rndi(3) ? '=' : '-', i == 0 ? 226 : i == 1 ? 214 : 202);
    if (shield > 0) {
        put(c, SHIP_NOSE, y - 1, '\\', 123);
        put(c, SHIP_NOSE + 1, y, ')', 123);
        put(c, SHIP_NOSE, y + 1, '/', 123);
    }
}

static void shooter_frame(Canvas *c, const Stats *s, float dt)
{
    float pace = 0.6f + 1.8f * s->heat;

    clock_ += dt;
    ship_x = 5 + bounce(clock_ / 2, W / 6);
    shield -= dt;

    enemy_due -= dt;
    if (s->down > 0 && enemy_due <= 0) {
        spawn_enemy(s->down);
        enemy_due = lerpf(5, 0.12f, sqrtf(s->down)) * rndf(0.6f, 1.4f);
    }
    shot_due -= dt;
    if (s->up > 0 && shot_due <= 0) {
        fire();
        shot_due = lerpf(2.5f, 0.09f, sqrtf(s->up));
    }
    steer(s->up, dt);
    move_shots(dt);
    move_enemies(pace, dt);

    for (int i = 0; i < nstar; i++) {
        static const float   speed[]  = { 1.5f, 5, 13 };
        static const uint8_t colour[] = { 238, 243, 250 };
        Star *p = &star[i];
        p->x -= speed[p->depth] * pace * dt;
        if (p->x < 0) {
            p->x = fmodf(p->x, (float)W) + (float)W;
            p->y = rndi(H);
        }
        put(c, cell(p->x), p->y, p->depth == 2 && s->heat > 0.6f ? '-' : '.', colour[p->depth]);
    }
    space_step(s, pace, dt);
    for (int i = 0; i < space.nrocks; i++) {
        static const char *const art[][2] = { { "", "o" }, { "", "(_)" }, { " .-. ", "(_:_)" } };
        const Rock *r = &space.rock[i];
        if (r->on)
            for (int row = 0; row < 2; row++)
                put_str(c, cell(r->x), cell(r->y) - 1 + row, art[r->size][row], r->size ? 95 : 240);
    }
    for (int i = 0; i < MAX_FREIGHTERS; i++) {
        const Freighter *f = &space.freighter[i];
        if (!f->alive)
            continue;
        int x = cell(f->x), y = cell(f->y);
        put_str(c, x - 2, y, fmodf(clock_ * 6, 2) < 1 ? "-=" : "~=", 208);
        for (int k = 0; k < f->crates; k++)
            put_str(c, x + 4 * k, y, k % 2 ? "[##]" : "[==]", k % 2 ? 66 : 101);
        put_str(c, x + 4 * f->crates, y, "[_]>", 109);
    }
    for (int i = 0; i < MAX_SHOTS; i++)
        if (shot[i].alive)
            for (int k = 0; k < 2; k++)
                put(c, cell(shot[i].x) + k, shot[i].y, '=', 51);
    for (int i = 0; i < MAX_ENEMIES; i++)
        if (enemy[i].alive)
            put_str(c, cell(enemy[i].x), cell(enemy_row(&enemy[i])),
                    kind[enemy[i].type].sprite, kind[enemy[i].type].colour);
    for (int i = 0; i < MAX_SPARKS; i++) {
        Spark *p = &spark[i];
        if (p->life <= 0)
            continue;
        p->life -= dt;
        p->x += p->vx * dt;
        p->y += p->vy * dt;
        put(c, cell(p->x), cell(p->y), p->life > 0.45f ? '*' : p->life > 0.2f ? '+' : '.',
            p->life > 0.45f ? 229 : p->life > 0.2f ? 214 : 130);
    }
    draw_ship(c, s->heat);

    char line[32];
    snprintf(line, sizeof line, "SCORE %07ld", score);
    int x, y;
    roam(clock_, 1, W, H, (int)strlen(line), &x, &y);
    put_str(c, x, y, line, 245);
}

static void shooter_release(void)
{
    FREE(star);
}

const Theme theme_shooter = {
    20, shooter_init, shooter_frame, shooter_release,
};
