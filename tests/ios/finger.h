/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef FINGER_H
#define FINGER_H

#include <stdbool.h>

/* From any thread, once there is something on the screen. The simulator can take
 * a minute to get there, so the program says when, and not a clock. */
void finger_tap(void); /* the button */
void finger_drag(void); /* the list, up */
void finger_tap_field(void);

/* What the keyboard does in the view that has it: "Oi" becomes FINGER_TYPED,
 * with an accent made of two keys and one character at the start. */
#define FINGER_TYPED \
        "\xc2\xa1Oi, a\xc3\xa7\xc3\xa3o \xf0\x9f\x98\x80" /* ¡Oi, ação 😀 */
void finger_type(void);
void finger_enter(void);

/* the window that floats: a part of it, from 0 to 1 */
void finger_window_tap(float x, float y);
void finger_window_drag(float x, float y); /* its center, by these points */
/* after some time, says WHAT and where it is */
void finger_window_say(const char *what);
/* The same once it is not where it is now, or after a long time if it never
 * moves. finger_window_waits() is true until then. */
void finger_window_say_moved(const char *what);
bool finger_window_waits(void);

#endif
