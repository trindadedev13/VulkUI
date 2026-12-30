/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef VULKUI_DESKTOP_H
#define VULKUI_DESKTOP_H

#include "../app_internal.h"
#include "../threads.h"

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

/* what only the main thread can do, while the one of the window waits */
typedef enum VulkUIJob {
        JOB_NOTHING,
        JOB_OPEN,
        JOB_SURFACE,
        JOB_PASTE
} VulkUIJob;

/* One for each window: the one of vulkui_main() and the ones of
 * vulkui_window_open(). Each one has a thread for the program (loop.c).
 *
 * GLFW only works on the main thread, that waits for events (desktop.c) and
 * writes them here (events.c), with the lock held. */
typedef struct VulkUIDesktop VulkUIDesktop;
struct VulkUIDesktop {
        VulkUIApp app; /* has to be the first */
        VulkUIDesktop *next;
        VulkUIID id;
        VulkUIWindow config; /* without .run: it is the one of vulkui_main() */
        VulkUIThread thread;
        VulkUICondition changed;
        GLFWwindow *window; /* written while its thread waits */

        /* protected by the lock: from the main thread */
        VulkUIEvent *events;
        size_t event_count, event_cap;
        int width, height; /* pixels */
        float density;
        bool minimized, resized, scaled, closing;
        bool woken; /* or from any other one */
        /* to it */
        VulkUIJob job;
        VkInstance instance;
        VkSurfaceKHR surface;
        VkResult surface_result;
        bool surface_transparent;
        char *pasted; /* allocated, or NULL */
        bool typing;
        bool own_text; /* what is typed is for vulkui_typing() */
        VulkUIRect handle;
        bool want_move, want_size, want_focus;
        float want_x, want_y, want_width, want_height; /* dp */
        char *want_copy, *want_title; /* allocated, or NULL */
        VulkUIPointer want_pointer;
        bool finished; /* the thread will not touch this again */

        /* main thread only */
        VulkUIPointer pointer;
        unsigned mods; /* VulkUIMods */
        bool down;
        bool may_drag, dragging; /* the mouse moves the window */
        double start_x, start_y; /* of the mouse, in the window */
};

/* desktop.c */
extern VulkUILock vulkui_desktop_lock; /* of every window, and the list */
/* there is something for it: it does not wait */
void vulkui_desktop_tell_main(void);
void vulkui_desktop_wake_main(void);
/* asks the main thread and waits; without the lock */
void vulkui_desktop_ask(VulkUIDesktop *, VulkUIJob);

/* events.c, on the main thread */
void vulkui_desktop_listen(VulkUIDesktop *);

#ifdef __APPLE__
/* macos.m, after there is a surface: what is not drawn shows what is behind */
void vulkui_macos_clear_layer(GLFWwindow *);
#endif

/* loop.c */
/* of the thread, with vulkui_main() or the function of the window */
int vulkui_desktop_run(VulkUIDesktop *);

#endif
