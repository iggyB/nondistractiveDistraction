/* CPU, memory, network and disk activity, sampled from /proc and smoothed for display. */
#ifndef STATS_H
#define STATS_H

#include <math.h>
#include <stdbool.h>

typedef struct {
    int    ncores;
    float *core;        /* load per core, 0..1 */
    float  cpu;         /* total load, 0..1 */
    float  peak;        /* busiest core, 0..1 */
    float  heat;        /* see heat_of(), 0..1; use for mood */
    float  mem;         /* memory in use, 0..1 */
    float  full;        /* the same with low values lifted, 0..1; for drawing */
    double rx, tx;      /* download / upload in bytes per second */
    double io;          /* reading plus writing of all disks, in bytes per second */
    float  down, up, disk;  /* rx, tx and io on a log scale: 1 KB/s = 0, 1 GB/s = 1 */
    float  hour;        /* local time of day, 0..24; a demo day lasts 90 seconds */
} Stats;

/* How busy the computer feels: mostly the total load, but one busy core out of many
 * shows as well. Low values are lifted so that they are visible. */
static inline float heat_of(float cpu, float peak)
{
    return powf(0.75f * cpu + 0.25f * peak, 0.6f);
}

static inline float full_of(float mem)
{
    return powf(mem, 0.6f);
}

/* iface: interface to watch, or NULL for automatic. demo: made-up, cycling load.
 * Returns false (with a message) if the data is not available. */
bool stats_open(const char *iface, bool demo);

/* Call once per frame with the current time in seconds. */
const Stats *stats_update(double now);

void stats_close(void);

#endif
