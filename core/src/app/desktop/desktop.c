/* SPDX-License-Identifier: GPL-3.0-only */
/* Windows, Linux and macOS, through GLFW: the main thread, that opens the
 * windows and hears about them, and the functions to ask for one. */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "../../internal.h"
#include "desktop.h"

#define WIDTH 420
#define HEIGHT 800

#if !defined _WIN32 && !defined __APPLE__
/* In X11 all the threads read the same connection. The driver, while it shows a
 * frame, may be the one that receives an event of ours, and GLFW does not notice
 * until it looks again: so, it does while something moves. */
#define LOOK_AGAIN
#define LOOK_INTERVAL 0.02 /* seconds */
#define LOOK_TIME 1 /* after the last frame */
#endif

VulkUILock vulkui_desktop_lock = VULKUI_LOCK_INIT;
/* protected by the lock */
static VulkUIDesktop *windows;
static VulkUICondition asked; /* for the main thread, if there is no GLFW */
static bool has_glfw;
/* of the command line */
static const char *const *arguments;
static int argument_count;
static const char *why_not;
#ifdef LOOK_AGAIN
static double last_frame;
static bool looking;
#endif

/* ---- the main thread ---- */

/* It does not wait. With the lock or without it. */
void vulkui_desktop_tell_main(void)
{
        if (has_glfw)
                glfwPostEmptyEvent();
        else
                condition_tell(&asked);
}

void vulkui_desktop_wake_main(void)
{
#ifdef LOOK_AGAIN
        bool wake;

        lock(&vulkui_desktop_lock);
        wake = has_glfw && !looking;
        last_frame = has_glfw ? glfwGetTime() : 0;
        looking = true;
        unlock(&vulkui_desktop_lock);
        if (wake)
                vulkui_desktop_tell_main();
#endif
}

static void wait_for_events(void)
{
        bool look = false;

        if (!has_glfw) {
                lock(&vulkui_desktop_lock);
                condition_wait(&asked, &vulkui_desktop_lock, 0.1f);
                unlock(&vulkui_desktop_lock);
                return;
        }
#ifdef LOOK_AGAIN
        lock(&vulkui_desktop_lock);
        look = looking = glfwGetTime() - last_frame < LOOK_TIME;
        unlock(&vulkui_desktop_lock);
        if (look)
                glfwWaitEventsTimeout(LOOK_INTERVAL);
#endif
        if (!look)
                glfwWaitEvents();
}

/* pixels of a dp, in the units that the system uses for windows */
static float units(GLFWwindow *w)
{
        float x, y;
        int width, height, fw, fh;

        glfwGetWindowContentScale(w, &x, &y);
        glfwGetWindowSize(w, &width, &height);
        glfwGetFramebufferSize(w, &fw, &fh);
        return fw > 0 ? x * (float)width / (float)fw : x;
}

static void set_position(VulkUIDesktop *d, float x, float y)
{
        float u = units(d->window);

        glfwSetWindowPos(d->window, (int)lroundf(x * u), (int)lroundf(y * u));
}

static GLFWwindow *create_window(int width, int height, const char *title,
                                 bool transparent)
{
#if !defined _WIN32 && !defined __APPLE__
        return vulkui_linux_create_window(width, height, title, transparent);
#else
        (void)transparent;
        return glfwCreateWindow(width, height, title, NULL, NULL);
#endif
}

