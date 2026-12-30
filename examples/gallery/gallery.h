/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef GALLERY_H
#define GALLERY_H

#include <vulkui/material.h>

typedef enum GalleryPage {
        PAGE_BASICS,
        PAGE_ACTIONS,
        PAGE_INPUTS,
        PAGE_CONTENT,
        PAGE_FEEDBACK,
        PAGE_COUNT
} GalleryPage;

typedef enum GalleryModal {
        NOTHING,
        DIALOG,
        SHEET,
        ALERT,
        DATE,
        TIME
} GalleryModal;

#define GALLERY_IMAGES 6

typedef struct Gallery {
        GalleryPage page;
        GalleryModal showing;
        bool dark, follow_system;
        VulkUIVariant variant;
        bool drawer, menu; /* they are open */

        /* basics */
        int tab, option;
        float volume;
        VulkUIColorPicker picker;
        char name[32], email[64];

        /* actions */
        uint32_t group, connected, segments;
        bool favorite, split, fab_menu, toolbar;
        int toolbar_item;

        /* inputs */
        bool checked[3], notify;
        int radio, city;
        uint32_t chips;
        bool typed_chip;
        float level, balance, from, to;
        char password[32], notes[256], price[16], search[32];
        bool show_password, searching;
        M3Date date;
        M3Time time;

        /* content */
        int tabs, swiped;
        VulkUIImage images[GALLERY_IMAGES];

        /* feedback */
        float progress;
        int snackbars; /* how many were asked for */
        bool snackbar, tip, refreshing;
        double refresh_end;
} Gallery;

/* what is not 0 when it opens */
Gallery gallery_start(void);
/* It does not know about windows, so the tests can draw it without one. */
void gallery_draw(Gallery *, VulkUI *);

#endif
