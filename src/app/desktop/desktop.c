/* SPDX-License-Identifier: GPL-3.0-only */
/* Windows, Linux and macOS, through GLFW. */
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../app_internal.h"

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#define WIDTH 420
#define HEIGHT 800
#define WHEEL_STEP 60 /* dp */

typedef struct VulkUIDesktop {
        VulkUIApp app; /* has to be the first */
        GLFWwindow *window;
        float density;
        bool down;
        unsigned mods; /* VulkUIMods */
        GLFWcursor *pointers[VULKUI_POINTER_SIDES + 1];
        VulkUIPointer pointer;
        const char *const *arguments;
        int argument_count;
} VulkUIDesktop;

void vulkui_os_log(VulkUIApp *app, const char *text)
{
        fprintf(stderr, "%s: %s\n",
                app->config.title ? app->config.title : "VulkUI", text);
}

void *vulkui_native_handle(VulkUIApp *app)
{
        return ((VulkUIDesktop *)app)->window;
}

/* ---- what the window tells ---- */

static VulkUIDesktop *desktop(GLFWwindow *w)
{
        return glfwGetWindowUserPointer(w);
}

/* the mouse uses the units of the window, which may not be pixels */
static VulkUITouch pointer(GLFWwindow *w, double x, double y)
{
        VulkUITouch t = { 0 };
        int ww, wh, fw, fh;

        glfwGetWindowSize(w, &ww, &wh);
        glfwGetFramebufferSize(w, &fw, &fh);
        t.x = ww > 0 ? (float)(x * fw / ww) : 0;
        t.y = wh > 0 ? (float)(y * fh / wh) : 0;
        t.hover = !desktop(w)->down;
        t.mouse = true;
        t.mods = desktop(w)->mods;
        return t;
}

static void on_move(GLFWwindow *w, double x, double y)
{
        VulkUITouch t = pointer(w, x, y);

        t.down = desktop(w)->down;
        vulkui_app_touch(&desktop(w)->app, &t);
}

/* outside of the window it is over nothing */
static void on_enter(GLFWwindow *w, int entered)
{
        if (!entered && !desktop(w)->down)
                vulkui_app_touch(&desktop(w)->app,
                                 &(VulkUITouch){ .x = -1, .y = -1 });
}

/* the ones of Windows and Linux, whatever the system is */
static unsigned mods_of(int glfw)
{
#ifdef __APPLE__
        const int ctrl = GLFW_MOD_SUPER;
#else
        const int ctrl = GLFW_MOD_CONTROL;
#endif

        return (glfw & GLFW_MOD_SHIFT ? VULKUI_SHIFT : 0u) |
               (glfw & ctrl ? VULKUI_CTRL : 0u) |
               (glfw & GLFW_MOD_ALT ? VULKUI_ALT : 0u);
}

static void on_button(GLFWwindow *w, int button, int action, int mods)
{
        VulkUIDesktop *d = desktop(w);
        VulkUITouch t;
        double x, y;

        d->mods = mods_of(mods);
        glfwGetCursorPos(w, &x, &y);
        if (button == GLFW_MOUSE_BUTTON_RIGHT && action == GLFW_PRESS &&
            !d->down) {
                t = pointer(w, x, y);
                t.right = true;
                vulkui_app_touch(&d->app, &t);
        }
        if (button != GLFW_MOUSE_BUTTON_LEFT)
                return;
        d->down = action == GLFW_PRESS;
        t = pointer(w, x, y);
        t.down = t.pressed = d->down;
        t.released = !t.pressed;
        vulkui_app_touch(&d->app, &t);
}

static void on_wheel(GLFWwindow *w, double dx, double dy)
{
        VulkUIDesktop *d = desktop(w);
        float step = WHEEL_STEP * d->density;
        VulkUITouch t;
        double x, y;

        if (d->down)
                return;
        glfwGetCursorPos(w, &x, &y);
        t = pointer(w, x, y);
        if (d->mods & VULKUI_CTRL) {
                t.zoom = powf(1.1f, (float)dy);
        } else if ((d->mods & VULKUI_SHIFT) && dx == 0) {
                t.scroll_x = (float)-dy * step;
        } else {
                t.scroll = (float)-dy * step;
                t.scroll_x = (float)-dx * step;
        }
        vulkui_app_touch(&d->app, &t);
}