static void open_window(VulkUIDesktop *d)
{
        const VulkUIAppConfig *c = &d->app.config;
        const VulkUIWindow *w = &d->config;
        const char *why = why_not;
        float width = w->width > 0 ? w->width : (float)c->width;
        float height = w->height > 0 ? w->height : (float)c->height;
        float y;

        if (has_glfw) {
                glfwDefaultWindowHints();
                glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
                glfwWindowHint(GLFW_SCALE_TO_MONITOR, GLFW_TRUE);
                glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
                glfwWindowHint(GLFW_DECORATED, !w->frameless);
                glfwWindowHint(GLFW_FLOATING, w->on_top);
                glfwWindowHint(GLFW_TRANSPARENT_FRAMEBUFFER, w->transparent);
                d->window = create_window(
                        width > 0 ? (int)lroundf(width) : WIDTH,
                        height > 0 ? (int)lroundf(height) : HEIGHT, c->title,
                        w->transparent);
                if (!d->window)
                        glfwGetError(&why);
        }
        if (!d->window) {
                vulkui_os_log(&d->app, why ? why : "Could not open a window");
                return;
        }
        glfwGetFramebufferSize(d->window, &d->width, &d->height);
        glfwGetWindowContentScale(d->window, &d->density, &y);
        d->surface_transparent =
                w->transparent && glfwGetWindowAttrib(
                                          d->window,
                                          GLFW_TRANSPARENT_FRAMEBUFFER);
        if (w->x != 0 || w->y != 0)
                set_position(d, w->x, w->y);
        vulkui_desktop_listen(d);
        glfwShowWindow(d->window);
}

/* takes what the thread left there, and leaves NULL */
static char *take(char **text)
{
        char *taken;

        lock(&vulkui_desktop_lock);
        taken = *text;
        *text = NULL;
        unlock(&vulkui_desktop_lock);
        return taken;
}

static void do_copy(VulkUIDesktop *d)
{
        char *text = take(&d->want_copy);

        if (text)
                glfwSetClipboardString(d->window, text);
        free(text);
}

static char *copy_of(const char *text)
{
        size_t size = strlen(text) + 1;
        char *copy = malloc(size);

        if (copy)
                memcpy(copy, text, size);
        return copy;
}

static void do_paste(VulkUIDesktop *d)
{
        const char *text;

        do_copy(d); /* it may be its own */
        text = glfwGetClipboardString(d->window);
        d->pasted = text ? copy_of(text) : NULL;
}

static void open_surface(VulkUIDesktop *d)
{
        d->surface_result = glfwCreateWindowSurface(d->instance, d->window,
                                                    NULL, &d->surface);
#ifdef __APPLE__
        if (d->surface_result == VK_SUCCESS && d->surface_transparent)
                vulkui_macos_clear_layer(d->window);
#endif
}

static void do_job(VulkUIDesktop *d)
{
        VulkUIJob job;

        lock(&vulkui_desktop_lock);
        job = d->job;
        unlock(&vulkui_desktop_lock);
        /* without the lock: GLFW may call events.c. The thread is waiting */
        if (job == JOB_OPEN)
                open_window(d);
        else if (job == JOB_SURFACE)
                open_surface(d);
        else if (job == JOB_PASTE)
                do_paste(d);
        else
                return;
        lock(&vulkui_desktop_lock);
        d->job = JOB_NOTHING;
        condition_tell(&d->changed);
        unlock(&vulkui_desktop_lock);
}

static void set_pointer(VulkUIDesktop *d, VulkUIPointer p)
{
        static const int shapes[] = {
                [VULKUI_POINTER_ARROW] = GLFW_ARROW_CURSOR,
                [VULKUI_POINTER_TEXT] = GLFW_IBEAM_CURSOR,
                [VULKUI_POINTER_HAND] = GLFW_HAND_CURSOR,
                [VULKUI_POINTER_SIDES] = GLFW_HRESIZE_CURSOR
        };
        static GLFWcursor *cursors[VULKUI_POINTER_SIDES + 1];

        if (p == d->pointer)
                return;
        if ((p == VULKUI_POINTER_NONE) != (d->pointer == VULKUI_POINTER_NONE))
                glfwSetInputMode(d->window, GLFW_CURSOR,
                                 p == VULKUI_POINTER_NONE ? GLFW_CURSOR_HIDDEN :
                                                            GLFW_CURSOR_NORMAL);
        if (p == VULKUI_POINTER_NONE) {
                d->pointer = p;
                return;
        }
        if (!cursors[p])
                cursors[p] = glfwCreateStandardCursor(shapes[p]);
        glfwSetCursor(d->window, cursors[p]);
        d->pointer = p;
}

