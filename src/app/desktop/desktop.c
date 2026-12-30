/* SPDX-License-Identifier: GPL-3.0-only */
/* Windows, Linux and macOS, through GLFW. */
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

static void on_button(GLFWwindow *w, int button, int action, int mods)
{
        VulkUIDesktop *d = desktop(w);
        VulkUITouch t;
        double x, y;

        (void)mods;
        if (button != GLFW_MOUSE_BUTTON_LEFT)
                return;
        glfwGetCursorPos(w, &x, &y);
        d->down = action == GLFW_PRESS;
        t = pointer(w, x, y);
        t.down = t.pressed = d->down;
        t.released = !t.pressed;
        vulkui_app_touch(&d->app, &t);
}

static void on_wheel(GLFWwindow *w, double dx, double dy)
{
        VulkUIDesktop *d = desktop(w);
        VulkUITouch t;
        double x, y;

        if (d->down)
                return;
        glfwGetCursorPos(w, &x, &y);
        t = pointer(w, x, y);
        t.scroll = (float)-dy * WHEEL_STEP * d->density;
        t.scroll_x = (float)-dx * WHEEL_STEP * d->density;
        vulkui_app_touch(&d->app, &t);
}

static void insert(VulkUIDesktop *d, const char *text)
{
        VulkUIEvent e = { .kind = EVENT_INSERT };

        if (!text || d->app.edited == 0)
                return;
        e.text = malloc(strlen(text) + 1);
        if (!e.text)
                return;
        strcpy(e.text, text);
        vulkui_app_push(&d->app, &e);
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
        insert(desktop(w), s);
}

static void on_key(GLFWwindow *w, int key, int scancode, int action, int mods)
{
        static const struct {
                int glfw;
                VulkUIKey key;
        } keys[] = { { GLFW_KEY_BACKSPACE, VULKUI_KEY_BACKSPACE },
                     { GLFW_KEY_DELETE, VULKUI_KEY_DELETE },
                     { GLFW_KEY_LEFT, VULKUI_KEY_LEFT },
                     { GLFW_KEY_RIGHT, VULKUI_KEY_RIGHT },
                     { GLFW_KEY_UP, VULKUI_KEY_UP },
                     { GLFW_KEY_DOWN, VULKUI_KEY_DOWN },
                     { GLFW_KEY_HOME, VULKUI_KEY_HOME },
                     { GLFW_KEY_END, VULKUI_KEY_END },
                     { GLFW_KEY_ENTER, VULKUI_KEY_ENTER },
                     { GLFW_KEY_KP_ENTER, VULKUI_KEY_ENTER } };
        VulkUIDesktop *d = desktop(w);
        size_t i;

        (void)scancode;
        if (action == GLFW_RELEASE)
                return;
        if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS)
                /* first the field, as the back button of a phone does */
                vulkui_app_event(&d->app, d->app.edited ?
                                                  EVENT_KEYBOARD_CLOSED :
                                                  EVENT_BACK);
        if (key == GLFW_KEY_V && (mods & (GLFW_MOD_CONTROL | GLFW_MOD_SUPER)))
                insert(d, glfwGetClipboardString(w));
        if (d->app.edited == 0)
                return;
        for (i = 0; i < sizeof keys / sizeof *keys; ++i)
                if (keys[i].glfw == key)
                        vulkui_app_push(&d->app,
                                        &(VulkUIEvent){ .kind = EVENT_KEY,
                                                        .key = keys[i].key });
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

void vulkui_os_poll(VulkUIApp *app, float wait)
{
        VulkUIDesktop *d = (VulkUIDesktop *)app;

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

/* ---- windows that float: only in Android ---- */

void vulkui_wake_all(VulkUIApp *app)
{
        vulkui_wake(app);
}

bool vulkui_float_allowed(VulkUIApp *app)
{
        (void)app;
        return false;
}

void vulkui_float_ask(VulkUIApp *app)
{
        (void)app;
}

bool vulkui_float_open(VulkUIApp *app, VulkUIID id, const VulkUIFloat *config)
{
        (void)app;
        (void)id;
        (void)config;
        return false;
}

bool vulkui_float_is_open(VulkUIApp *app, VulkUIID id)
{
        (void)app;
        (void)id;
        return false;
}

void vulkui_float_close(VulkUIApp *app, VulkUIID id)
{
        (void)app;
        (void)id;
}

void vulkui_float_handle(VulkUIApp *app, VulkUIRect r)
{
        (void)app;
        (void)r;
}

void vulkui_float_move(VulkUIApp *app, float x, float y)
{
        (void)app;
        (void)x;
        (void)y;
}

void vulkui_float_resize(VulkUIApp *app, float width, float height)
{
        (void)app;
        (void)width;
        (void)height;
}

void vulkui_show_screen(VulkUIApp *app)
{
        glfwFocusWindow(((VulkUIDesktop *)app)->window);
}

/* ---- */

int main(void)
{
        static VulkUIDesktop d;
        int result = vulkui_main(&d.app);

        vulkui_app_close(&d.app);
        if (d.window)
                glfwDestroyWindow(d.window);
        glfwTerminate();
        return result;
}

#ifdef _WIN32
#include <windows.h>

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
