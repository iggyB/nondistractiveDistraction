/* The island behind both volcano themes. Units: one column wide, half a row high; x from
 * the middle of the island, heights upwards from its foot.
 *
 * CPU load takes the volcano from a wisp of smoke to a full eruption, and each stream of
 * lava stands for a group of cores. Memory in use is the tide, download is rain, upload
 * is seabirds, and disk traffic is the lava that reaches the sea. */
#ifndef VOLCANO_H
#define VOLCANO_H

#include "theme.h"

#define STREAMS 5
#define TO_SEA STREAMS              /* the channel that reaches the sea */
#define MAX_BOMBS 180
#define MAX_PUFFS 80
#define MAX_BIRDS 26

enum { SMOKE, STEAM };

typedef struct { float len, load; } Stream;                     /* len: 0..1 of the way down */
typedef struct { float x, y, vx, vy, age; bool alive; } Bomb;    /* x, y as heights */
typedef struct { float x, y, vx, vy, r, age, life; int kind; bool alive; } Puff;
typedef struct { float x, y, vx, vy, beat; bool alive; } Bird;

typedef struct {
    float  w, h, clock, heat;
    float  cx, foot;                /* the island on the screen: middle, and row of height 0 */
    float  tall, half;              /* of the volcano */
    float  sea;                     /* height of the water */
    float  day, dusk;               /* 0..1 */
    float  rain, ash, land;         /* land: how much the lava has added to the shore */
    float  flash, bolt_x;           /* lightning */
    int    bolt;
    float  boat_x, dolphin_x, dolphin;      /* dolphin: seconds into its leap, or below 0 */
    Stream stream[STREAMS + 1];
    Bomb   bomb[MAX_BOMBS];
    Puff   puff[MAX_PUFFS];
    Bird   bird[MAX_BIRDS];
} Volcano;

extern Volcano volcano;

void  volcano_init(float w, float h);
void  volcano_step(const Stats *s, float dt);
float volcano_ground(float x);                      /* height of the skyline */
void  volcano_path(int k, float r, float *x, float *y);      /* a stream; r: 0 at the crater */
float volcano_shore(void);                          /* r where the channel meets the water */

#define WOODS 0.22f                 /* above the highest tide, as a share of the height */

#endif
