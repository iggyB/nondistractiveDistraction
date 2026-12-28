#include "kart.h"

#include <string.h>

#include "noise.h"

#define NEAR 4.0f           /* distance of the bottom screen row */
#define NRIVALS 7
#define POST 7.0f           /* spacing of roadside scenery */

Kart kart;
static int   order[NCOURSES];
static float item_due, shot_due, peel_due, balloon_due, camera_x;

static int course_of(int lap)
{
    return order[wrap(lap, NCOURSES)];
}

int kart_course_at(float z, float *place)
{
    float p = kart.pos + z;
    bool  next = p >= LAP;
    *place = next ? p - LAP : p;
    return next ? kart.next_course : kart.course;
}

/* Bend of the road; straight around the finish line, where courses meet. */
static float curve_at(float z)
{
    float p;
    int   course = kart_course_at(z, &p);
    float ends = clampf((p < LAP / 2 ? p : LAP - p) / 70, 0, 1);
    return (noise1(p / 75 + 3, 500 + course) - 0.5f) * 0.036f * ends;
}

static Thing *add_thing(int type, float z, float x)
{
    for (int i = 0; i < MAX_THINGS; i++)
        if (kart.thing[i].type == NOTHING) {
            kart.thing[i] = (Thing){ .type = type, .id = (int)(rnd() & 0xffff), .z = z, .x = x,
                                     .lane = x };
            return &kart.thing[i];
        }
    return NULL;
}

void kart_init(int w, int h)
{
    kart.w = w;
    kart.h = h;
    kart.row_z = renew(kart.row_z, (size_t)h, sizeof(float));
    kart.row_mid = renew(kart.row_mid, (size_t)h, sizeof(float));
    kart.row_half = renew(kart.row_half, (size_t)h, sizeof(float));
    if (kart.speed > 0)
        return;                                 /* only the window changed */

    for (int i = 0; i < NCOURSES; i++) {        /* a new season: shuffle the courses */
        int j = rndi(i + 1);
        order[i] = order[j];
        order[j] = i;
    }
    kart.course = course_of(0);
    kart.next_course = course_of(1);
    kart.pos = 20;
    kart.speed = 10;
    kart.z = 5.5f;
    kart.sparkle = 9;
    kart.place = 4;
    for (int i = 0; i < NRIVALS; i++) {
        Thing *t = add_thing(RIVAL, 8 + 7 * (float)i, (float)(i % 3 - 1) * 2.8f);
        t->id = i + 1;
        t->goal = t->z;
    }
}

void kart_release(void)
{
    FREE(kart.row_z);
    FREE(kart.row_mid);
    FREE(kart.row_half);
}

/* ---- Driving ------------------------------------------------------------- */

static void move_rival(Thing *t, float dt)
{
    if (t->spin > 0) {
        t->spin -= dt;
        t->z -= kart.speed * 0.45f * dt;
    } else {
        if (rndf(0, 1) < dt / 7)                /* a change of plan */
            t->goal = rndf(-14, 75);
        if (rndf(0, 1) < dt / 3)
            t->lane = rndf(-3.6f, 3.6f);
        /* No driving through the player. */
        if (fabsf(t->z - kart.z) < 5 && fabsf(t->lane - kart.x) < 2.4f)
            t->lane = kart.x > 0 ? kart.x - 3.4f : kart.x + 3.4f;
        for (int i = 0; i < MAX_THINGS; i++) {  /* nor through each other */
            const Thing *r = &kart.thing[i];
            if (r != t && r->type == RIVAL && fabsf(r->z - t->z) < 5 && fabsf(r->x - t->x) < 2.6f)
                t->lane = clampf(t->x > r->x || (t->x == r->x && t > r) ? r->x + 3 : r->x - 3, -4.2f, 4.2f);
        }
        t->z += clampf((t->goal - t->z) * 0.35f, -11, 11) * dt;
    }
    t->x += clampf(t->lane - t->x, -3 * dt, 3 * dt);
    t->z = clampf(t->z, -30, 100);
}

static void collect(Thing *t)
{
    switch (t->type) {
    case COIN: kart.coins++; kart.sparkle = 0; break;
    case GIFT: kart.coins += 5; kart.sparkle = 0; kart.boost = 1.0f; break;
    case PAD:  kart.boost = 1.4f; break;
    case PEEL: kart.spin = 0.9f; break;
    }
    t->type = NOTHING;
}