static void on_char(GLFWwindow *w, unsigned c)
{
        char s[5] = { 0 };

        if (c < 0x80) {
                s[0] = (char)c;
        } else if (c < 0x800) {
                s[0] = (char)(0xC0 | c >> 6);
                s[1] = (char)(0x80 | (c & 0x3F));
        } else if (c < 0x10000) {
                s[0] = (char)(0xE0 | c >> 12);
                s[1] = (char)(0x80 | (c >> 6 & 0x3F));
                s[2] = (char)(0x80 | (c & 0x3F));
        } else {
                s[0] = (char)(0xF0 | c >> 18);
                s[1] = (char)(0x80 | (c >> 12 & 0x3F));
                s[2] = (char)(0x80 | (c >> 6 & 0x3F));
                s[3] = (char)(0x80 | (c & 0x3F));
        }
        if (desktop(w)->app.edited != 0)
                vulkui_app_text(&desktop(w)->app, EVENT_INSERT, s);
}

/* -1: it is not one that programs use */
static int special_key(int glfw)
{
        static const struct {
                int glfw, key;
        } keys[] = { { GLFW_KEY_BACKSPACE, VULKUI_KEY_BACKSPACE },
                     { GLFW_KEY_DELETE, VULKUI_KEY_DELETE },
                     { GLFW_KEY_LEFT, VULKUI_KEY_LEFT },
                     { GLFW_KEY_RIGHT, VULKUI_KEY_RIGHT },
                     { GLFW_KEY_UP, VULKUI_KEY_UP },
                     { GLFW_KEY_DOWN, VULKUI_KEY_DOWN },
                     { GLFW_KEY_HOME, VULKUI_KEY_HOME },
                     { GLFW_KEY_END, VULKUI_KEY_END },
                     { GLFW_KEY_ENTER, VULKUI_KEY_ENTER },
                     { GLFW_KEY_KP_ENTER, VULKUI_KEY_ENTER },
                     { GLFW_KEY_TAB, VULKUI_KEY_TAB },
                     { GLFW_KEY_ESCAPE, VULKUI_KEY_ESCAPE },
                     { GLFW_KEY_PAGE_UP, VULKUI_KEY_PAGE_UP },
                     { GLFW_KEY_PAGE_DOWN, VULKUI_KEY_PAGE_DOWN } };
        size_t i;

        if (glfw >= GLFW_KEY_F1 && glfw <= GLFW_KEY_F12)
                return VULKUI_KEY_F1 + glfw - GLFW_KEY_F1;
        for (i = 0; i < sizeof keys / sizeof *keys; ++i)
                if (keys[i].glfw == glfw)
                        return keys[i].key;
        return -1;
}

/* the character that is written on the key, or -1 */
static int letter_key(int glfw, int scancode)
{
        const char *name;

        if (glfw == GLFW_KEY_SPACE)
                return ' ';
        name = glfwGetKeyName(glfw, scancode);
        if (name && name[0] > ' ' && name[0] < 127 && !name[1])
                return toupper((unsigned char)name[0]);
        /* in a keyboard with other letters, the one that is usually there */
        return glfw > GLFW_KEY_SPACE && glfw <= GLFW_KEY_GRAVE_ACCENT ? glfw :
                                                                        -1;
}

/* The mods of an event are the ones of before it, in some systems. */
static unsigned mods_after(int key, int action, int mods)
{
        int own = 0;

        switch (key) {
        case GLFW_KEY_LEFT_SHIFT:
        case GLFW_KEY_RIGHT_SHIFT:
                own = GLFW_MOD_SHIFT;
                break;
        case GLFW_KEY_LEFT_CONTROL:
        case GLFW_KEY_RIGHT_CONTROL:
                own = GLFW_MOD_CONTROL;
                break;
        case GLFW_KEY_LEFT_ALT:
        case GLFW_KEY_RIGHT_ALT:
                own = GLFW_MOD_ALT;
                break;
        case GLFW_KEY_LEFT_SUPER:
        case GLFW_KEY_RIGHT_SUPER:
                own = GLFW_MOD_SUPER;
                break;
        }
        return mods_of(action == GLFW_RELEASE ? mods & ~own : mods | own);
}

