/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef DEMO_H
#define DEMO_H

#include <vulkui/glass.h>

enum { TAB_GLASS, TAB_CONTROLS, TAB_SETTINGS };

/* everything that the program remembers */
typedef struct Demo {
        int tab;
        VulkUIImage wallpaper; /* for the VulkUI that made it */
        const VulkUI *made_by;

        /* the drops: from the middle of the screen, in dp */
        float x, y;
        bool menu, favorite, alert, sheet;
        int sorted; /* the item with the check in the menu */

        bool wifi, airplane;
        float volume, light;
        int size; /* the segment */
        char search[64];
        char name[64];
        bool wants_search;
        int mode; /* a GlassMode */
        int color;
} Demo;

Demo demo_start(void);
void demo_draw(Demo *, VulkUI *);
/* what scrolls in a tab, for vulkui_scroll_to() */
VulkUIID demo_list(int tab);

#endif
