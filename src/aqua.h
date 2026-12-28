/* The aquarium behind both aquarium themes. Positions are in cells.
 *
 * Every fish is a CPU core and swims faster under load. Memory in use is how much
 * has grown on the sea floor. Download is food, upload is bubbles, and disk traffic
 * is crabs digging in the sand. */
#ifndef AQUA_H
#define AQUA_H

#include "theme.h"

#define MAX_FISH 64
#define MAX_FLAKES 120
#define MAX_BUBBLES 120
#define MAX_CRABS 8
#define MAX_GRAINS 160
#define NSPECIES 8
#define MARGIN 14           /* how far things swim out of sight, in cells */

typedef struct {
    float x, y, goal, speed, load;      /* x, y: the middle */
    float stroke;                       /* tail position, in beats */
    int   way, id, species;             /* way: 1 = right, -1 = left */
    int   first_core, ncores;
} Fish;

typedef struct { float x, y, phase, rest; bool alive; } Flake;
typedef struct { float x, y, size, phase; bool alive; } Bubble;
typedef struct { float x, speed, busy; int way, id; bool digging, alive; } Crab;
typedef struct { float x, y, vx, vy, life; } Grain;

enum { TURTLE, SHARK, SUBMARINE, NVISITORS };

typedef struct {
    int    w, h, nfish;
    float  clock, pan;                  /* pan: how far the floor has moved past */
    Fish   fish[MAX_FISH];
    Flake  flake[MAX_FLAKES];
    Bubble bubble[MAX_BUBBLES];
    Crab   crab[MAX_CRABS];
    Grain  grain[MAX_GRAINS];
    struct { float x, y; int kind, way; bool alive; } visitor;
} Aqua;

extern Aqua aqua;

void  aqua_init(int w, int h, const Stats *s);
void  aqua_step(const Stats *s, float dt);

/* Row of the sand at a column of the screen. */
float aqua_floor(float x);

#endif
