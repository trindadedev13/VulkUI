/* SPDX-License-Identifier: GPL-3.0-only */
/* The thread of the program, and what app.c needs from iOS. */
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define VK_USE_PLATFORM_METAL_EXT
#include "ios.h"

/* ---- opening ---- */

void *vulkui_native_handle(VulkUIApp *app)
{
        return ((VulkUIIOS *)app)->controller;
}

bool vulkui_os_open(VulkUIApp *app, float *density, bool *still)
{
        VulkUIIOS *s = (VulkUIIOS *)app;
        VulkUIAppConfig *c = &app->config;

        if (!c->font) { /* no program may read the ones of the system */
                VulkUIFile font = vulkui_ios_font("vulkui_regular");

                c->font = font.data;
                c->font_size = font.size;
                if (!c->medium.data)
                        c->medium = vulkui_ios_font("vulkui_medium");
                if (!c->bold.data)
                        c->bold = vulkui_ios_font("vulkui_bold");
        }
        lock(&s->lock);
        *density = s->density;
        *still = s->still;
        s->scaled = s->resized = false;
        unlock(&s->lock);
        return true;
}

/* only if the program was linked without one */
void *vulkui_os_font(size_t *size, char path[MAX_PATH_SIZE])
{
        path[0] = '\0';
        *size = 0;
        return NULL;
}

static VkResult create_surface(VkInstance instance,
                               PFN_vkGetInstanceProcAddr get_proc, void *arg,
                               VkSurfaceKHR *surface)
{
        VkMetalSurfaceCreateInfoEXT info = {
                .sType = VK_STRUCTURE_TYPE_METAL_SURFACE_CREATE_INFO_EXT,
                .pLayer = ((VulkUIIOS *)arg)->layer
        };
        PFN_vkCreateMetalSurfaceEXT create =
                (PFN_vkCreateMetalSurfaceEXT)get_proc(
                        instance, "vkCreateMetalSurfaceEXT");

        return create ? create(instance, &info, NULL, surface) :
                        VK_ERROR_EXTENSION_NOT_PRESENT;
}

bool vulkui_os_surface(VulkUIApp *app, VulkUISurface *surface)
{
        VulkUIIOS *s = (VulkUIIOS *)app;

        surface->extension = VK_EXT_METAL_SURFACE_EXTENSION_NAME;
        surface->create = create_surface;
        surface->arg = s;
        surface->loader = vkGetInstanceProcAddr; /* MoltenVK is linked */
        lock(&s->lock);
        surface->width = (uint32_t)s->width;
        surface->height = (uint32_t)s->height;
        unlock(&s->lock);
        return surface->width > 0 && surface->height > 0;
}

/* ---- frames ---- */

bool vulkui_os_is_visible(VulkUIApp *app)
{
        return vulkui_is_attached(app->ui) && !((VulkUIIOS *)app)->told_hidden;
}

/* with the lock */
static bool has_news(const VulkUIIOS *s)
{
        return s->event_count > 0 || s->resized || s->scaled || s->woken ||
               s->typed || s->keyboard_closed || s->hidden != s->told_hidden;
}

static void read_events(VulkUIApp *app, VulkUIEvent *events, size_t n)
{
        size_t i;

        for (i = 0; i < n; ++i)
                if (events[i].kind == EVENT_TOUCH)
                        vulkui_app_touch(app, &events[i].touch);
                else
                        vulkui_app_push(app, &events[i]);
        free(events);
}

/* with the lock */
static void read_typed(VulkUIIOS *s)
{
        VulkUIApp *app = &s->app;

        /* a tap that did not have its frame yet may choose another field, that
         * this text is not for */
        if (app->event_first < app->event_count)
                return;
        if (s->typed)
                vulkui_app_push(app,
                                &(VulkUIEvent){ .kind = EVENT_TEXT,
                                                .text = s->typed,
                                                .cursor = s->typed_cursor });
        s->typed = NULL;
        if (s->keyboard_closed)
                vulkui_app_event(app, EVENT_KEYBOARD_CLOSED);
        s->keyboard_closed = false;
}

