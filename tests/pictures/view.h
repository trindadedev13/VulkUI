/* SPDX-License-Identifier: GPL-3.0-only */
/* What the programs that go through all of an example by themselves have in
 * common: they say what is on the screen, and leave it there until take.sh has
 * its picture. */
#ifndef VIEW_H
#define VIEW_H

#include <stdbool.h>

#define SETTLE 1.5 /* seconds, for the animations */
#ifndef HOLD
#define HOLD 6.0 /* and for the picture, that some systems take long to do */
#endif

/* "view 01-name" for each one, "view end", or "FAIL why" */
void view_say(const char *what);
/* True if the last one was there for long enough: when the file of $TOUR_TAKEN
 * has that name too or, without one, after HOLD. seconds: since it was said. */
bool view_taken(double seconds);

#endif
