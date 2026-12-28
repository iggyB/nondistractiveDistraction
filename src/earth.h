/* The Earth behind both earth themes, seen from a camera that circles it. The map, the
 * cities, the sun and the moon's phase are the real ones.
 *
 * Every processor core is a satellite: load makes it fly faster and talk to the ground.
 * CPU load as a whole brings storms and polar lights. Memory in use is how full the ring
 * of small satellites is, download is capsules coming home, upload is rockets, and disk
 * traffic is shooting stars.
 *
 * Places are vectors from the middle of the Earth, whose radius is 1, and turn with it:
 * z points to 0 N 0 E, x to 90 E, y north. Seen from the camera: x right, y up, z closer. */
#ifndef EARTH_H
#define EARTH_H

#include "theme.h"

#define MAX_SATS 128
#define MAX_ROCKETS 10
#define MAX_CAPSULES 10
#define MAX_METEORS 14
#define MAX_BOLTS 12
#define RING 260                    /* small satellites when memory is full */
#define MOON_FAR 2.3f               /* much closer than the real one */
#define MOON_SIZE 0.27f             /* the real one */

typedef struct { float x, y, z; } Vec;

typedef struct { float far, lean, node, at, load; } Sat;    /* at, node, lean: radians */
typedef struct { Vec from, along; float age; bool to_moon, alive; const char *name; } Rocket;
typedef struct { Vec from, along; float age; bool alive; } Capsule;     /* from: where it lands */
typedef struct { Vec from, along; float age; bool alive; } Meteor;
typedef struct { Vec at; float age; } Bolt;

typedef struct {
    float   w, h;                   /* columns, and half rows */
    float   clock, heat, full;
    float   r, cx, cy;              /* on the screen, in the same units */
    float   lon, lat;               /* below the camera, in radians */
    Vec     right, up, out;         /* of the camera */
    Vec     sun, moon;              /* directions */
    int     sats, shared;           /* shared: cores per satellite */
    Sat     sat[MAX_SATS];
    Rocket  rocket[MAX_ROCKETS];
    Capsule capsule[MAX_CAPSULES];
    Meteor  meteor[MAX_METEORS];
    Bolt    bolt[MAX_BOLTS];
} Earth;

extern Earth earth;

#define ROCKET_BURNS 9.0f           /* seconds */
#define ROCKET_LIFE 15.0f
#define CAPSULE_LIFE 10.0f

void  earth_init(float w, float h, const Stats *s);
void  earth_step(const Stats *s, float dt);

Vec   earth_view(Vec p);            /* as the camera sees it */
bool  earth_hides(Vec seen);        /* the Earth is in front of it */
Vec   earth_place(float lon, float lat);
float vec_dot(Vec a, Vec b);

Vec   sat_at(const Sat *s, float back);         /* back: radians along its orbit */
Vec   rocket_at(const Rocket *r, float age);
Vec   capsule_at(const Capsule *c, float age);
Vec   ring_at(int i);                           /* 0 .. RING - 1 */
bool  ring_has(int i);

/* The surface; lon and lat in turns (-0.5..0.5 and -0.25..0.25). */
typedef struct { float land, dry, ice, high, city; } Ground;    /* all 0..1 */
Ground earth_ground(float lon, float lat);
float  earth_cloud(float lon, float lat);       /* 0..1, moving with time */
float  earth_aurora(float lon, float lat);

#endif