/* the one that has most of the window; Wayland does not tell, and then it is the
 * first one */
static GLFWmonitor *monitor_of(GLFWwindow *w)
{
        GLFWmonitor **all, *best = glfwGetPrimaryMonitor();
        int n = 0, i, x, y, width, height, most = 0;

        all = glfwGetMonitors(&n);
        glfwGetWindowPos(w, &x, &y);
        glfwGetWindowSize(w, &width, &height);
        for (i = 0; i < n; ++i) {
                const GLFWvidmode *mode = glfwGetVideoMode(all[i]);
                int mx, my, left, top, right, bottom;

                if (!mode)
                        continue;
                glfwGetMonitorPos(all[i], &mx, &my);
                left = x > mx ? x : mx;
                top = y > my ? y : my;
                right = x + width < mx + mode->width ? x + width :
                                                       mx + mode->width;
                bottom = y + height < my + mode->height ? y + height :
                                                          my + mode->height;
                if (right > left && bottom > top &&
                    (right - left) * (bottom - top) > most) {
                        most = (right - left) * (bottom - top);
                        best = all[i];
                }
        }
        return best;
}

static void set_full(VulkUIDesktop *d, bool full)
{
        GLFWmonitor *monitor;
        const GLFWvidmode *mode;

        if (full == (glfwGetWindowMonitor(d->window) != NULL))
                return;
        if (!full) {
                glfwSetWindowMonitor(d->window, NULL, d->old_x, d->old_y,
                                     d->old_width, d->old_height,
                                     GLFW_DONT_CARE);
                return;
        }
        monitor = monitor_of(d->window);
        mode = monitor ? glfwGetVideoMode(monitor) : NULL;
        if (!mode)
                return;
        glfwGetWindowPos(d->window, &d->old_x, &d->old_y);
        glfwGetWindowSize(d->window, &d->old_width, &d->old_height);
        glfwSetWindowMonitor(d->window, monitor, 0, 0, mode->width,
                             mode->height, mode->refreshRate);
}

/* It also changes with the size of the window and with the settings. */
static void update_blur(VulkUIDesktop *d)
{
        VulkUIBlur b = { 0 }, *last = &d->blur;
        float u;
        bool on;

        lock(&vulkui_desktop_lock);
        if (d->config.blur && d->surface_transparent && d->want_radius > 0)
                b = (VulkUIBlur){ .radius = d->want_radius,
                                  .corner = d->want_corner,
                                  .dark = d->want_dark };
        unlock(&vulkui_desktop_lock);
        if (b.radius > 0 && !vulkui_desktop_can_blur())
                b = (VulkUIBlur){ 0 };
        if (b.radius > 0) {
                u = units(d->window);
                b.radius *= u;
                b.corner *= u;
                glfwGetWindowSize(d->window, &b.width, &b.height);
        }
        if (b.radius == last->radius && b.corner == last->corner &&
            b.width == last->width && b.height == last->height &&
            b.dark == last->dark)
                return;
        *last = b;
        on = vulkui_desktop_blur(d->window, &b);
        lock(&vulkui_desktop_lock);
        if (d->blurred != on) { /* what it draws depends on it */
                d->blurred = on;
                d->woken = true;
                condition_tell(&d->changed);
        }
        unlock(&vulkui_desktop_lock);
}

