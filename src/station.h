/* The space station behind both station themes: a ring of modules on one or two decks,
 * drifting past above a planet. Units: columns and rows, with fractions.
 *
 * Every module is a processor core: load brings light and work into it. Download is ships
 * docking, upload is launches, memory in use is cargo on the truss, and disk traffic is
 * robots at work on the hull. */
#ifndef STATION_H
#define STATION_H

#include "theme.h"

#define MAX_BAYS 128                /* modules on a deck */
#define MAX_SHIPS 14
#define MAX_PODS 20
#define MAX_ROBOTS 14
#define MAX_CREW 2                  /* in a module */

enum { LAB, GARDEN, ENGINE, BUNKS, GALLEY, BRIDGE, GYM, REACTOR, NKINDS };
enum { FREIGHTER, SHUTTLE, SAUCER, TUG, NSHIPS };
enum { COMING, DOCKED, LEAVING };
enum { ROCKET, SATELLITE, CAPSULE, NPODS };

typedef struct {
    float x, load;                  /* x: 0..1 across the room; load: smoothed */
    int   core;                     /* the first one; shared: how many it stands for */
    int   kind, id;
    float crew_x[MAX_CREW], to_x[MAX_CREW], crew_wait[MAX_CREW];
} Module;

typedef struct { float x, y, wait; int kind, state, id, side; bool alive; } Ship;      /* x: along the ring */
typedef struct { float x, y, vx, vy, age; int kind; bool alive; } Pod;                 /* x: on the screen */
typedef struct { float x, to, work; int edge, id; bool alive; } Robot;                 /* x: along the ring */

typedef struct {
    float  w, h, clock, heat, full;
    int    decks, bays, mw, mh;     /* mw, mh: size of a module with its walls */
    float  camera;                  /* along the ring */
    float  top;                     /* first row of the station; it bobs */
    float  spin;                    /* of the planet, in turns */
    float  horizon;                 /* row where the planet starts, in the middle */
    int    shared;                  /* cores in a module */
    Module module[2][MAX_BAYS];
    Ship   ship[MAX_SHIPS];
    Pod    pod[MAX_PODS];
    Robot  robot[MAX_ROBOTS];
} Station;

extern Station station;

void  station_init(int w, int h, const Stats *s);
void  station_step(const Stats *s, float dt);
float station_ring(void);           /* its length in columns */
float station_x(float along);       /* place on the ring to column; may be off screen */
float station_deck(int deck);       /* first row of a deck */
float station_truss(void);          /* first row of the truss with the cargo: 3 rows */
float station_edge(int edge);       /* row of an outer hull: 0 = above, 1 = below */

/* The surface below, from longitude and latitude in turns: 0..1 land height (sea is
 * below 0.5), and separately the clouds. */
float planet_land(float lon, float lat);
float planet_cloud(float lon, float lat);

#endif
