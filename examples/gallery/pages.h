/* SPDX-License-Identifier: GPL-3.0-only */
/* Shared by the pages of the gallery. */
#ifndef PAGES_H
#define PAGES_H

#include "gallery.h"

enum {
        ID_LIST = 1, /* one for each page */
        ID_BAR = 10,
        ID_NAVIGATION,
        ID_THEME_MENU,
        ID_DRAWER,
        ID_MODAL,
        ID_FAB,
        ID_TOOLBAR,
        ID_SNACKBAR,
        ID_PULL,
        ID_SEARCH,
        ID_DRAWER_ITEM = 50,
        /* each page has its own from here on */
        ID_BASICS = 1000,
        ID_ACTIONS = 2000,
        ID_INPUTS = 3000,
        ID_CONTENT = 4000,
        ID_FEEDBACK = 5000
};

/* a card with a title */
VulkUIColumn section_begin(VulkUI *, VulkUIID, VulkUIColumn *list,
                           const char *title);
void section_end(VulkUI *, VulkUIID, VulkUIColumn *list, const VulkUIColumn *);
/* a switch with its label; a tap in any place of the row counts */
bool switch_row(VulkUI *, VulkUIID, VulkUIRect, const char *label, bool *on);
/* a small text over something */
void caption(VulkUI *, VulkUIColumn *, const char *);

void draw_basics(Gallery *, VulkUI *, VulkUIColumn *);
void draw_actions(Gallery *, VulkUI *, VulkUIColumn *);
void draw_inputs(Gallery *, VulkUI *, VulkUIColumn *);
void draw_content(Gallery *, VulkUI *, VulkUIColumn *);
void draw_feedback(Gallery *, VulkUI *, VulkUIColumn *);
/* dialogs and sheets */
void draw_modal(Gallery *, VulkUI *);

#endif