static void do_wishes(VulkUIDesktop *d)
{
        VulkUIPointer pointer;
        bool move, size, focus, full;
        float x, y, width, height;
        char *title;

        if (!d->window)
                return;
        lock(&vulkui_desktop_lock);
        move = d->want_move;
        size = d->want_size;
        focus = d->want_focus;
        x = d->want_x;
        y = d->want_y;
        width = d->want_width;
        height = d->want_height;
        pointer = d->want_pointer;
        full = d->want_full;
        d->want_move = d->want_size = d->want_focus = false;
        unlock(&vulkui_desktop_lock);
        do_copy(d);
        title = take(&d->want_title);
        if (title)
                glfwSetWindowTitle(d->window, title);
        free(title);
        set_pointer(d, pointer);
        if (full != d->full) {
                set_full(d, full);
                lock(&vulkui_desktop_lock);
                d->full = full;
                unlock(&vulkui_desktop_lock);
        }
        if (move)
                set_position(d, x, y);
        if (size && width > 0 && height > 0) {
                float u = units(d->window);

                glfwSetWindowSize(d->window, (int)lroundf(width * u),
                                  (int)lroundf(height * u));
        }
        if (focus) {
                glfwRestoreWindow(d->window);
                glfwFocusWindow(d->window);
        }
        update_blur(d);
}

/* the thread already ended */
static void close_window(VulkUIDesktop *d)
{
        VulkUIDesktop **p;
        size_t i;

        lock(&vulkui_desktop_lock);
        for (p = &windows; *p != d; p = &(*p)->next)
                ;
        *p = d->next;
        unlock(&vulkui_desktop_lock);
        thread_join(d->thread);
        if (d->window)
                glfwDestroyWindow(d->window);
        for (i = 0; i < d->event_count; ++i)
                free(d->events[i].text);
        free(d->events);
        free(d->want_copy);
        free(d->want_title);
        condition_close(&d->changed);
        free(d);
        vulkui_wake_all(NULL); /* they may show if it is open */
}

/* False when there are no windows left. Only this thread takes them out of the
 * list, so they can be used without the lock. */
static bool serve(void)
{
        VulkUIDesktop *d, *next;
        bool finished;

        lock(&vulkui_desktop_lock);
        d = windows;
        unlock(&vulkui_desktop_lock);
        for (; d; d = next) {
                lock(&vulkui_desktop_lock);
                next = d->next;
                finished = d->finished;
                unlock(&vulkui_desktop_lock);
                if (finished) {
                        close_window(d);
                        /* In macOS GLFW takes all of the events to close it, and
                         * so what the others asked for has to be looked at
                         * again: nothing else would wake this thread. */
                        lock(&vulkui_desktop_lock);
                        next = windows;
                        unlock(&vulkui_desktop_lock);
                        continue;
                }
                do_job(d);
                do_wishes(d);
        }
        lock(&vulkui_desktop_lock);
        d = windows;
        unlock(&vulkui_desktop_lock);
        return d != NULL;
}

/* ---- for the threads of the windows ---- */

void vulkui_desktop_ask(VulkUIDesktop *d, VulkUIJob job)
{
        lock(&vulkui_desktop_lock);
        d->job = job;
        vulkui_desktop_tell_main();
        while (d->job != JOB_NOTHING)
                condition_wait(&d->changed, &vulkui_desktop_lock, -1);
        unlock(&vulkui_desktop_lock);
}

static int main_result; /* of the first vulkui_main() */

VULKUI_THREAD(run, arg)
{
        VulkUIDesktop *d = arg;
        int result = vulkui_desktop_run(d);

        lock(&vulkui_desktop_lock);
        if (!d->config.run && main_result == 0)
                main_result = result;
        d->finished = true;
        vulkui_desktop_tell_main();
        unlock(&vulkui_desktop_lock);
        return 0;
}

/* these two, with the lock */

static VulkUIDesktop *find(VulkUIID id, bool is_main)
{
        VulkUIDesktop *d = windows;

        while (d && (d->id != id || !d->config.run != is_main || d->closing ||
                     d->finished))
                d = d->next;
        return d;
}

