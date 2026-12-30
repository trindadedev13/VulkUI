/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef FINGER_H
#define FINGER_H

/* From any thread, once there is something on the screen. The simulator can take
 * a minute to get there, so the program says when, and not a clock. */
void finger_tap(void); /* the button */
void finger_drag(void); /* the list, up */

#endif