void vulkui_os_poll(VulkUIApp *app, float wait)
{
        VulkUIIOS *s = (VulkUIIOS *)app;
        VulkUIEvent *events;
        size_t n;
        bool resized, scaled, hidden;
        uint32_t width, height;
        float density;

        if (!vulkui_is_attached(app->ui) && !app->quit && !s->told_hidden) {
                vulkui_app_attach(app);
                if (vulkui_is_attached(app->ui) || app->quit)
                        wait = 0; /* it was asked before there was a surface */
        }

        lock(&s->lock);
        if (s->told_hidden && s->hidden) { /* what it had to do is done */
                s->stopped = true;
                condition_tell(&s->changed);
        }
        if (wait != 0) {
                /* before 0 anything may wake it up by accident; after some
                 * seconds, it is time */
                if (wait > 0 && !has_news(s))
                        condition_wait(&s->changed, &s->lock, wait);
                while (wait < 0 && !has_news(s))
                        condition_wait(&s->changed, &s->lock, -1);
                app->dirty = true;
        }
        if (s->woken)
                app->dirty = true;
        read_typed(s);
        events = s->events;
        n = s->event_count;
        s->events = NULL;
        s->event_count = s->event_cap = 0;
        resized = s->resized;
        scaled = s->scaled;
        hidden = s->hidden;
        s->resized = s->scaled = s->woken = false;
        width = (uint32_t)s->width;
        height = (uint32_t)s->height;
        density = s->density;
        unlock(&s->lock);

        if (scaled) { /* attached again the next time */
                vulkui_detach(app->ui);
                vulkui_set_density(app->ui, density);
                app->dirty = true;
        } else if (resized) {
                vulkui_surface_changed(app->ui, width, height);
                app->dirty = true;
        }
        read_events(app, events, n);
        if (hidden && !s->told_hidden) {
                vulkui_app_event(app, EVENT_LEAVE);
        } else if (!hidden && s->told_hidden) {
                app->failures = 0;
                app->dirty = true;
        }
        s->told_hidden = hidden;
}

void vulkui_os_frame(VulkUIApp *app, VulkUIFrame *f)
{
        VulkUIIOS *s = (VulkUIIOS *)app;
        struct timespec t;

        clock_gettime(CLOCK_MONOTONIC, &t);
        f->time = (double)t.tv_sec + (double)t.tv_nsec / 1e9;
        lock(&s->lock);
        f->dark = s->dark;
        f->inset_top = s->inset_top;
        f->inset_bottom = s->inset_bottom;
        f->inset_keyboard = s->inset_keyboard;
        unlock(&s->lock);
}

void vulkui_os_keyboard(VulkUIApp *app, const VulkUIEditing *e)
{
        VulkUIIOS *s = (VulkUIIOS *)app;

        lock(&s->lock);
        free(s->typed); /* old news */
        s->typed = NULL;
        s->keyboard_closed = false;
        s->want_keyboard = e != NULL;
        if (e) {
                strcpy(s->want_text, e->text);
                s->want_cursor = e->cursor;
                s->want_max = e->max_length;
                s->want_input = e->kind;
                s->want_lines = e->lines;
                s->want_revision = e->revision;
        }
        unlock(&s->lock);
        vulkui_ios_keyboard_update();
}

/* there is no such button, nor is it for a program to leave */
void vulkui_os_back(VulkUIApp *app)
{
        (void)app;
}

/* ---- for the program ---- */

void vulkui_quit(VulkUIApp *app)
{
        app->quit = true;
}

void vulkui_wake(VulkUIApp *app)
{
        VulkUIIOS *s = (VulkUIIOS *)app;

        lock(&s->lock);
        s->woken = true;
        condition_tell(&s->changed);
        unlock(&s->lock);
}

void vulkui_set_title(VulkUIApp *app, const char *title)
{
        (void)app;
        (void)title;
}

const char *const *vulkui_arguments(VulkUIApp *app, int *count)
{
        (void)app;
        *count = 0;
        return NULL;
}

/* there is only one window */
void vulkui_wake_all(VulkUIApp *app)
{
        vulkui_wake(app);
}

/* iOS lets no program draw over the others */
bool vulkui_window_allowed(VulkUIApp *app)
{
        (void)app;
        return false;
}

void vulkui_window_ask(VulkUIApp *app)
{
        (void)app;
}

bool vulkui_window_open(VulkUIApp *app, VulkUIID id, const VulkUIWindow *config)
{
        (void)app;
        (void)id;
        (void)config;
        return false;
}

bool vulkui_window_is_open(VulkUIApp *app, VulkUIID id)
{
        (void)app;
        (void)id;
        return false;
}

void vulkui_window_close(VulkUIApp *app, VulkUIID id)
{
        (void)app;
        (void)id;
}

void vulkui_window_handle(VulkUIApp *app, VulkUIRect r)
{
        (void)app;
        (void)r;
}

void vulkui_window_move(VulkUIApp *app, float x, float y)
{
        (void)app;
        (void)x;
        (void)y;
}

void vulkui_window_resize(VulkUIApp *app, float width, float height)
{
        (void)app;
        (void)width;
        (void)height;
}

void vulkui_show_main(VulkUIApp *app)
{
        (void)app;
}

/* ---- thread ---- */

VULKUI_THREAD(run, arg)
{
        VulkUIIOS *s = arg;
        int result = vulkui_main(&s->app);

        vulkui_app_close(&s->app);
        vulkui_ios_end(result);
        return 0;
}

bool vulkui_ios_start(VulkUIIOS *s)
{
        VulkUIThread thread;

        return thread_start(&thread, run, s);
}
