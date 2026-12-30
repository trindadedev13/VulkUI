/* SPDX-License-Identifier: GPL-3.0-only */
/* Runs a program on Android, Windows, Linux and macOS: window, Vulkan, touch or
 * mouse, keyboard and font. The program writes vulkui_main() instead of main(),
 * and it is the same on all of them:
 *
 *      int vulkui_main(VulkUIApp *app)
 *      {
 *              VulkUI *ui = vulkui_open(app, &(VulkUIAppConfig){ .title = "Hi" });
 *              int clicks = 0;
 *
 *              while (vulkui_next_frame(app)) {
 *                      VulkUIRect r = { 40, 200, 600, 120 };
 *
 *                      if (vulkui_button(ui, 1, r, "Click", VULKUI_PRIMARY, true))
 *                              ++clicks;
 *              }
 *              return 0;
 *      }
 *
 * In CMake, link vulkui::app. */
#ifndef VULKUI_APP_H
#define VULKUI_APP_H

#include <vulkui/vulkui.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct VulkUIApp VulkUIApp;

/* All of it is optional. */
typedef struct VulkUIAppConfig {
        const char *title; /* of the window; in Android, only for the log */
        int width, height; /* of the window, in dp; Android ignores it */
        /* contents of a .ttf file; NULL: a font of the system */
        const void *font;
        size_t font_size;
        VulkUIFile medium, bold, icons; /* see VulkUIConfig */
        float text_sizes[VULKUI_FONT_COUNT]; /* the same */
} VulkUIAppConfig;

/* Written by the program. In Android it runs in a thread of its own, attached to
 * the JVM, and may run again in the same process: for example, when Android
 * makes a new activity to switch between light and dark. */
int vulkui_main(VulkUIApp *);

/* Opens the window. Call it once, first. If it returns NULL the reason is in the
 * log, and there is nothing to do but to return. config may be NULL. */
VulkUI *vulkui_open(VulkUIApp *, const VulkUIAppConfig *config);

/* Shows the frame that was just described and waits until there is a reason for
 * another one. False when it is time to leave. */
bool vulkui_next_frame(VulkUIApp *);

/* ---- about the current frame ---- */

/* True in one frame when the program stops being visible or is about to end.
 * Save now: it may be killed without another notice. */
bool vulkui_is_leaving(const VulkUIApp *);
/* true in one frame when the language or something like that changed */
bool vulkui_settings_changed(const VulkUIApp *);

/* ---- */

/* the next vulkui_next_frame() returns false, or true once more to save */
void vulkui_quit(VulkUIApp *);

/* Asks for a new frame. The only function here for any thread; the program has
 * to stop using it before vulkui_main() returns. */
void vulkui_wake(VulkUIApp *);

/* ANativeActivity * in Android, or NULL in a window that floats; GLFWwindow * in
 * the others */
void *vulkui_native_handle(VulkUIApp *);

/* ---- windows that float over the other apps ----
 *
 * Only in Android; in the others vulkui_float_open() returns false. They need
 * android.permission.SYSTEM_ALERT_WINDOW in the manifest, and that the user
 * allows it in the settings:
 *
 *      if (!vulkui_float_allowed(app))
 *              vulkui_float_ask(app);
 *      else
 *              vulkui_float_open(app, ID_BUBBLE,
 *                                &(VulkUIFloat){ .run = bubble,
 *                                                .width = 64, .height = 64 });
 *
 * Each one runs a function like vulkui_main(), in a thread of its own and with a
 * VulkUIApp and a VulkUI of its own: it calls vulkui_open() and
 * vulkui_next_frame(), and everything that works on the screen works there. It
 * stays open when vulkui_main() returns, until its function returns too. What it
 * shares with others needs a mutex or atomics, and vulkui_wake_all() when it
 * changes. */

typedef struct VulkUIFloat {
        int (*run)(VulkUIApp *, void *data);
        void *data; /* it may outlive vulkui_main(): no local variables */
        /* in dp; a width or height of 0 is the one of the screen */
        float x, y, width, height;
        /* what is not drawn shows what is behind; if not, the background of the
         * theme */
        bool transparent;
} VulkUIFloat;

/* the user may allow it, or not, at any time */
bool vulkui_float_allowed(VulkUIApp *);
/* opens the settings where it is allowed */
void vulkui_float_ask(VulkUIApp *);

/* The id is chosen by the program, and any window can use it. If there already
 * is one with it, does nothing. False if it is not allowed. */
bool vulkui_float_open(VulkUIApp *, VulkUIID, const VulkUIFloat *);
/* all the windows get a new frame when one of these closes */
bool vulkui_float_is_open(VulkUIApp *, VulkUIID);
/* its vulkui_next_frame() returns false, as in vulkui_quit() */
void vulkui_float_close(VulkUIApp *, VulkUIID);

/* These are for the window that floats itself; on the screen they do nothing.
 *
 * From now on, dragging from this part moves the window. A tap there still is for
 * the program, so it can have buttons, or be all of it. */
void vulkui_float_handle(VulkUIApp *, VulkUIRect);
/* in dp; it never leaves the screen */
void vulkui_float_move(VulkUIApp *, float x, float y);
void vulkui_float_resize(VulkUIApp *, float width, float height);

/* Opens the app on the whole screen, or brings it back. */
void vulkui_show_screen(VulkUIApp *);
/* vulkui_wake() for every window of the program */
void vulkui_wake_all(VulkUIApp *);

#ifdef __cplusplus
}
#endif

#endif
