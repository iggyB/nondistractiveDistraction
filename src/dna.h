/* The nanopore sequencer behind both DNA themes. Units: one column wide, half a row high.
 *
 * A double helix comes in from the right. A motor protein unzips it and feeds one strand
 * through a pore in a membrane; each base changes the current through the pore, which is
 * drawn below, moving along with the strand. CPU load is the speed of all this, memory in
 * use is how crowded the liquid is, disk traffic is DNA packed on spools for storage,
 * download is fuel for the motor, and upload is the ions that go through the pore.
 *
 * The strand is not random. It is a row of genes, each made of ATG, as in real ones, and
 * five numbers of four bases: CPU, memory, disk, download and upload at the time that part
 * of the strand came into view. A, C, G and T are the digits 0 to 3, the first counts
 * most. CPU and memory are in percent; for the rates see rate_of() in dna.c. */
#ifndef DNA_H
#define DNA_H

#include <stddef.h>

#include "theme.h"

#define GENE 23                     /* bases: ATG and five numbers of four */
#define APART 4                     /* columns between the bases of the single strand */
#define TURN 10.5f                  /* base pairs in a turn of the helix, as in nature */
#define MAX_FUEL 60
#define MAX_IONS 70
#define MAX_SPOOLS 9
#define MAX_FREED 160

enum { START = -1 };                /* dna_number(): ATG, and otherwise the reading */

typedef struct { float x, y, vx, vy, age, life; bool alive; } Mote;

typedef struct {
    float  w, h, clock, heat, crowd;
    double pos;                     /* on the strand; the base in the pore is the whole part */
    float  spin, speed;             /* speed in bases per second */
    float  x, y;                    /* the pore */
    float  step, amp;               /* the helix: columns per base pair, half its thickness */
    float  fork;                    /* columns from the pore to where the helix opens */
    float  flash, spark;            /* a base was read, and fuel was used: 1 fading to 0 */
    int    trace, letters, label;   /* rows of the graph: first, bases, numbers */
    Mote   fuel[MAX_FUEL], ion[MAX_IONS], spool[MAX_SPOOLS];
} Dna;

/* A cut through the helix: where its two strands are, and how near, -1..1. */
typedef struct { float y1, z1, y2, z2; } Cut;

extern Dna dna;

void  dna_init(float w, float h, const Stats *s);
void  dna_step(const Stats *s, float dt);
void  dna_release(void);

int   dna_base(long n);             /* 0..3 for A, C, G, T */
float dna_x(long n);                /* column of a base in the single strand and the graph */
float dna_strand(float x);          /* height of the single strand there */
Cut   dna_cut(float x);
float dna_level(long n);            /* the current while this base is in the pore, 0..1 */

/* If a number (or ATG) starts at base n, and all of it has been read: which one, and what
 * it says. Returns the number of bases, or 0. */
int   dna_number(long n, int *which, char *buf, size_t size);

/* The other strand, on its way out: base i of it, counted from the fork, is number
 * dna_fork() - i. Returns how many bases there are. */
int   dna_freed(float x[MAX_FREED], float y[MAX_FREED]);
long  dna_fork(void);

#endif
