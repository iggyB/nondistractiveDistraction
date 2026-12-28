/* The little planet behind both world themes. It turns under the camera, and on it
 * a people goes from first fires to the stars, falls, and makes room for the next.
 *
 * CPU load is how fast history goes, and how hot the planet's core glows. Memory in
 * use is the population. Disk traffic is building work, download is trade, and
 * upload is explorers. Positions are in cells; the ring of plots goes all round. */
#ifndef WORLD_H
#define WORLD_H

#include "theme.h"

#define NPLOTS 48
#define PLOT 12             /* width of a plot */
#define RING (NPLOTS * PLOT)
#define MAX_TRADERS 14
#define MAX_EXPLORERS 24
#define MAX_WALKERS 40
#define MAX_PAST 6

enum { WILD, FIRES, VILLAGES, TEMPLES, CASTLES, STEAM, MODERN, FUTURE, NERAS };
enum { METEOR, DEPARTURE, FLOOD, WINTER, NENDINGS };

typedef struct {
    bool  sea;
    float high;             /* of the ground, in rows above the sea */
    int   era, id;          /* what stands here, 0 = nothing; id is for looks */
    float done;             /* 0..1: how far it has been built */
    float ruin;             /* 0 = in use; at 1 it is gone */
} Plot;

typedef struct { float x, speed; int id; bool alive; } Trader;
typedef struct { float x, y, vx, vy; int era, id; bool alive; } Explorer;
typedef struct { float x, speed; int id; } Walker;
typedef struct { int era, seed; } Past;

typedef struct {
    int      w, h;
    float    clock, pan;
    float    day;                   /* 0..1; night from 0.6 */
    float    progress;              /* 0..NERAS; the whole part is the era */
    int      era, seed;             /* seed: the style of this people */
    char     name[24];
    float    crowd;                 /* population, as a share of what the era can feed */
    Plot     plot[NPLOTS];
    Trader   trader[MAX_TRADERS];
    Explorer explorer[MAX_EXPLORERS];
    Walker   walker[MAX_WALKERS];
    int      nwalkers;
    Past     past[MAX_PAST];        /* buried peoples, latest first */
    int      npast;
    int      ending;
    float    fall;                  /* seconds since the end began, or -1 */
    float    flood, frost, flash;   /* rows of extra water; 0..1; 0..1 */
} World;

extern World world;

void world_init(int w, int h, const Stats *s);
void world_step(const Stats *s, float dt);

const Plot *world_plot(float x);    /* at a column of the screen */
int   world_place(int x);           /* column on the ring, 0 .. RING-1 */
float world_sea(float x);           /* row of the sea surface */
float world_ground(float x);        /* row of the ground, which may be under water */

/* Screen column of the middle of a plot; -1000 if out of sight. Wide windows show
 * the ring more than once: again counts from 0. */
float world_middle(int plot, int again);

/* Daylight, 0..1, from the height of the sun or the moon. */
float world_light(void);

/* Year, people, age and population. */
int world_caption(char *buf, size_t size);

#endif
