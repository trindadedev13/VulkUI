/* SPDX-License-Identifier: GPL-3.0-only */
/* What GLFW tells about a window. All of this runs on the main thread. */
#include <ctype.h>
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

/* copies the text */
static void push_text(VulkUIDesktop *d, VulkUIEventKind kind, const char *text)
{
        VulkUIEvent e = { .kind = kind, .text = malloc(strlen(text) + 1) };

        if (!e.text)
                return;
        strcpy(e.text, text);
        push(d, &e);
}

static void push_key(VulkUIDesktop *d, int key)
{
        push(d,
             &(VulkUIEvent){ .kind = EVENT_KEY, .key = key, .mods = d->mods });
}

static bool is_typing(VulkUIDesktop *d, bool *own_text)
{
        bool typing;

        lock(&vulkui_desktop_lock);
        typing = d->typing;
        *own_text = d->own_text;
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
        t.mouse = true;
        t.mods = desktop(w)->mods;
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
        VulkUIRect r;
        double x, y;

        d->mods = mods_of(mods);
        glfwGetCursorPos(w, &x, &y);
        if (button == GLFW_MOUSE_BUTTON_RIGHT && action == GLFW_PRESS &&
            !d->down) {
                t = pointer(w, x, y);
                t.right = true;
                push_touch(d, &t);
        }
        if (button != GLFW_MOUSE_BUTTON_LEFT)
                return;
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
        } else { /* GLFW does not tell a move to the same point of the window */
                drag(d);
        }
        if (!d->dragging)
                push_touch(d, &t);
        if (!d->down)
                d->may_drag = d->dragging = false;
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
        push_touch(d, &t);
}

static void on_char(GLFWwindow *w, unsigned c)
{
        char s[5] = { 0 };
        bool own_text;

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
        if (is_typing(desktop(w), &own_text))
                push_text(desktop(w), EVENT_INSERT, s);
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
        if (glfw >= GLFW_KEY_KP_0 && glfw <= GLFW_KEY_KP_9)
                return '0' + glfw - GLFW_KEY_KP_0;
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
        int special = special_key(key), letter;
        bool own_text = false, typing = is_typing(d, &own_text);

        d->mods = mods_after(key, action, mods);
        if (action == GLFW_RELEASE)
                return;
        if (special == VULKUI_KEY_ESCAPE && !own_text) {
                /* first the field, as the back button of a phone does */
                if (action == GLFW_PRESS)
                        push(d, &(VulkUIEvent){
                                        .kind = typing ? EVENT_KEYBOARD_CLOSED :
                                                         EVENT_BACK });
                return;
        }
        if (special >= 0) {
                push_key(d, special);
                return;
        }
        /* With both it is a third sign of the key, in many keyboards. Without
         * any of them it is typed, on_char(), if there is where. */
        if (!(d->mods & VULKUI_CTRL) == !(d->mods & VULKUI_ALT) &&
            (typing || (d->mods & VULKUI_CTRL)))
                return;
        letter = letter_key(key, scancode);
        if (letter >= 0)
                push_key(d, letter);
}

static void on_drop(GLFWwindow *w, int n, const char **paths)
{
        int i;

        for (i = 0; i < n; ++i)
                push_text(desktop(w), EVENT_DROP, paths[i]);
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
        glfwSetDropCallback(d->window, on_drop);
        glfwSetWindowRefreshCallback(d->window, on_refresh);
        glfwSetWindowCloseCallback(d->window, on_close);
}
