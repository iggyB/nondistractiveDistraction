/* A lane of cars whose density follows network traffic. Used by both cities. */
#ifndef TRAFFIC_H
#define TRAFFIC_H

#include "theme.h"

#define MAX_CARS 128

typedef struct {
    float    x;             /* distance driven, in cells; starts at -len */
    int      type, len;
    uint32_t colour;
} Car;

typedef struct {
    Car   car[MAX_CARS];    /* oldest first */
    int   n;
    float gap;              /* distance to leave before the next car */
} Lane;

/* Move the cars. Returns true when there is room for a new one. All cars in a
 * lane share one speed, so they never overlap; more traffic means closer cars. */
static inline bool lane_move(Lane *l, float level, float dt, int width)
{
    float step = lerpf(9, 26, level) * dt;

    for (int i = 0; i < l->n; i++)
        l->car[i].x += step;
    while (l->n > 0 && l->car[0].x > (float)width) {
        l->n--;
        for (int i = 0; i < l->n; i++)
            l->car[i] = l->car[i + 1];
    }
    l->gap -= step;
    return level > 0 && l->gap <= 0 && l->n < MAX_CARS;
}

static inline void lane_add(Lane *l, float level, Car car)
{
    car.x = (float)-car.len;
    l->car[l->n++] = car;
    l->gap = (float)car.len + 1 + lerpf(70, 1, sqrtf(level)) * rndf(0.4f, 1.6f);
}

#endif
