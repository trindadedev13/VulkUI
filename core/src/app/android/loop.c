/* SPDX-License-Identifier: GPL-3.0-only */
/* The thread of the program, and what app.c needs from Android. */
#include <android/configuration.h>
#include <android/log.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "android.h"

#include <vulkan/vulkan_android.h>

void vulkui_os_log(VulkUIApp *app, const char *text)
{
        const char *tag = app->config.title;

        __android_log_write(ANDROID_LOG_ERROR, tag ? tag : "VulkUI", text);
}

void *vulkui_native_handle(VulkUIApp *app)
{
        return ((VulkUIAndroid *)app)->activity;
}

JNIEnv *vulkui_android_env(VulkUIAndroid *a)
{
        JNIEnv *env = NULL;

        (*a->vm)->GetEnv(a->vm, (void **)&env, JNI_VERSION_1_6);
        return env;
}

/* ---- opening ---- */

static float read_config(VulkUIAndroid *a)
{
        AConfiguration *config = AConfiguration_new();
        int32_t dpi;

        AConfiguration_fromAssetManager(config, a->assets);
        dpi = AConfiguration_getDensity(config);
        a->dark = AConfiguration_getUiModeNight(config) ==
                  ACONFIGURATION_UI_MODE_NIGHT_YES;
        AConfiguration_delete(config);
        if (dpi <= 0 || dpi >= ACONFIGURATION_DENSITY_ANY)
                dpi = 420;
        return (float)dpi / 160;
}

/* "remove animations", in the accessibility settings */
static bool wants_no_animations(VulkUIAndroid *a)
{
        JNIEnv *env = vulkui_android_env(a);
        jclass c;
        bool on;

        c = (*env)->FindClass(env, "android/animation/ValueAnimator");
        on = (*env)->CallStaticBooleanMethod(
                env, c,
                (*env)->GetStaticMethodID(env, c, "areAnimatorsEnabled",
                                          "()Z"));
        (*env)->DeleteLocalRef(env, c);
        return !on;
}

bool vulkui_os_open(VulkUIApp *app, float *density, bool *still)
{
        VulkUIAndroid *a = (VulkUIAndroid *)app;

        *density = read_config(a);
        *still = wants_no_animations(a);
        return true;
}

static VkResult create_surface(VkInstance instance,
                               PFN_vkGetInstanceProcAddr get_proc, void *window,
                               VkSurfaceKHR *surface)
{
        VkAndroidSurfaceCreateInfoKHR info = {
                .sType = VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR,
                .window = window
        };
        PFN_vkCreateAndroidSurfaceKHR create =
                (PFN_vkCreateAndroidSurfaceKHR)get_proc(
                        instance, "vkCreateAndroidSurfaceKHR");

        return create ? create(instance, &info, NULL, surface) :
                        VK_ERROR_EXTENSION_NOT_PRESENT;
}

bool vulkui_os_surface(VulkUIApp *app, VulkUISurface *surface)
{
        VulkUIAndroid *a = (VulkUIAndroid *)app;

        surface->extension = VK_KHR_ANDROID_SURFACE_EXTENSION_NAME;
        surface->create = create_surface;
        surface->arg = a->window;
        surface->transparent = app->config.see_through;
        if (!a->activity) {
                surface->sized = true;
                surface->transparent = a->floating.config.transparent;
                pthread_mutex_lock(&a->lock);
                surface->width = (uint32_t)a->width;
                surface->height = (uint32_t)a->height;
                pthread_mutex_unlock(&a->lock);
        }
        return a->window != NULL;
}

/* ---- frames ---- */

bool vulkui_os_is_visible(VulkUIApp *app)
{
        VulkUIAndroid *a = (VulkUIAndroid *)app;

        return vulkui_is_attached(app->ui) && !a->told_stop;
}

void vulkui_os_frame(VulkUIApp *app, VulkUIFrame *f)
{
        VulkUIAndroid *a = (VulkUIAndroid *)app;
        struct timespec t;
        float keyboard;
        ARect r;

        pthread_mutex_lock(&a->lock);
        r = a->content_rect;
        keyboard = a->keyboard_height;
        pthread_mutex_unlock(&a->lock);

        clock_gettime(CLOCK_MONOTONIC, &t);
        f->time = (double)t.tv_sec + (double)t.tv_nsec / 1e9;
        f->dark = a->dark;
        f->inset_top = (float)r.top;
        /* a much smaller rect is not a navigation bar, but the keyboard */
        if ((float)r.bottom > f->height * 0.75f) {
                if ((float)r.bottom <= f->height)
                        a->inset_bottom = f->height - (float)r.bottom;
        } else if (r.bottom > 0 && a->sdk < 30) {
                keyboard = f->height - (float)r.bottom;
        }
        f->inset_bottom = a->inset_bottom;
        f->inset_keyboard = keyboard;
}