static void move_things(float dt)
{
    for (int i = 0; i < MAX_THINGS; i++) {
        Thing *t = &kart.thing[i];
        float  before = t->z;

        if (t->type == NOTHING)
            continue;
        if (t->type == RIVAL) {
            move_rival(t, dt);
            continue;
        }
        if (t->type == SHOT) {
            t->z += 62 * dt;
            Thing *aim = NULL;
            for (int k = 0; k < MAX_THINGS; k++) {
                Thing *r = &kart.thing[k];
                if (r->type == RIVAL && r->spin <= 0 && r->z > t->z - 3 && (!aim || r->z < aim->z))
                    aim = r;
            }
            if (aim) {
                t->x += clampf(aim->x - t->x, -14 * dt, 14 * dt);
                if (fabsf(aim->z - t->z) < 3 && fabsf(aim->x - t->x) < 1.2f) {
                    aim->spin = 1.3f;
                    t->type = NOTHING;
                }
            }
            if (t->z > VIEW * 0.8f)
                t->type = NOTHING;
            continue;
        }
        t->z -= kart.speed * dt;
        float reach = t->type == PAD ? 1.7f : 1.3f;
        if (before > kart.z && t->z <= kart.z && fabsf(t->x - kart.x) < reach)
            collect(t);
        else if (t->z < 1)
            t->type = NOTHING;
    }
}

static void add_items(const Stats *s, float dt)
{
    item_due -= dt;
    if (s->down > 0 && item_due <= 0) {
        float pick = rndf(0, 1), x = rndf(-3.4f, 3.4f);
        if (pick < 0.62f) {                     /* a trail of coins */
            float drift = rndf(-0.5f, 0.5f);
            for (int i = 0; i < 6; i++)
                add_thing(COIN, VIEW + 5 * (float)i, clampf(x + drift * (float)i, -4, 4));
        } else if (pick < 0.84f) {              /* a row of gifts */
            for (int i = 0; i < 4; i++)
                add_thing(GIFT, VIEW, -3.6f + 2.4f * (float)i);
        } else {
            add_thing(PAD, VIEW, x);
        }
        item_due = lerpf(7, 0.7f, sqrtf(s->down)) * rndf(0.7f, 1.3f);
    }

    shot_due -= dt;
    if (s->up > 0 && shot_due <= 0) {
        add_thing(SHOT, kart.z + 2, kart.x);
        shot_due = lerpf(4, 0.25f, sqrtf(s->up)) * rndf(0.8f, 1.2f);
    }

    peel_due -= dt;
    if (peel_due <= 0) {                        /* a rival drops a banana peel */
        int i = rndi(MAX_THINGS);
        if (kart.thing[i].type == RIVAL && kart.thing[i].z > 25) {
            add_thing(PEEL, kart.thing[i].z - 1, kart.thing[i].x);
            peel_due = rndf(5, 12);
        }
    }
}

static void steer(float dt)
{
    /* Cut the corners, wander a little, and go for what lies ahead. */
    float want = kart.curve * 150 + 1.6f * sinf(kart.clock * 0.55f);
    float nearest = 48;
    for (int i = 0; i < MAX_THINGS; i++) {
        const Thing *t = &kart.thing[i];
        if (t->z <= kart.z + 1 || t->z >= nearest)
            continue;
        if (t->type == COIN || t->type == GIFT || t->type == PAD) {
            nearest = t->z;
            want = t->x;
        } else if (t->type == PEEL && t->z < 22 && fabsf(t->x - kart.x) < 1.8f) {
            nearest = t->z;
            want = t->x > 0 ? t->x - 2.8f : t->x + 2.8f;
        }
    }
    float most = (3 + kart.speed * 0.10f) * dt;
    float move = clampf(clampf(want, -4, 4) - kart.x, -most, most);
    kart.x += move;
    float lean = clampf(move / (most + 1e-6f) * 0.7f + kart.curve * 40, -1, 1);
    kart.lean += (lean - kart.lean) * clampf(6 * dt, 0, 1);
}

/* ---- View ---------------------------------------------------------------- */

static void look(void)
{
    /* Crests and dips raise and lower the horizon; a slow swing of the camera on
     * top makes sure that it never settles. */
    float p, here, ahead;
    int   course = kart_course_at(0, &p);
    here = noise1(p / 60 + 9, 600 + course);
    ahead = noise1((p + 45) / 60 + 9, 600 + course);
    float ends = clampf((p < LAP / 2 ? p : LAP - p) / 70, 0, 1);
    float tilt = 0.40f + 0.13f * (ahead - here) * ends + 0.055f * sinf(kart.clock * 0.13f);
    kart.horizon = clampi((int)((float)kart.h * tilt), kart.h > 1, kart.h - 1);

    float rows = (float)(kart.h - kart.horizon), wide = (float)kart.w * 0.40f / 5;
    float sway = 1.3f * sinf(kart.clock * 0.11f);
    camera_x = kart.x * 0.5f + sway;

    /* Walk from the bottom of the screen to the horizon, adding up the bends. */
    float angle = 0, offset = 0, z0 = NEAR;
    for (int y = kart.h - 1; y >= kart.horizon; y--) {
        float t = ((float)(y - kart.horizon) + 0.5f) / rows;    /* 1 at the bottom */
        float z = NEAR / t;
        float dz = z - z0;
        if (z < 2 * VIEW) {
            angle += curve_at(z < VIEW ? z : VIEW) * dz;
            offset += angle * dz;
        }
        z0 = z;
        kart.row_z[y] = z;
        kart.row_half[y] = 5 * wide * t;
        kart.row_mid[y] = (float)kart.w / 2 + (offset - camera_x) * wide * t;
    }
}

