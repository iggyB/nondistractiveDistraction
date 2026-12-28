/* What drifts through space in both shooters: asteroids, as many as memory is in
 * use, and freighters, as many as the disks are busy. They take no part in the
 * fight. Positions are in cells. */
#ifndef SPACE_H
#define SPACE_H

#include "theme.h"

#define MAX_ROCKS 48
#define MAX_FREIGHTERS 8

typedef struct {
    float x, y, speed;
    int   size, id;             /* size: 0..2 */
    bool  on;
} Rock;

typedef struct {
    float x, y, speed;
    int   crates, id;
    bool  alive;
} Freighter;

typedef struct {
    int       w, h, nrocks;     /* nrocks: with all memory in use */
    Rock      rock[MAX_ROCKS];
    Freighter freighter[MAX_FREIGHTERS];
    float     due;
} Space;

extern Space space;

void space_init(int w, int h, float mem);
void space_step(const Stats *s, float pace, float dt);

#endif
