/* SPDX-License-Identifier: GPL-3.0-only */
/* Windows, Linux and macOS, through GLFW: the main thread, that opens the
 * windows and hears about them, and the functions to ask for one. */
#include <math.h>
#include <stdlib.h>
#include <string.h>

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
static const char *why_not;
#ifdef LOOK_AGAIN
static double last_frame;
static bool looking;
#endif

/* ---- the main thread ---- */

static void tell_main(void)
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
                tell_main();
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
                d->window = glfwCreateWindow(
                        width > 0 ? (int)lroundf(width) : WIDTH,
                        height > 0 ? (int)lroundf(height) : HEIGHT, c->title,
                        NULL, NULL);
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
        else
                return;
        lock(&vulkui_desktop_lock);
        d->job = JOB_NOTHING;
        condition_tell(&d->changed);
        unlock(&vulkui_desktop_lock);
}

static void do_wishes(VulkUIDesktop *d)
{
        bool move, size, focus;
        float x, y, width, height;
        char *copy;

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
        copy = d->want_copy;
        d->want_copy = NULL;
        d->want_move = d->want_size = d->want_focus = false;
        unlock(&vulkui_desktop_lock);
        if (copy)
                glfwSetClipboardString(d->window, copy);
        free(copy);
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
        tell_main();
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
        tell_main();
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

void vulkui_window_move(VulkUIApp *app, float x, float y)
{
        VulkUIDesktop *d = (VulkUIDesktop *)app;

        lock(&vulkui_desktop_lock);
        d->want_move = true;
        d->want_x = x;
        d->want_y = y;
        tell_main();
        unlock(&vulkui_desktop_lock);
}

void vulkui_window_resize(VulkUIApp *app, float width, float height)
{
        VulkUIDesktop *d = (VulkUIDesktop *)app;

        lock(&vulkui_desktop_lock);
        d->want_size = true;
        d->want_width = width;
        d->want_height = height;
        tell_main();
        unlock(&vulkui_desktop_lock);
}

void vulkui_copy(VulkUIApp *app, const char *text)
{
        VulkUIDesktop *d = (VulkUIDesktop *)app;
        size_t size = strlen(text) + 1;
        char *copy = malloc(size);

        if (!copy)
                return;
        memcpy(copy, text, size);
        lock(&vulkui_desktop_lock);
        free(d->want_copy);
        d->want_copy = copy;
        tell_main();
        unlock(&vulkui_desktop_lock);
}

void vulkui_show_main(VulkUIApp *app)
{
        VulkUIDesktop *d;

        (void)app;
        lock(&vulkui_desktop_lock);
        d = find(0, true);
        if (d) {
                d->want_focus = true;
                tell_main();
        } else { /* it was closed */
                start(0, &(VulkUIWindow){ .run = NULL });
        }
        unlock(&vulkui_desktop_lock);
}

/* ---- */

int main(void)
{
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

#ifdef _WIN32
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