void kart_project(float z, float x, float *sx, float *sy, float *scale)
{
    float rows = (float)(kart.h - kart.horizon);
    float t = NEAR / (z > 1 ? z : 1);
    float y = (float)kart.horizon + t * rows - 0.5f;
    int   row = clampi(cell(y), kart.horizon, kart.h - 1);
    int   next = row + 1 < kart.h ? row + 1 : row;
    float f = clampf(y - (float)row, 0, 1);
    float wide = (float)kart.w * 0.40f / 5;

    *scale = wide * t;
    *sy = y;
    *sx = lerpf(kart.row_mid[row], kart.row_mid[next], f) + x * *scale;
    if (y > (float)(kart.h - 1))                /* nearer than the bottom row */
        *sx = (float)kart.w / 2 + (x - camera_x) * *scale;
}

static void show(int type, int id, int course, float z, float x, float spin)
{
    if (kart.nseen < MAX_VISIBLE && z > 1.5f && z < VIEW)
        kart.seen[kart.nseen++] = (Visible){ type, id, course, z, x, spin };
}

static int far_first(const void *a, const void *b)
{
    float za = ((const Visible *)a)->z, zb = ((const Visible *)b)->z;
    return (za < zb) - (za > zb);
}

static void list_visible(void)
{
    kart.nseen = 0;
    for (int i = 0; i < MAX_THINGS; i++) {
        const Thing *t = &kart.thing[i];
        if (t->type != NOTHING)
            show(t->type, t->id, kart.course, t->z, t->x, t->spin);
    }
    show(GATE, 0, kart.next_course, LAP - kart.pos, 0, 0);

    for (int post = cell(kart.pos / POST) + 1; (float)post * POST < kart.pos + VIEW; post++) {
        float p, z = (float)post * POST - kart.pos;
        int   course = kart_course_at(z, &p), n = cell(p / POST) + 1000 * course;
        for (int side = -1; side <= 1; side += 2) {
            float h = hash(n, 20 + side);
            if (h < kart.crowd)
                show(SCENERY, (int)(h * 100000) & 0xffff, course, z,
                     (float)side * (7.2f + 9 * hash(n, 30 + side)), 0);
        }
    }
    qsort(kart.seen, (size_t)kart.nseen, sizeof *kart.seen, far_first);
}

static void fly_balloons(float level, float dt)
{
    balloon_due -= dt;
    if (level > 0 && balloon_due <= 0) {
        for (int i = 0; i < MAX_BALLOONS; i++) {
            if (kart.balloon[i].alive)
                continue;
            kart.balloon[i] = (Balloon){ rndf(0, (float)kart.w), -0.1f, rndf(0.05f, 0.09f),
                                         (int)(rnd() & 0xffff), true };
            break;
        }
        balloon_due = lerpf(18, 1.2f, sqrtf(level)) * rndf(0.6f, 1.4f);
    }
    for (int i = 0; i < MAX_BALLOONS; i++) {
        Balloon *b = &kart.balloon[i];
        b->up += b->speed * dt;
        b->x += (float)kart.w * 0.012f * dt;    /* a light breeze */
        b->alive = b->alive && b->up < 1.4f;
    }
}

void kart_balloon(const Balloon *b, int *x, int *y)
{
    int room = kart.w / 8;
    *x = wrap((int)(b->x - kart.heading / 2), kart.w + 2 * room) - room;
    *y = (int)((1 - b->up) * (float)kart.horizon);
}

void kart_step(const Stats *s, float dt)
{
    kart.clock += dt;
    kart.boost -= dt;
    kart.spin -= dt;
    kart.sparkle += dt;

    float want = lerpf(15, 44, s->heat);
    if (kart.boost > 0) want *= 1.5f;
    if (kart.spin > 0)  want *= 0.4f;
    kart.speed += (want - kart.speed) * clampf(2.5f * dt, 0, 1);
    kart.pos += kart.speed * dt;
    if (kart.pos >= LAP) {
        kart.pos -= LAP;
        kart.lap++;
        kart.course = kart.next_course;
        kart.next_course = course_of(kart.lap + 1);
    }

    kart.curve = curve_at(kart.z);
    /* The background slides with every bend, and slowly even on a straight. */
    kart.heading += (kart.curve * kart.speed * 1.4f + 0.02f) * (float)kart.w * 0.5f * dt;
    kart.z = 5.6f + 1.0f * sinf(kart.clock * 0.17f);

    kart.crowd = settle(kart.crowd, 0.25f + 0.75f * s->full, 0.02f);
    fly_balloons(s->disk, dt);
    add_items(s, dt);
    steer(dt);
    move_things(dt);

    kart.place = 1;
    for (int i = 0; i < MAX_THINGS; i++)
        kart.place += kart.thing[i].type == RIVAL && kart.thing[i].z > kart.z;
    look();
    list_visible();
}
