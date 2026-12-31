/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef ADAPTIVE_FORM_H
#define ADAPTIVE_FORM_H

#include <vulkui/adaptive.h>

typedef enum FormPlace { PLACE_ALBUM, PLACE_WIDGETS, PLACE_SETTINGS } FormPlace;

/* everything that the program remembers */
typedef struct Form {
        int look; /* a VulkUILook */
        int appearance; /* a VulkUIAppearance */
        int place;

        /* the album */
        int plan;
        bool backup, sheet, dialog, menu, drawer, message;
        float quality;
        char name[64], notes[256];
        int saved; /* times */
        bool erased;

        /* the widgets */
        int tab, radio;
        bool check, chips[3];
        float from, to;
        char search[64];
        bool share, tip; /* open */
        int clicked; /* the last one of the group, from 1 on */

        /* the settings */
        char find[64];
        bool finding;
        bool wifi, bluetooth, refreshing;
        double refreshed; /* when it began */
        int language;
        VulkUIDate date;
        VulkUITime time;
        bool ask_date, ask_time;
} Form;

Form form_start(void);
void form_draw(Form *, VulkUI *);
/* the list of each place, for tests */
VulkUIID form_list(int place);

#endif
