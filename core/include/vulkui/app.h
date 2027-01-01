/* SPDX-License-Identifier: GPL-3.0-only */
/* Runs a program on Android, iOS, Windows, Linux, macOS and in a browser: window, GPU,
 * touch or mouse, keyboard and font. The program writes vulkui_main() instead of main(),
 * and it is the same on all of them:
 *
 *      int vulkui_main(VulkUIApp *app)
 *      {
 *              VulkUI *ui = vulkui_open(app, &(VulkUIAppConfig){ .title = "Hi" });
 *              int clicks = 0;
 *
 *              // once for each frame, until the window is closed
 *              while (vulkui_next_frame(app)) {
 *                      VulkUIRect r = { 40, 200, 600, 120 };
 *
 *                      // draws it, and returns true if it was clicked
 *                      if (m3_button(ui, 1, r, "Click", NULL))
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
        /* Android and iOS: what the system draws behind the program, as a video,
         * is seen while vulkui_show_behind() is on. It starts off. */
        bool see_through;
} VulkUIAppConfig;

/* Written by the program. It runs in a thread of its own, not in the main one,
 * except in a browser, where it only stops in vulkui_next_frame(); in
 * Android it is attached to the JVM, and may run again in the same process: for
 * example, when Android makes a new activity to switch between light and dark. */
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
 * happened; or NULL. Only on computers. */
const char *vulkui_dropped(const VulkUIApp *);

/* ---- */

/* What came after the name of the program in the command line; UTF-8. Only on
 * computers: the others have none. */
const char *const *vulkui_arguments(VulkUIApp *, int *count);
/* of the window; phones do not show it */
void vulkui_set_title(VulkUIApp *, const char *);

/* The whole screen where the window is, without borders, or the window as it was.
 * Only on computers: a program for a phone always has all of it, and in a browser
 * it is the person who asks for it. */
void vulkui_set_fullscreen(VulkUIApp *, bool);
bool vulkui_is_fullscreen(VulkUIApp *);

/* the next vulkui_next_frame() returns false, or true once more to save */
void vulkui_quit(VulkUIApp *);

/* Asks for a new frame. The only function here for any thread; the program has
 * to stop using it before vulkui_main() returns. */
void vulkui_wake(VulkUIApp *);

/* Puts a text where the other programs paste from. A browser only allows it in the
 * frame of a click. For what others copied, see vulkui_clipboard(). */
void vulkui_copy(VulkUIApp *, const char *text);

/* ANativeActivity * in Android, or NULL in a window that floats; GLFWwindow * in
 * computers, only for the functions of GLFW that any thread can call; in a browser,
 * the CSS selector of the canvas; UIViewController * on iOS, for its main thread */
void *vulkui_native_handle(VulkUIApp *);

/* ---- more windows ----
 *
 * On a computer they are windows as any other. In a browser they are over the
 * page, or in its canvas with data-vulkui-window="ID". In Android they float over the
 * other apps, as the ones of a Service. On iOS no program can do that, and they
 * float only over the program itself.
 *
 *      // notes is the function of the window; the size is in dp
 *      vulkui_window_open(app, ID_NOTES,
 *                         &(VulkUIWindow){ .run = notes,
 *                                          .width = 320, .height = 240 });
 *
 * Each one runs a function like vulkui_main(), in a thread of its own and with a
 * VulkUIApp and a VulkUI of its own: it calls vulkui_open(), that opens it with
 * the title that it says, and vulkui_next_frame(). It stays open when
 * vulkui_main() returns, until its function returns too, and the program ends
 * after the last one. What it shares with others needs a mutex or atomics, and
 * vulkui_wake_all() when it changes.
 *
 * Android needs android.permission.SYSTEM_ALERT_WINDOW in the manifest, and that
 * the user allows it in the settings. The others always allow it:
 *
 *      // before opening one: the user answers in another screen
 *      if (!vulkui_window_allowed(app))
 *              vulkui_window_ask(app); */

typedef struct VulkUIWindow {
        int (*run)(VulkUIApp *, void *data);
        void *data; /* it may outlive vulkui_main(): no local variables */
        /* In dp. A width or height of 0 is the one of the screen in phones, and
         * the one of VulkUIAppConfig on a computer; there, x and y of 0 let the
         * system choose the place. */
        float x, y, width, height;
        /* What is not drawn shows what is behind; if not, or if the system can
         * not do it (X11 without a compositor), the background of the theme. */
        bool transparent;
        /* in Android and iOS, always */
        bool frameless; /* without title nor borders: see vulkui_window_handle() */
        bool on_top; /* of the other windows, even without the focus */
        bool blur; /* it will use vulkui_window_blur(); with transparent */
} VulkUIWindow;

/* the user may allow it, or not, at any time */
bool vulkui_window_allowed(VulkUIApp *);
/* opens the settings where it is allowed */
void vulkui_window_ask(VulkUIApp *);

/* The id is chosen by the program, and any window can use it. If there already
 * is one with it, does nothing. False if it is not allowed or could not. */
bool vulkui_window_open(VulkUIApp *, VulkUIID, const VulkUIWindow *);
/* all the windows get a new frame when one of these closes */
bool vulkui_window_is_open(VulkUIApp *, VulkUIID);
/* its vulkui_next_frame() returns false, as in vulkui_quit() */
void vulkui_window_close(VulkUIApp *, VulkUIID);

/* These are for the window itself. On the whole screen of a phone they do
 * nothing, and Wayland lets no program move its windows.
 *
 * From now on, dragging from this part moves the window. A tap there still is for
 * the program, so it can have buttons, or be all of it. */
void vulkui_window_handle(VulkUIApp *, VulkUIRect);
/* in dp; in Android and iOS it never leaves the screen */
void vulkui_window_move(VulkUIApp *, float x, float y);
void vulkui_window_resize(VulkUIApp *, float width, float height);
/* Blurs what the other programs show behind the window, by a radius in dp; 0 stops
 * it. It is in all of the window, whose corners have the other radius. For each
 * frame: false while the system does not do it, and then what is there should be
 * drawn opaque. Who has it:
 *
 *      Android   12 or later, if the phone can and it is not saving battery
 *      Windows   10 or later, if the driver lets a window of Vulkan be
 *                transparent; the corners are the ones of Windows 11, of 8 dp,
 *                and in 10 there are none
 *      macOS     always
 *      Linux     KDE: the others have none, or only the one that the user sets
 *      iOS       always, over the program itself
 *      browser   over the page, if .frameless
 *
 * In Windows, macOS, Linux and iOS the system chooses the radius. It is off if the
 * user asked for less transparency. */
bool vulkui_window_blur(VulkUIApp *, float radius, float corner);

/* Brings the window of vulkui_main() to the front, or runs it again if it was
 * closed. */
void vulkui_show_main(VulkUIApp *);
/* vulkui_wake() for every window of the program */
void vulkui_wake_all(VulkUIApp *);

#ifdef __cplusplus
}
#endif

#endif
