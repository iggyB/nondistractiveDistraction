/* The line with the actual numbers. */
#ifndef STATUS_H
#define STATUS_H

#include <stddef.h>

#include "stats.h"
#include "term.h"

/* t: seconds since the start; the line keeps moving so that it never burns in. */
void draw_status(Canvas *c, const Stats *s, float t, bool unicode);

/* A rate in bytes per second as text, such as "1.5 MB/s": at most 8 characters below 1 TB/s. */
void format_rate(char *buf, size_t n, double rate);

#endif
