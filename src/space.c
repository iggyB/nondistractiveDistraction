#include "space.h"

#include <string.h>

#define ROCK_ROOM 12.0f         /* off screen on both sides */

Space space;

static void renew_rock(Rock *r, float x)
{
    *r = (Rock){ x, rndf(1, (float)space.h), rndf(2, 5), rndi(6) / 2, (int)(rnd() & 0xffff), true };
}

void space_init(int w, int h, float mem)
{
    memset(&space, 0, sizeof space);
    space.w = w;
    space.h = h;
    space.nrocks = clampi(w * h / 110, 2, MAX_ROCKS);
    for (int i = 0; i < space.nrocks; i++) {
        renew_rock(&space.rock[i], rndf(-ROCK_ROOM, (float)w));
        space.rock[i].on = (float)i < mem * (float)space.nrocks;
    }
}

void space_step(const Stats *s, float pace, float dt)
{
    /* Rocks appear and vanish only off screen. */
    for (int i = 0; i < space.nrocks; i++) {
        Rock *r = &space.rock[i];
        r->x -= r->speed * pace * dt;
        if (r->x < -ROCK_ROOM) {
            renew_rock(r, (float)space.w + rndf(0, ROCK_ROOM));
            r->on = (float)i < s->full * (float)space.nrocks;
        }
    }

    space.due -= dt;
    if (s->disk > 0 && space.due <= 0) {
        for (int i = 0; i < MAX_FREIGHTERS; i++) {
            Freighter *f = &space.freighter[i];
            if (f->alive)
                continue;
            int crates = 1 + (int)(s->disk * 6) + rndi(2);
            *f = (Freighter){ (float)(-4 * crates - 6), rndf(1, (float)space.h - 2),
                              rndf(7, 10) * (1 + s->disk), crates, (int)(rnd() & 0xffff), true };
            break;
        }
        space.due = lerpf(20, 1.6f, sqrtf(s->disk)) * rndf(0.6f, 1.4f);
    }
    for (int i = 0; i < MAX_FREIGHTERS; i++) {
        Freighter *f = &space.freighter[i];
        f->x += f->speed * dt;
        f->alive = f->alive && f->x < (float)space.w + 3;
    }
}
