/* SPDX-License-Identifier: GPL-3.0-only */
/* Shared by the files of this module only. */
#ifndef VULKUI_LG_H
#define VULKUI_LG_H

#include <vulkui/glass.h>

#include "internal.h"

typedef struct GlassState {
        GlassMode mode;
        uint32_t accent;
        GlassTheme theme;
        bool ready; /* the theme was made */
        /* where the last group of rows ended, and in which frame */
        float group_x, group_end;
        double group_time;
} GlassState;

#define GLASS_SWITCH_WIDTH 67 /* dp */

/* module.c */
GlassState *glass_state(VulkUI *); /* NULL without memory */
VulkUIColor glass_mode_color(VulkUI *, uint32_t light, uint32_t dark);

/* surface.c */

/* a piece with any color and any amount of it */
void glass_piece(VulkUI *, VulkUIRect, float radius, GlassKind, VulkUIColor);
/* What is held, over what was already drawn: from 0, nothing, to 1. */
void glass_lens(VulkUI *, VulkUIRect, float amount);
/* 0 to 1, as the finger holds it */
float glass_held(VulkUI *, VulkUIID, bool held);
/* The same for a knob that goes to another place: after a tap, however short it
 * was, it grows all the way, and only gets small again when it is there. left is
 * how much of the way is missing, from 0 to 1. */
float glass_moved(VulkUI *, VulkUIID, bool held, bool tapped, float left);
/* What was drawn since the mark grows under the finger, and goes a bit with it. */
void glass_give(VulkUI *, VulkUIID, VulkUIMark, VulkUIRect);
/* the light around the finger */
void glass_glow(VulkUI *, VulkUIID, VulkUIRect, float radius);
/* What is inside of a layer takes the touches that are not for its widgets; true
 * when one is lifted outside, or with the back button. */
bool glass_outside(VulkUI *, VulkUIID, VulkUIRect panel);

/* button.c */

/* the ones that are on another glass: only a color */
bool glass_flat_button(VulkUI *, VulkUIID, VulkUIRect, const char *,
                       VulkUIColor back, VulkUIColor text);

#endif
