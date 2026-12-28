/* The kart race behind both kart themes: driving, items, rivals, and the view of
 * the road. Lengths on the track are in "units"; the road is ten units wide.
 *
 * CPU load is the speed. Download puts coins, gifts and boost pads on the road.
 * Upload is the shots fired at the karts ahead. Memory in use is how much stands
 * beside the road, and disk traffic sends up balloons. */
#ifndef KART_H
#define KART_H

#include "theme.h"

#define LAP 1100.0f         /* every lap is on a new course */
#define VIEW 190.0f         /* how far ahead things are visible */
#define MAX_THINGS 72
#define MAX_VISIBLE 200
#define MAX_BALLOONS 12

enum { MEADOW, DESERT, SNOW, CITY, BEACH, LAVA, STARS, NCOURSES };

enum { NOTHING, RIVAL, COIN, GIFT, PAD, PEEL, SHOT,     /* things that act */
       SCENERY, GATE };                                 /* only drawn */

typedef struct {
    int   type, id;         /* id: which driver, or a random number for looks */
    float z, x;             /* ahead of the camera, and sideways from the middle */
    float lane, goal;       /* rivals: where they are heading */
    float spin;             /* seconds left of spinning around */
} Thing;

typedef struct {
    int   type, id, course;
    float z, x, spin;
} Visible;

typedef struct {
    float x, up, speed;     /* x: background pixels; up: 0 = horizon, 1 = top of the screen */
    int   id;
    bool  alive;
} Balloon;

typedef struct {
    int    w, h;            /* screen; a pixel is twice as tall as it is wide */
    float  clock, pos;      /* seconds, and place on the lap */
    int    lap, course, next_course;
    float  speed, boost, spin;
    float  x, z, lean;      /* the player */
    float  curve;           /* of the road at the player */
    float  heading;         /* for sliding the background, in pixels */
    int    coins, place;
    float  crowd;           /* share of the places beside the road that are taken */
    float  sparkle;         /* time since something was collected, for effects */

    int    horizon;         /* first road row */
    float *row_z, *row_mid, *row_half;  /* per row: distance, middle and half width */

    Thing   thing[MAX_THINGS];
    Visible seen[MAX_VISIBLE];          /* far to near */
    int     nseen;
    Balloon balloon[MAX_BALLOONS];
} Kart;

extern Kart kart;

void kart_init(int w, int h);
void kart_step(const Stats *s, float dt);
void kart_release(void);

/* Screen position of a spot on the road; scale is pixels per unit of width. */
void kart_project(float z, float x, float *sx, float *sy, float *scale);

/* Where a balloon hangs: its middle, in pixels. */
void kart_balloon(const Balloon *b, int *x, int *y);

/* Course and place on the lap at a distance ahead. */
int kart_course_at(float z, float *place);

#endif