static void on_key(GLFWwindow *w, int key, int scancode, int action, int mods)
{
        VulkUIDesktop *d = desktop(w);
        VulkUIApp *app = &d->app;
        int special = special_key(key), letter;

        d->mods = mods_after(key, action, mods);
        if (action == GLFW_RELEASE)
                return;
        if (special == VULKUI_KEY_ESCAPE && !app->own_text) {
                /* first the field, as the back button of a phone does */
                if (action == GLFW_PRESS)
                        vulkui_app_event(app, app->edited ?
                                                      EVENT_KEYBOARD_CLOSED :
                                                      EVENT_BACK);
                return;
        }
        if (special >= 0) {
                vulkui_app_key(app, special, d->mods);
                return;
        }
        /* With both it is a third sign of the key, in many keyboards. Without
         * any of them it is typed: on_char(). */
        if (!(d->mods & VULKUI_CTRL) == !(d->mods & VULKUI_ALT))
                return;
        letter = letter_key(key, scancode);
        if (letter >= 0)
                vulkui_app_key(app, letter, d->mods);
}

static void on_drop(GLFWwindow *w, int n, const char **paths)
{
        int i;

        for (i = 0; i < n; ++i)
                vulkui_app_text(&desktop(w)->app, EVENT_DROP, paths[i]);
}

static void on_resize(GLFWwindow *w, int width, int height)
{
        VulkUIDesktop *d = desktop(w);

        if (d->app.ui && width > 0 && height > 0)
                vulkui_surface_changed(d->app.ui, (uint32_t)width,
                                       (uint32_t)height);
        d->app.dirty = true;
}

/* went to another monitor */
static void on_scale(GLFWwindow *w, float x, float y)
{
        VulkUIDesktop *d = desktop(w);

        (void)y;
        d->density = x;
        if (!d->app.ui)
                return;
        vulkui_detach(d->app.ui);
        vulkui_set_density(d->app.ui, x);
}

static void on_minimize(GLFWwindow *w, int minimized)
{
        if (minimized)
                vulkui_app_event(&desktop(w)->app, EVENT_LEAVE);
}

/* ---- for app.c ---- */

bool vulkui_os_open(VulkUIApp *app, float *density, bool *still)
{
        VulkUIDesktop *d = (VulkUIDesktop *)app;
        const VulkUIAppConfig *c = &app->config;
        const char *why = NULL;
        float y;

        (void)still;
        if (glfwInit()) {
                glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
                glfwWindowHint(GLFW_SCALE_TO_MONITOR, GLFW_TRUE);
                d->window = glfwCreateWindow(c->width > 0 ? c->width : WIDTH,
                                             c->height > 0 ? c->height : HEIGHT,
                                             c->title, NULL, NULL);
        }
        if (!d->window) {
                glfwGetError(&why);
                vulkui_os_log(app, why ? why : "Could not open a window");
                return false;
        }
        glfwSetWindowUserPointer(d->window, d);
        glfwSetCursorPosCallback(d->window, on_move);
        glfwSetCursorEnterCallback(d->window, on_enter);
        glfwSetMouseButtonCallback(d->window, on_button);
        glfwSetScrollCallback(d->window, on_wheel);
        glfwSetCharCallback(d->window, on_char);
        glfwSetKeyCallback(d->window, on_key);
        glfwSetFramebufferSizeCallback(d->window, on_resize);
        glfwSetWindowContentScaleCallback(d->window, on_scale);
        glfwSetWindowIconifyCallback(d->window, on_minimize);
        glfwSetDropCallback(d->window, on_drop);
        glfwGetWindowContentScale(d->window, &d->density, &y);
        *density = d->density;
        return true;
}

static VkResult create_surface(VkInstance instance,
                               PFN_vkGetInstanceProcAddr get_proc, void *window,
                               VkSurfaceKHR *surface)
{
        (void)get_proc;
        return glfwCreateWindowSurface(instance, window, NULL, surface);
}

bool vulkui_os_surface(VulkUIApp *app, VulkUISurface *surface)
{
        VulkUIDesktop *d = (VulkUIDesktop *)app;
        uint32_t n = 0, i;
        const char **extensions = glfwGetRequiredInstanceExtensions(&n);
        int width, height;

        glfwGetFramebufferSize(d->window, &width, &height);
        /* there are two: VK_KHR_surface and the one of the system */
        for (i = 0; i < n; ++i)
                if (strcmp(extensions[i], VK_KHR_SURFACE_EXTENSION_NAME) != 0)
                        surface->extension = extensions[i];
        if (!surface->extension) {
                vulkui_os_log(app, "This computer has no Vulkan");
                app->quit = true;
                return false;
        }
        surface->create = create_surface;
        surface->arg = d->window;
        surface->width = (uint32_t)width;
        surface->height = (uint32_t)height;
        surface->loader = (PFN_vkGetInstanceProcAddr)glfwGetInstanceProcAddress(
                NULL, "vkGetInstanceProcAddr");
        return width > 0 && height > 0;
}