static bool start(VulkUIID id, const VulkUIWindow *config)
{
        VulkUIDesktop *d = calloc(1, sizeof *d);

        if (!d)
                return false;
        d->id = id;
        d->config = *config;
        condition_open(&d->changed);
        if (!thread_start(&d->thread, run, d)) {
                condition_close(&d->changed);
                free(d);
                return false;
        }
        d->next = windows;
        windows = d;
        return true;
}

/* ---- for the program, on any thread ---- */

void vulkui_quit(VulkUIApp *app)
{
        VulkUIDesktop *d = (VulkUIDesktop *)app;

        lock(&vulkui_desktop_lock);
        d->closing = true;
        condition_tell(&d->changed);
        unlock(&vulkui_desktop_lock);
        app->quit = true;
}

void vulkui_wake(VulkUIApp *app)
{
        VulkUIDesktop *d = (VulkUIDesktop *)app;

        lock(&vulkui_desktop_lock);
        d->woken = true;
        condition_tell(&d->changed);
        unlock(&vulkui_desktop_lock);
}

void vulkui_wake_all(VulkUIApp *app)
{
        VulkUIDesktop *d;

        (void)app;
        lock(&vulkui_desktop_lock);
        for (d = windows; d; d = d->next) {
                d->woken = true;
                condition_tell(&d->changed);
        }
        unlock(&vulkui_desktop_lock);
}

bool vulkui_window_allowed(VulkUIApp *app)
{
        (void)app;
        return true;
}

void vulkui_window_ask(VulkUIApp *app)
{
        (void)app;
}

bool vulkui_window_open(VulkUIApp *app, VulkUIID id, const VulkUIWindow *config)
{
        bool ok;

        (void)app;
        if (!config || !config->run)
                return false;
        lock(&vulkui_desktop_lock);
        ok = find(id, false) != NULL || (has_glfw && start(id, config));
        unlock(&vulkui_desktop_lock);
        return ok;
}

bool vulkui_window_is_open(VulkUIApp *app, VulkUIID id)
{
        bool open;

        (void)app;
        lock(&vulkui_desktop_lock);
        open = find(id, false) != NULL;
        unlock(&vulkui_desktop_lock);
        return open;
}

void vulkui_window_close(VulkUIApp *app, VulkUIID id)
{
        VulkUIDesktop *d;

        (void)app;
        lock(&vulkui_desktop_lock);
        d = find(id, false);
        if (d) {
                d->closing = true;
                condition_tell(&d->changed);
        }
        unlock(&vulkui_desktop_lock);
}

void vulkui_window_handle(VulkUIApp *app, VulkUIRect r)
{
        lock(&vulkui_desktop_lock);
        ((VulkUIDesktop *)app)->handle = r;
        unlock(&vulkui_desktop_lock);
}

bool vulkui_window_blur(VulkUIApp *app, float radius, float corner)
{
        VulkUIDesktop *d = (VulkUIDesktop *)app;
        bool dark = vulkui_app_is_dark(app), on;

        if (!vulkui_is_transparent(app->ui))
                radius = 0; /* nobody would see it */
        lock(&vulkui_desktop_lock);
        on = d->blurred && radius > 0;
        if (d->want_radius != radius || d->want_corner != corner ||
            d->want_dark != dark) {
                d->want_radius = radius;
                d->want_corner = corner;
                d->want_dark = dark;
                vulkui_desktop_tell_main();
        }
        unlock(&vulkui_desktop_lock);
        return on;
}

void vulkui_window_move(VulkUIApp *app, float x, float y)
{
        VulkUIDesktop *d = (VulkUIDesktop *)app;

        lock(&vulkui_desktop_lock);
        d->want_move = true;
        d->want_x = x;
        d->want_y = y;
        vulkui_desktop_tell_main();
        unlock(&vulkui_desktop_lock);
}

