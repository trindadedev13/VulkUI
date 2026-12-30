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
        VulkUIFile medium, bold, icons, mono, mono_italic; /* VulkUIConfig */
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

/* A file or a folder that was dropped on the window, only in the frame when it
 * happened; or NULL. */
const char *vulkui_dropped(const VulkUIApp *);

/* ---- */

/* What came after the name of the program in the command line; UTF-8. None in
 * Android. */
const char *const *vulkui_arguments(VulkUIApp *, int *count);
/* of the window; Android does not show it */
void vulkui_set_title(VulkUIApp *, const char *);

/* the next vulkui_next_frame() returns false, or true once more to save */
void vulkui_quit(VulkUIApp *);

/* Asks for a new frame. The only function here for any thread; the program has
 * to stop using it before vulkui_main() returns. */
void vulkui_wake(VulkUIApp *);

/* ANativeActivity * in Android, GLFWwindow * in the others */
void *vulkui_native_handle(VulkUIApp *);

#ifdef __cplusplus
}
#endif

#endif
