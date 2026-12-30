/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef VULKUI_IOS_H
#define VULKUI_IOS_H

#include "../app_internal.h"
#include "../threads.h"

/* There is only one window. UIKit has the main thread (ios.m), that writes here
 * what happens with the lock held, and the program has another one (loop.c). */
typedef struct VulkUIIOS {
        VulkUIApp app; /* has to be the first */
        VulkUILock lock;
        VulkUICondition changed;
        void *controller; /* UIViewController */
        void *layer; /* CAMetalLayer */

        /* protected by the lock */
        VulkUIEvent *events;
        size_t event_count, event_cap;
        int width, height; /* pixels */
        float density;
        float inset_top, inset_bottom, inset_keyboard; /* pixels */
        bool dark, still;
        bool hidden; /* iOS lets nobody draw in the background */
        bool stopped; /* and the program already knows, and saved */
        bool resized, scaled, woken;

        /* what the program wants in the keyboard */
        bool want_keyboard, want_lines;
        char want_text[VULKUI_TEXT_MAX];
        size_t want_cursor, want_max; /* bytes */
        VulkUIInput want_input;
        uint32_t want_revision;
        /* what the user did there */
        char *typed; /* allocated, or NULL */
        size_t typed_cursor;
        bool keyboard_closed;

        /* only for the thread of the program */
        bool told_hidden;
} VulkUIIOS;

/* ios.m */
/* a file that was linked with the program (see cmake/Ios.cmake), or NULL */
VulkUIFile vulkui_ios_font(const char *section);

/* keyboard.m */
/* behind this UIView, that already is in another one */
void vulkui_ios_keyboard_open(VulkUIIOS *, void *view);
/* from any thread, after changing what the program wants */
void vulkui_ios_keyboard_update(void);

/* loop.c: the thread. When it ends, so does the program. */
bool vulkui_ios_start(VulkUIIOS *);
void vulkui_ios_end(int result); /* ios.m */

#endif
