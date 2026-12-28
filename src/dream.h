/* The sleeper behind both dream themes: a face in profile, lying down, and swarms of
 * specks above it that take the shape of one thing after another.
 *
 * Units: one column wide, half a row high, so that shapes keep their proportions.
 *
 * CPU load is how restless the sleep is. Download brings new dreams, upload is words
 * mumbled, memory in use is how crowded the dream is, and disk traffic moves the eyes. */
#ifndef DREAM_H
#define DREAM_H

#include "theme.h"

#define MAX_DREAMS 5
#define BITS 340                    /* specks per dream */
#define MAX_WORDS 8
#define MAX_IDEAS 24

typedef struct {
    float x, y, vx, vy, wait;       /* wait: seconds before it joins the new shape */
    char  ink;                      /* a letter, see dream_ink() */
    bool  home;                     /* in its place */
} Bit;

typedef struct { int shape; float x, y, age, life; Bit bit[BITS]; } Vision;
typedef struct { const char *text; float x, y, age; bool alive; } Words;
typedef struct { float x, y, vx, vy; int to; bool alive; } Idea;

typedef struct {
    float  w, h, clock;
    float  size;                    /* crown to chin */
    float  head_x, head_y;          /* the crown */
    float  breath;                  /* -1..1 */
    float  heat;
    float  eye, rem;                /* eye: -1..1; rem: how much light behind the lid */
    int    count;                   /* visions now */
    Vision vision[MAX_DREAMS];
    Words  words[MAX_WORDS];
    Idea   idea[MAX_IDEAS];
} Sleeper;

extern Sleeper sleeper;

void dream_init(float w, float h);
void dream_step(const Stats *s, float dt);
uint32_t dream_ink(char ink);       /* 0xRRGGBB */

/* The sculpture. s: 0 at the crown, 1 at the chin; t: up, towards the face. */
enum { NOTHING, PILLOW, SKIN, SKULL, SEAM, LASHES, LIPS };
typedef struct { int part; float nx, ny, nz; } Relief;
Relief dream_face(float s, float t, float detail);      /* detail: size of a pixel */

float dream_blanket(float s);       /* its upper edge, as t; far below where there is none */

/* Light that runs along the circuits of the skull, 0..1. */
float dream_circuit(float s, float t);

#endif
