/* The panel that explains how to read a theme, with the readings of the moment. */
#ifndef HELP_H
#define HELP_H

#include "stats.h"
#include "term.h"

#define HELP_SECONDS 120    /* then it closes by itself */

enum { CPU, MEMORY, DISK, DOWNLOAD, UPLOAD, HELP_ROWS };

/* What each reading does in the scene, and what else is good to know: in both versions,
 * and in the ASCII or the Unicode version only. NULL where there is nothing to say. */
typedef struct {
    const char *name, *row[HELP_ROWS], *note, *ascii, *unicode;
} Help;

extern const char *const help_label[HELP_ROWS];

/* NULL if there is no explanation for this theme. */
const Help *help_for(const char *theme);

/* t: seconds since it was opened; now and then it changes places, so that it never
 * burns in. Returns false if there is no explanation for this theme. */
bool draw_help(Canvas *c, const char *theme, const Stats *s, float t, bool unicode);

#endif