/* ---- requests to the main thread ---- */

void vulkui_os_keyboard(VulkUIApp *app, const VulkUIEditing *e)
{
        VulkUIAndroid *a = (VulkUIAndroid *)app;

        pthread_mutex_lock(&a->lock);
        a->want_keyboard = e != NULL;
        a->typed_changed = a->keyboard_closed = false; /* old news */
        if (e) {
                strcpy(a->want.text, e->text);
                a->want.cursor = e->cursor;
                a->want_max = e->max_length;
                a->want_input = e->kind;
                a->want_revision = e->revision;
        }
        vulkui_keyboard_wake(a);
        pthread_mutex_unlock(&a->lock);
}

void vulkui_os_back(VulkUIApp *app)
{
        VulkUIAndroid *a = (VulkUIAndroid *)app;

        if (!a->activity)
                return;
        pthread_mutex_lock(&a->lock);
        a->want_back = true;
        vulkui_keyboard_wake(a);
        pthread_mutex_unlock(&a->lock);
}

void vulkui_os_bars(VulkUIApp *app, bool over_light)
{
        VulkUIAndroid *a = (VulkUIAndroid *)app;

        if (!a->activity) /* it is not under them */
                return;
        pthread_mutex_lock(&a->lock);
        a->want_bars = true;
        a->over_light = over_light;
        vulkui_keyboard_wake(a);
        pthread_mutex_unlock(&a->lock);
}

void vulkui_set_title(VulkUIApp *app, const char *title)
{
        (void)app;
        (void)title;
}

void vulkui_set_fullscreen(VulkUIApp *app, bool on)
{
        (void)app;
        (void)on;
}

bool vulkui_is_fullscreen(VulkUIApp *app)
{
        (void)app;
        return true;
}

const char *const *vulkui_arguments(VulkUIApp *app, int *count)
{
        (void)app;
        *count = 0;
        return NULL;
}

void vulkui_quit(VulkUIApp *app)
{
        VulkUIAndroid *a = (VulkUIAndroid *)app;

        if (a->activity) {
                app->quit = true;
                return;
        }
        pthread_mutex_lock(&a->lock); /* see vulkui_windows_find() */
        a->quit = true;
        ALooper_wake(a->looper);
        pthread_mutex_unlock(&a->lock);
}

void vulkui_wake(VulkUIApp *app)
{
        VulkUIAndroid *a = (VulkUIAndroid *)app;

        pthread_mutex_lock(&a->lock);
        ALooper_wake(a->looper);
        pthread_mutex_unlock(&a->lock);
}

/* ---- requests from the main thread ---- */

static void sync_queue(VulkUIAndroid *a)
{
        pthread_mutex_lock(&a->lock);
        if (a->wanted_queue != a->queue) {
                if (a->queue)
                        AInputQueue_detachLooper(a->queue);
                a->queue = a->wanted_queue;
                if (a->queue)
                        AInputQueue_attachLooper(a->queue, a->looper, 1, NULL,
                                                 NULL);
                pthread_cond_broadcast(&a->changed);
        }
        pthread_mutex_unlock(&a->lock);
}

static void sync_window(VulkUIAndroid *a, bool config_changed, bool resized)
{
        ANativeWindow *window;
        uint32_t width, height;

        pthread_mutex_lock(&a->lock);
        window = a->wanted_window;
        width = (uint32_t)a->width;
        height = (uint32_t)a->height;
        pthread_mutex_unlock(&a->lock);

        if (window != a->window || (config_changed && a->app.ui)) {
                if (a->app.ui)
                        vulkui_detach(a->app.ui);
                pthread_mutex_lock(&a->lock);
                a->window = window;
                pthread_cond_broadcast(&a->changed);
                pthread_mutex_unlock(&a->lock);
                if (a->app.ui) {
                        vulkui_set_density(a->app.ui, read_config(a));
                        a->app.failures = 0;
                }
        } else if (resized && a->app.ui) {
                vulkui_surface_changed(a->app.ui, width, height);
                a->app.dirty = true;
        }
        /* the window may be older than the ui */
        if (a->app.ui && a->window && !vulkui_is_attached(a->app.ui) &&
            !a->app.quit)
                vulkui_app_attach(&a->app);
}

/* a window that floats has no queue: see on_touch() */
static void read_touches(VulkUIAndroid *a)
{
        VulkUITouch touches[MAX_TOUCHES];
        int i, n;

        pthread_mutex_lock(&a->lock);
        n = a->touch_count;
        memcpy(touches, a->touches, (size_t)n * sizeof *touches);
        a->touch_count = 0;
        pthread_mutex_unlock(&a->lock);
        for (i = 0; i < n; ++i)
                vulkui_app_touch(&a->app, &touches[i]);
}

