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
        float inset_top, inset_bottom; /* pixels */
        bool dark, still;
        bool hidden; /* iOS lets nobody draw in the background */
        bool stopped; /* and the program already knows, and saved */
        bool resized, scaled, woken;

        /* only for the thread of the program */
        bool told_hidden;
} VulkUIIOS;

/* ios.m */
/* a file that was linked with the program (see cmake/Ios.cmake), or NULL */
VulkUIFile vulkui_ios_font(const char *section);

/* loop.c: the thread. When it ends, so does the program. */
bool vulkui_ios_start(VulkUIIOS *);
void vulkui_ios_end(int result); /* ios.m */

#endif
