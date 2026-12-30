/* SPDX-License-Identifier: GPL-3.0-only */
/* What GLFW tells about a window. All of this runs on the main thread. */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "desktop.h"

#define WHEEL_STEP 60 /* dp */
#define DRAG_SLOP 4 /* that a mouse moves without meaning it */

static VulkUIDesktop *desktop(GLFWwindow *w)
{
        return glfwGetWindowUserPointer(w);
}

/* takes the ownership of the text */
static void push(VulkUIDesktop *d, const VulkUIEvent *e)
{
        lock(&vulkui_desktop_lock);
        if (d->event_count > 0 &&
            vulkui_app_replaces(e, &d->events[d->event_count - 1])) {
                d->events[d->event_count - 1] = *e;
        } else {
                if (d->event_count == d->event_cap) {
                        size_t cap = d->event_cap ? d->event_cap * 2 : 32;
                        VulkUIEvent *more =
                                realloc(d->events, cap * sizeof *more);

                        if (!more) {
                                unlock(&vulkui_desktop_lock);
                                free(e->text);
                                return;
                        }
                        d->events = more;
                        d->event_cap = cap;
                }
                d->events[d->event_count++] = *e;
        }
        condition_tell(&d->changed);
        unlock(&vulkui_desktop_lock);
}

static void push_touch(VulkUIDesktop *d, const VulkUITouch *t)
{
        push(d, &(VulkUIEvent){ .kind = EVENT_TOUCH, .touch = *t });
}

static bool is_typing(VulkUIDesktop *d)
{
        bool typing;

        lock(&vulkui_desktop_lock);
        typing = d->typing;
        unlock(&vulkui_desktop_lock);
        return typing;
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

/* returns true if the mouse is moving the window, not touching the program */
static bool drag(VulkUIDesktop *d)
{
        double x, y;
        int left, top;

        if (!d->may_drag)
                return false;
        /* where it is now: the window may have moved after the event */
        glfwGetCursorPos(d->window, &x, &y);
        if (!d->dragging) {
                if (hypot(x - d->start_x, y - d->start_y) <= DRAG_SLOP)
                        return false;
                d->dragging = true;
                push_touch(d, &(VulkUITouch){ .cancelled = true });
        }
        glfwGetWindowPos(d->window, &left, &top);
        glfwSetWindowPos(d->window, left + (int)lround(x - d->start_x),
                         top + (int)lround(y - d->start_y));
        return true;
}

static void on_move(GLFWwindow *w, double x, double y)
{
        VulkUITouch t = pointer(w, x, y);

        if (drag(desktop(w)))
                return;
        t.down = desktop(w)->down;
        push_touch(desktop(w), &t);
}

/* outside of the window it is over nothing */
static void on_enter(GLFWwindow *w, int entered)
{
        if (!entered && !desktop(w)->down)
                push_touch(desktop(w), &(VulkUITouch){ .x = -1, .y = -1 });
}

static void on_button(GLFWwindow *w, int button, int action, int mods)
{
        VulkUIDesktop *d = desktop(w);
        VulkUITouch t;
        VulkUIRect r;
        double x, y;

        (void)mods;
        if (button != GLFW_MOUSE_BUTTON_LEFT)
                return;
        glfwGetCursorPos(w, &x, &y);
        d->down = action == GLFW_PRESS;
        t = pointer(w, x, y);
        t.down = t.pressed = d->down;
        t.released = !t.pressed;
        if (d->down) {
                lock(&vulkui_desktop_lock);
                r = d->handle;
                unlock(&vulkui_desktop_lock);
                d->may_drag = t.x >= r.x && t.x < r.x + r.w && t.y >= r.y &&
                              t.y < r.y + r.h;
                d->start_x = x;
                d->start_y = y;
        }
        if (!d->dragging)
                push_touch(d, &t);
        if (!d->down)
                d->may_drag = d->dragging = false;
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
        push_touch(d, &t);
}

static void insert(VulkUIDesktop *d, const char *text)
{
        VulkUIEvent e = { .kind = EVENT_INSERT };

        if (!text || !is_typing(d))
                return;
        e.text = malloc(strlen(text) + 1);
        if (!e.text)
                return;
        strcpy(e.text, text);
        push(d, &e);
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
                push(d, &(VulkUIEvent){ .kind = is_typing(d) ?
                                                        EVENT_KEYBOARD_CLOSED :
                                                        EVENT_BACK });
        if (key == GLFW_KEY_V && (mods & (GLFW_MOD_CONTROL | GLFW_MOD_SUPER)))
                insert(d, glfwGetClipboardString(w));
        if (!is_typing(d))
                return;
        for (i = 0; i < sizeof keys / sizeof *keys; ++i)
                if (keys[i].glfw == key)
                        push(d, &(VulkUIEvent){ .kind = EVENT_KEY,
                                                .key = keys[i].key });
}

static void on_resize(GLFWwindow *w, int width, int height)
{
        VulkUIDesktop *d = desktop(w);

        lock(&vulkui_desktop_lock);
        d->width = width;
        d->height = height;
        d->resized = true;
        condition_tell(&d->changed);
        unlock(&vulkui_desktop_lock);
}

/* went to another monitor */
static void on_scale(GLFWwindow *w, float x, float y)
{
        VulkUIDesktop *d = desktop(w);

        (void)y;
        lock(&vulkui_desktop_lock);
        d->density = x;
        d->scaled = true;
        condition_tell(&d->changed);
        unlock(&vulkui_desktop_lock);
}

static void on_minimize(GLFWwindow *w, int minimized)
{
        VulkUIDesktop *d = desktop(w);

        lock(&vulkui_desktop_lock);
        d->minimized = minimized;
        d->woken = true;
        condition_tell(&d->changed);
        unlock(&vulkui_desktop_lock);
        if (minimized)
                push(d, &(VulkUIEvent){ .kind = EVENT_LEAVE });
}

static void on_refresh(GLFWwindow *w)
{
        VulkUIDesktop *d = desktop(w);

        lock(&vulkui_desktop_lock);
        d->woken = true;
        condition_tell(&d->changed);
        unlock(&vulkui_desktop_lock);
}

static void on_close(GLFWwindow *w)
{
        VulkUIDesktop *d = desktop(w);

        lock(&vulkui_desktop_lock);
        d->closing = true;
        condition_tell(&d->changed);
        unlock(&vulkui_desktop_lock);
}

void vulkui_desktop_listen(VulkUIDesktop *d)
{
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
        glfwSetWindowRefreshCallback(d->window, on_refresh);
        glfwSetWindowCloseCallback(d->window, on_close);
}
