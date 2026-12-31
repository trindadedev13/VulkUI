/* SPDX-License-Identifier: GPL-3.0-only */
/* The thread of a window, and what app.c needs from a computer. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "desktop.h"

void vulkui_os_log(VulkUIApp *app, const char *text)
{
        fprintf(stderr, "%s: %s\n",
                app->config.title ? app->config.title : "VulkUI", text);
}

void *vulkui_native_handle(VulkUIApp *app)
{
        return ((VulkUIDesktop *)app)->window;
}

/* ---- opening ---- */

bool vulkui_os_open(VulkUIApp *app, float *density, bool *still)
{
        VulkUIDesktop *d = (VulkUIDesktop *)app;

        (void)still;
        vulkui_desktop_ask(d, JOB_OPEN);
        if (!d->window)
                return false;
        lock(&vulkui_desktop_lock);
        *density = d->density;
        d->scaled = d->resized = false;
        unlock(&vulkui_desktop_lock);
        return true;
}

static VkResult create_surface(VkInstance instance,
                               PFN_vkGetInstanceProcAddr get_proc, void *arg,
                               VkSurfaceKHR *surface)
{
        VulkUIDesktop *d = arg;

        (void)get_proc;
        d->instance = instance;
        vulkui_desktop_ask(d, JOB_SURFACE);
        *surface = d->surface;
        return d->surface_result;
}

bool vulkui_os_surface(VulkUIApp *app, VulkUISurface *surface)
{
        VulkUIDesktop *d = (VulkUIDesktop *)app;
        uint32_t n = 0, i;
        const char **extensions = glfwGetRequiredInstanceExtensions(&n);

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
        surface->arg = d;
        surface->loader = (PFN_vkGetInstanceProcAddr)glfwGetInstanceProcAddress(
                NULL, "vkGetInstanceProcAddr");
        lock(&vulkui_desktop_lock);
        surface->width = d->width > 0 ? (uint32_t)d->width : 0;
        surface->height = d->height > 0 ? (uint32_t)d->height : 0;
        surface->transparent = d->surface_transparent;
        unlock(&vulkui_desktop_lock);
        return surface->width > 0 && surface->height > 0;
}

/* ---- frames ---- */

static void update_pointer(VulkUIDesktop *d)
{
        VulkUIPointer p = vulkui_pointer(d->app.ui);
        bool changed;

        lock(&vulkui_desktop_lock);
        changed = p != d->want_pointer;
        d->want_pointer = p;
        unlock(&vulkui_desktop_lock);
        if (changed)
                vulkui_desktop_tell_main();
}

bool vulkui_os_is_visible(VulkUIApp *app)
{
        VulkUIDesktop *d = (VulkUIDesktop *)app;
        bool visible;

        lock(&vulkui_desktop_lock);
        visible = !d->minimized && d->width > 0 && d->height > 0;
        unlock(&vulkui_desktop_lock);
        return visible && vulkui_is_attached(app->ui);
}

/* with the lock */
static bool has_news(const VulkUIDesktop *d)
{
        return d->event_count > 0 || d->resized || d->scaled || d->woken ||
               d->closing;
}

static void read_events(VulkUIDesktop *d, VulkUIEvent *events, size_t n)
{
        size_t i;

        for (i = 0; i < n; ++i)
                if (events[i].kind == EVENT_TOUCH)
                        vulkui_app_touch(&d->app, &events[i].touch);
                else
                        vulkui_app_push(&d->app, &events[i]);
        free(events);
}

void vulkui_os_poll(VulkUIApp *app, float wait)
{
        VulkUIDesktop *d = (VulkUIDesktop *)app;
        VulkUIEvent *events;
        size_t n;
        bool resized, scaled;
        uint32_t width, height;
        float density;

        if (!vulkui_is_attached(app->ui) && !app->quit) {
                vulkui_app_attach(app);
                if (vulkui_is_attached(app->ui) || app->quit)
                        wait = 0; /* it was asked before there was a surface */
        }
        update_pointer(d);
        vulkui_desktop_wake_main(); /* see there */

        lock(&vulkui_desktop_lock);
        if (wait != 0) {
                /* before 0 anything may wake it up by accident; after some
                 * seconds, it is time */
                if (wait > 0 && !has_news(d))
                        condition_wait(&d->changed, &vulkui_desktop_lock, wait);
                while (wait < 0 && !has_news(d))
                        condition_wait(&d->changed, &vulkui_desktop_lock, -1);
                app->dirty = true;
        }
        if (d->woken)
                app->dirty = true;
        if (d->closing)
                app->quit = true;
        events = d->events;
        n = d->event_count;
        d->events = NULL;
        d->event_count = d->event_cap = 0;
        resized = d->resized;
        scaled = d->scaled;
        d->resized = d->scaled = d->woken = false;
        width = d->width > 0 ? (uint32_t)d->width : 0;
        height = d->height > 0 ? (uint32_t)d->height : 0;
        density = d->density;
        unlock(&vulkui_desktop_lock);

        if (scaled) { /* attached again the next time */
                vulkui_detach(app->ui);
                vulkui_set_density(app->ui, density);
                app->dirty = true;
        } else if (resized) {
                if (width > 0 && height > 0)
                        vulkui_surface_changed(app->ui, width, height);
                app->dirty = true;
        }
        read_events(d, events, n);
}

void vulkui_os_frame(VulkUIApp *app, VulkUIFrame *f)
{
        (void)app;
        f->time = glfwGetTime();
}

/* there is a real one */
void vulkui_os_keyboard(VulkUIApp *app, const VulkUIEditing *e)
{
        lock(&vulkui_desktop_lock);
        ((VulkUIDesktop *)app)->typing = e != NULL;
        ((VulkUIDesktop *)app)->own_text = e && e->own_text;
        unlock(&vulkui_desktop_lock);
}

char *vulkui_os_paste(VulkUIApp *app)
{
        VulkUIDesktop *d = (VulkUIDesktop *)app;

        vulkui_desktop_ask(d, JOB_PASTE);
        return d->pasted;
}

/* there is nothing of the system over the window */
void vulkui_os_bars(VulkUIApp *app, bool over_light)
{
        (void)app;
        (void)over_light;
}

/* Esc does not close a window */
void vulkui_os_back(VulkUIApp *app)
{
        (void)app;
}

/* ---- */

int vulkui_desktop_run(VulkUIDesktop *d)
{
        int result = d->config.run ? d->config.run(&d->app, d->config.data) :
                                     vulkui_main(&d->app);

        vulkui_app_close(&d->app);
        return result;
}