static void read_typed(VulkUIAndroid *a)
{
        VulkUIEvent e = { .kind = EVENT_TEXT };
        bool closed;

        pthread_mutex_lock(&a->lock);
        if (a->typed_changed) {
                e.text = strdup(a->typed.text);
                e.cursor = a->typed.cursor;
        }
        closed = a->keyboard_closed;
        a->typed_changed = a->keyboard_closed = false;
        pthread_mutex_unlock(&a->lock);
        if (e.text)
                vulkui_app_push(&a->app, &e);
        if (closed)
                vulkui_app_event(&a->app, EVENT_KEYBOARD_CLOSED);
}

void vulkui_os_poll(VulkUIApp *app, float wait)
{
        VulkUIAndroid *a = (VulkUIAndroid *)app;
        bool config_changed, resized, stopped;
        int ms = wait > 0 ? (int)(wait * 1000) + 1 : wait < 0 ? -1 : 0;

        /* woken by a touch, the main thread, the program or because it is time:
         * in any case, the screen may have changed */
        if (ALooper_pollOnce(ms, NULL, NULL, NULL) != ALOOPER_POLL_TIMEOUT ||
            ms > 0)
                app->dirty = true;

        pthread_mutex_lock(&a->lock);
        config_changed = a->config_changed;
        resized = a->resized;
        stopped = a->stopped;
        a->config_changed = a->resized = false;
        app->quit = app->quit || a->quit;
        pthread_mutex_unlock(&a->lock);

        sync_queue(a);
        sync_window(a, config_changed, resized);
        if (config_changed)
                vulkui_app_event(app, EVENT_SETTINGS);
        vulkui_android_read_events(a);
        read_touches(a);
        read_typed(a);
        if (stopped && !a->told_stop)
                vulkui_app_event(app, EVENT_LEAVE);
        a->told_stop = stopped;
}

/* ---- thread ---- */

/* the program ended, but Android still has to be answered until it lets go */
static void wait_for_the_end(VulkUIAndroid *a)
{
        bool quit = false;

        while (!quit) {
                AInputEvent *event;

                pthread_mutex_lock(&a->lock);
                quit = a->quit;
                pthread_mutex_unlock(&a->lock);
                sync_queue(a);
                sync_window(a, false, false);
                while (a->queue && AInputQueue_getEvent(a->queue, &event) >= 0)
                        if (!AInputQueue_preDispatchEvent(a->queue, event))
                                AInputQueue_finishEvent(a->queue, event, 0);
                if (!quit)
                        ALooper_pollOnce(-1, NULL, NULL, NULL);
        }
}

static void *run(void *arg)
{
        VulkUIAndroid *a = arg;
        const VulkUIWindow *f = &a->floating.config;
        JavaVM *vm = a->vm;
        JNIEnv *env;

        (*vm)->AttachCurrentThread(vm, &env, NULL);
        pthread_mutex_lock(&a->lock);
        a->looper = ALooper_prepare(ALOOPER_PREPARE_ALLOW_NON_CALLBACKS);
        ALooper_acquire(a->looper); /* others may wake it after the end */
        pthread_cond_broadcast(&a->changed);
        pthread_mutex_unlock(&a->lock);

        if (a->activity)
                vulkui_main(&a->app);
        else
                f->run(&a->app, f->data);
        vulkui_app_close(&a->app);
        if (a->activity) {
                pthread_mutex_lock(&a->lock);
                if (!a->quit)
                        ANativeActivity_finish(a->activity);
                pthread_mutex_unlock(&a->lock);
                wait_for_the_end(a);
        }
        (*vm)->DetachCurrentThread(vm);
        if (!a->activity) {
                pthread_mutex_lock(&a->lock);
                a->finished = true;
                vulkui_keyboard_wake(a); /* the main thread frees it */
                pthread_mutex_unlock(&a->lock);
        }
        return NULL;
}

bool vulkui_android_start(VulkUIAndroid *a)
{
        a->finger = -1;
        pthread_mutex_init(&a->lock, NULL);
        pthread_cond_init(&a->changed, NULL);
        if (pthread_create(&a->thread, NULL, run, a) != 0)
                return false;
        pthread_mutex_lock(&a->lock);
        while (!a->looper)
                pthread_cond_wait(&a->changed, &a->lock);
        pthread_mutex_unlock(&a->lock);
        return true;
}

void vulkui_android_free(VulkUIAndroid *a)
{
        if (a->looper)
                ALooper_release(a->looper);
        ALooper_release(a->main_looper);
        pthread_cond_destroy(&a->changed);
        pthread_mutex_destroy(&a->lock);
        free(a);
}