bool vulkui_os_is_visible(VulkUIApp *app)
{
        VulkUIDesktop *d = (VulkUIDesktop *)app;
        int width, height;

        glfwGetFramebufferSize(d->window, &width, &height);
        return vulkui_is_attached(app->ui) && width > 0 && height > 0 &&
               !glfwGetWindowAttrib(d->window, GLFW_ICONIFIED);
}

static void update_pointer(VulkUIDesktop *d)
{
        static const int shapes[] = {
                [VULKUI_POINTER_ARROW] = GLFW_ARROW_CURSOR,
                [VULKUI_POINTER_TEXT] = GLFW_IBEAM_CURSOR,
                [VULKUI_POINTER_HAND] = GLFW_HAND_CURSOR,
                [VULKUI_POINTER_SIDES] = GLFW_HRESIZE_CURSOR
        };
        VulkUIPointer p = vulkui_pointer(d->app.ui);

        if (p == d->pointer)
                return;
        if (!d->pointers[p])
                d->pointers[p] = glfwCreateStandardCursor(shapes[p]);
        glfwSetCursor(d->window, d->pointers[p]);
        d->pointer = p;
}

void vulkui_os_poll(VulkUIApp *app, float wait)
{
        VulkUIDesktop *d = (VulkUIDesktop *)app;

        update_pointer(d);
        if (!vulkui_is_attached(app->ui) && !app->quit)
                vulkui_app_attach(app);
        if (wait != 0 && !app->dirty) {
                if (wait < 0)
                        glfwWaitEvents();
                else
                        glfwWaitEventsTimeout(wait);
                app->dirty = true; /* maybe it was vulkui_wake() */
        } else if (wait != 0 && !vulkui_os_is_visible(app)) {
                glfwWaitEvents();
        } else {
                glfwPollEvents();
        }
        if (glfwWindowShouldClose(d->window))
                app->quit = true;
}

void vulkui_os_frame(VulkUIApp *app, VulkUIFrame *f)
{
        (void)app;
        f->time = glfwGetTime();
}

/* there is a real one */
void vulkui_os_keyboard(VulkUIApp *app, const VulkUIEditing *e)
{
        (void)app;
        (void)e;
}

char *vulkui_os_paste(void *app)
{
        const char *text =
                glfwGetClipboardString(((VulkUIDesktop *)app)->window);
        char *copy = text ? malloc(strlen(text) + 1) : NULL;

        if (copy)
                strcpy(copy, text);
        return copy;
}

void vulkui_os_copy(void *app, const char *text)
{
        glfwSetClipboardString(((VulkUIDesktop *)app)->window, text);
}

/* Esc does not close a window */
void vulkui_os_back(VulkUIApp *app)
{
        (void)app;
}

void vulkui_quit(VulkUIApp *app)
{
        app->quit = true;
}

void vulkui_wake(VulkUIApp *app)
{
        (void)app;
        glfwPostEmptyEvent();
}

void vulkui_set_title(VulkUIApp *app, const char *title)
{
        glfwSetWindowTitle(((VulkUIDesktop *)app)->window, title);
}

const char *const *vulkui_arguments(VulkUIApp *app, int *count)
{
        VulkUIDesktop *d = (VulkUIDesktop *)app;

        *count = d->argument_count;
        return d->arguments;
}

/* ---- */

static int run(int argc, const char *const *argv)
{
        static VulkUIDesktop d;
        int result;

        d.arguments = argv + (argc > 0);
        d.argument_count = argc > 0 ? argc - 1 : 0;
        result = vulkui_main(&d.app);
        vulkui_app_close(&d.app);
        if (d.window)
                glfwDestroyWindow(d.window);
        glfwTerminate();
        return result;
}

#ifndef _WIN32
int main(int argc, char **argv)
{
        return run(argc, (const char *const *)argv);
}
#else
#include <windows.h>
/* after windows.h */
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
        return run(argc, (const char *const *)argv);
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
