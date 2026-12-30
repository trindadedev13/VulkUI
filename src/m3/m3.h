/* SPDX-License-Identifier: GPL-3.0-only */
/* Shared by the components of Material 3. The numbers of all of them come from
 * the tokens and the sources of androidx.compose.material3, in dp. */
#ifndef VULKUI_M3_H
#define VULKUI_M3_H

#include <vulkui/material.h>

#include "../internal.h"

#define M3_DISABLED 0.38f /* alpha of what is written */
#define M3_DISABLED_CONTAINER 0.1f

/* what is behind the contents of a component */
typedef struct M3Surface {
        VulkUIColor container, content; /* content: the color of the state */
        VulkUIColor outline;
        float border; /* pixels */
        float elevation; /* dp */
        bool disabled;
} M3Surface;

/* shadow, background, border and state */
void m3_surface(VulkUI *, VulkUIID, VulkUIRect, const float radii[4],
                const M3Surface *);
void m3_round_surface(VulkUI *, VulkUIID, VulkUIRect, float radius,
                      const M3Surface *);
/* a size that is animated when it changes; pixels */
float m3_size(VulkUI *, VulkUIID, int part, float target, VulkUISpring);
/* 0 or 1, animated and never out of there */
float m3_fraction(VulkUI *, VulkUIID, int part, bool on, VulkUISpring);
/* the elevation goes up when a mouse is over it */
float m3_elevation(VulkUI *, VulkUIID, float normal, float hovered);

/* an icon and a label in the middle of a rectangle; both are optional */
typedef struct M3Label {
        VulkUIIcon icon;
        float icon_size, gap; /* dp */
        VulkUIFont font;
        const char *text;
} M3Label;

float m3_label_width(const VulkUI *, const M3Label *);
void m3_label(VulkUI *, VulkUIRect, const M3Label *, VulkUIColor icon,
              VulkUIColor text);

/* the size of a widget that was asked for with 0 */
VulkUIRect m3_natural(VulkUIRect, float width, float height);
/* at least 48 dp, to be easier to touch */
VulkUIRect m3_touch_area(const VulkUI *, VulkUIRect);
/* goes from 0 to 1 again and again, while it is called; k: up to 8 of them */
float m3_phase(VulkUI *, VulkUIID, int k, float seconds);
/* a bubble with a text, from its bottom center: tooltips, and the values of the
 * sliders */
void m3_bubble(VulkUI *, VulkUIID, float x, float y, VulkUIFont, float radius,
               float height, const char *text);
/* A text field. If it is only read, a tap opens something else: returns true
 * then. */
bool m3_field(VulkUI *, VulkUIID, VulkUIRect, char *text, size_t size,
              const M3TextField *, bool only_read, bool open);
/* where a rectangle with this size goes, over an anchor or under it */
VulkUIRect m3_next_to(const VulkUI *, VulkUIRect anchor, float width,
                      float height, float space);
/* a button with only a label, that ends at a certain x, centered at y; moves x
 * to its start */
bool m3_text_button(VulkUI *, VulkUIID, float *x, float y, const char *label,
                    VulkUIColor);
float m3_text_button_width(const VulkUI *, const char *label);
/* the thickness of a divider; its place is made of whole pixels */
float m3_line(const VulkUI *);
/* the id of item i */
VulkUIID m3_item(VulkUIID, int i);

#endif
