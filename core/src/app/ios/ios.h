/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef VULKUI_IOS_H
#define VULKUI_IOS_H

#include "../app_internal.h"
#include "../threads.h"

/* One for each window: the one of vulkui_main() and the ones of
 * vulkui_window_open(), that are views over it. Each one has a thread for the
 * program (loop.c).
 *
 * UIKit only works on the main thread (ios.m, keyboard.m), that writes here what
 * happens, with the lock held. */
typedef struct VulkUIIOS VulkUIIOS;
struct VulkUIIOS {
        VulkUIApp app; /* has to be the first */
        VulkUIIOS *next;
        VulkUIID id;
        VulkUIWindow config; /* without .run: it is the one of vulkui_main() */
        VulkUIThread thread;
        VulkUICondition changed;
        void *layer; /* CAMetalLayer; written before the thread starts */

        /* protected by the lock: from the main thread */
        VulkUIEvent *events;
        size_t event_count, event_cap;
        int width, height; /* pixels */
        float density;
        float inset_top, inset_bottom, inset_keyboard; /* pixels */
        bool dark, still;
        bool hidden; /* iOS lets nobody draw in the background */
        bool stopped; /* and the program already knows, and saved */
        bool resized, scaled;
        bool woken, closing; /* or from any other one */
        /* what the user did in the keyboard */
        char *typed; /* allocated, or NULL */
        size_t typed_cursor;
        bool keyboard_closed;

        /* to it: see vulkui_ios_wake_main() */
        VulkUIRect handle; /* pixels */
        bool bars_changed, over_light;
        bool want_move, want_size;
        float want_x, want_y, want_width, want_height; /* dp */
        bool want_blur; /* the ones below changed */
        float want_radius, want_corner; /* dp */
        bool want_dark;
        bool blurred; /* and iOS does it: from the main thread */
        bool finished; /* the thread will not touch this again */
        /* in the keyboard */
        bool keyboard_changed; /* the ones below */
        bool want_keyboard, want_lines;
        char want_text[VULKUI_TEXT_MAX];
        size_t want_cursor, want_max; /* bytes */
        VulkUIInput want_input;
        uint32_t want_revision;

        /* only for the thread of the program */
        bool told_hidden;

        /* main thread only */
        void *view; /* VulkUIView, retained; NULL until it opens */
        bool started; /* it has a thread */
};

extern VulkUILock vulkui_ios_lock; /* of every window, and the list */

/* ios.m */
/* a file that was linked with the program (see cmake/Ios.cmake), or NULL */
VulkUIFile vulkui_ios_font(const char *section);
/* The main thread looks at what the windows want. From any thread, with the lock
 * or without it. */
void vulkui_ios_wake_main(void);
/* on the main thread: the keyboard moved, or is for another window */
void vulkui_ios_place_all(void);

/* keyboard.m, on the main thread */
void vulkui_ios_keyboard_open(void *parent); /* UIView */
/* looks at what the window wants */
void vulkui_ios_keyboard_update(VulkUIIOS *);
/* the window that is typing stops */
void vulkui_ios_keyboard_leave(void);
/* that window, or NULL */
VulkUIIOS *vulkui_ios_keyboard_owner(void);
/* where it starts, in points of the parent; if it is closed, very far below */
double vulkui_ios_keyboard_top(void);

/* loop.c */
/* of the thread, with vulkui_main() or the function of the window */
int vulkui_ios_run(VulkUIIOS *);

#endif
