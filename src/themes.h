/* All the themes there are, for the program and for the website. */
#ifndef THEMES_H
#define THEMES_H

#include "theme.h"

typedef struct {
    const char  *name, *desc;
    const Theme *ascii, *unicode;
} ThemeEntry;

extern const ThemeEntry themes[];
extern const int        nthemes;
#define MAX_THEMES 32

#define FADE_TIME 0.8f      /* seconds for the old one to go, and for the new to come */

/* Hide part of the picture, 0..1, for the change to another theme: the Unicode
 * version darkens, and the ASCII one, with its few colours, crumbles. */
void cover(Canvas *c, float amount, bool unicode);

#endif