void vulkui_window_resize(VulkUIApp *app, float width, float height)
{
        VulkUIDesktop *d = (VulkUIDesktop *)app;

        lock(&vulkui_desktop_lock);
        d->want_size = true;
        d->want_width = width;
        d->want_height = height;
        vulkui_desktop_tell_main();
        unlock(&vulkui_desktop_lock);
}

void vulkui_set_fullscreen(VulkUIApp *app, bool on)
{
        VulkUIDesktop *d = (VulkUIDesktop *)app;

        lock(&vulkui_desktop_lock);
        if (d->want_full != on) {
                d->want_full = on;
                vulkui_desktop_tell_main();
        }
        unlock(&vulkui_desktop_lock);
}

bool vulkui_is_fullscreen(VulkUIApp *app)
{
        bool on;

        lock(&vulkui_desktop_lock);
        on = ((VulkUIDesktop *)app)->want_full;
        unlock(&vulkui_desktop_lock);
        return on;
}

static void want(char **wish, const char *text)
{
        char *copy = copy_of(text);

        if (!copy)
                return;
        lock(&vulkui_desktop_lock);
        free(*wish);
        *wish = copy;
        vulkui_desktop_tell_main();
        unlock(&vulkui_desktop_lock);
}

void vulkui_copy(VulkUIApp *app, const char *text)
{
        want(&((VulkUIDesktop *)app)->want_copy, text);
}

void vulkui_set_title(VulkUIApp *app, const char *title)
{
        want(&((VulkUIDesktop *)app)->want_title, title);
}

const char *const *vulkui_arguments(VulkUIApp *app, int *count)
{
        (void)app;
        *count = argument_count;
        return arguments;
}

void vulkui_show_main(VulkUIApp *app)
{
        VulkUIDesktop *d;

        (void)app;
        lock(&vulkui_desktop_lock);
        d = find(0, true);
        if (d) {
                d->want_focus = true;
                vulkui_desktop_tell_main();
        } else { /* it was closed */
                start(0, &(VulkUIWindow){ .run = NULL });
        }
        unlock(&vulkui_desktop_lock);
}

/* ---- */

static int run_all(int argc, const char *const *argv)
{
        arguments = argv + (argc > 0);
        argument_count = argc > 0 ? argc - 1 : 0;
        condition_open(&asked);
        has_glfw = glfwInit();
        if (!has_glfw)
                glfwGetError(&why_not);
        lock(&vulkui_desktop_lock);
        if (!start(0, &(VulkUIWindow){ .run = NULL }))
                main_result = 1;
        unlock(&vulkui_desktop_lock);
        while (serve())
                wait_for_events();
        glfwTerminate();
        return main_result;
}

#ifndef _WIN32
int main(int argc, char **argv)
{
        return run_all(argc, (const char *const *)argv);
}
#else
/* after windows.h, that threads.h includes */
#include <shellapi.h>

#define MAX_ARGUMENTS 64

/* main() gets them in the encoding of the system, that is not UTF-8 */
int main(void)
{
        static char *argv[MAX_ARGUMENTS];
        int argc = 0, i, size;
        LPWSTR *wide = CommandLineToArgvW(GetCommandLineW(), &argc);

        argc = !wide ? 0 : argc < MAX_ARGUMENTS ? argc : MAX_ARGUMENTS;
        for (i = 0; i < argc; ++i) {
                size = WideCharToMultiByte(CP_UTF8, 0, wide[i], -1, NULL, 0,
                                           NULL, NULL);
                argv[i] = calloc((size_t)size + 1, 1);
                if (!argv[i])
                        return 1;
                WideCharToMultiByte(CP_UTF8, 0, wide[i], -1, argv[i], size,
                                    NULL, NULL);
        }
        return run_all(argc, (const char *const *)argv);
}

/* for programs without a console: WIN32 in add_executable() */
int WINAPI WinMain(HINSTANCE instance, HINSTANCE previous, LPSTR command,
                   int show)
{
        (void)instance;
        (void)previous;
        (void)command;
        (void)show;
        return main();
}
#endif
