/* SPDX-License-Identifier: GPL-3.0-only */
/* NativeActivity callbacks. All of this runs on the main thread. */
#include <stdlib.h>

#include "android.h"

static VulkUIAndroid *lock(ANativeActivity *activity)
{
        VulkUIAndroid *a = activity->instance;

        pthread_mutex_lock(&a->lock);
        return a;
}

/* wakes the render thread up to see what changed */
static void unlock(VulkUIAndroid *a)
{
        ALooper_wake(a->looper);
        pthread_mutex_unlock(&a->lock);
}

/* Android destroys the window and the queue when the callback returns, so these
 * wait until the render thread lets go of them. */

static void set_window(ANativeActivity *activity, ANativeWindow *window)
{
        VulkUIAndroid *a = lock(activity);

        a->wanted_window = window;
        ALooper_wake(a->looper);
        while (a->window != window)
                pthread_cond_wait(&a->changed, &a->lock);
        pthread_mutex_unlock(&a->lock);
}

static void set_queue(ANativeActivity *activity, AInputQueue *queue)
{
        VulkUIAndroid *a = lock(activity);

        a->wanted_queue = queue;
        ALooper_wake(a->looper);
        while (a->queue != queue)
                pthread_cond_wait(&a->changed, &a->lock);
        pthread_mutex_unlock(&a->lock);
}

static void on_window_created(ANativeActivity *activity, ANativeWindow *window)
{
        set_window(activity, window);
}

static void on_window_destroyed(ANativeActivity *activity,
                                ANativeWindow *window)
{
        (void)window;
        set_window(activity, NULL);
}

static void on_window_resized(ANativeActivity *activity, ANativeWindow *window)
{
        VulkUIAndroid *a = lock(activity);

        (void)window;
        a->resized = true;
        unlock(a);
}

static void on_redraw_needed(ANativeActivity *activity, ANativeWindow *window)
{
        (void)window;
        unlock(lock(activity));
}

static void on_queue_created(ANativeActivity *activity, AInputQueue *queue)
{
        set_queue(activity, queue);
}

static void on_queue_destroyed(ANativeActivity *activity, AInputQueue *queue)
{
        (void)queue;
        set_queue(activity, NULL);
}

static void on_content_rect_changed(ANativeActivity *activity,
                                    const ARect *rect)
{
        VulkUIAndroid *a = lock(activity);

        a->content_rect = *rect;
        unlock(a);
}

static void on_configuration_changed(ANativeActivity *activity)
{
        VulkUIAndroid *a = lock(activity);

        a->config_changed = true;
        unlock(a);
}

static void on_start(ANativeActivity *activity)
{
        VulkUIAndroid *a = lock(activity);

        a->stopped = false;
        unlock(a);
}

static void on_focus(ANativeActivity *activity, int focused)
{
        if (focused)
                vulkui_keyboard_window_returned(activity->instance);
}

static void on_stop(ANativeActivity *activity)
{
        VulkUIAndroid *a = lock(activity);

        a->stopped = true;
        unlock(a);
}

static void on_destroy(ANativeActivity *activity)
{
        VulkUIAndroid *a = lock(activity);

        a->quit = true;
        unlock(a);
        vulkui_windows_lock();
        vulkui_windows_remove(a);
        vulkui_windows_unlock();
        pthread_join(a->thread, NULL);
        vulkui_keyboard_close(a);
        vulkui_android_free(a);
        activity->instance = NULL;
}

/* called by Android's NativeActivity */
__attribute__((visibility("default"))) void
ANativeActivity_onCreate(ANativeActivity *activity, void *saved, size_t size)
{
        VulkUIAndroid *a = calloc(1, sizeof *a);

        (void)saved;
        (void)size;
        if (!a)
                abort();
        a->activity = activity;
        a->vm = activity->vm;
        a->env = activity->env;
        a->context = activity->clazz;
        a->assets = activity->assetManager;
        a->sdk = activity->sdkVersion;
        a->main_looper = ALooper_forThread();
        ALooper_acquire(a->main_looper);

        activity->instance = a;
        activity->callbacks->onNativeWindowCreated = on_window_created;
        activity->callbacks->onNativeWindowDestroyed = on_window_destroyed;
        activity->callbacks->onNativeWindowResized = on_window_resized;
        activity->callbacks->onNativeWindowRedrawNeeded = on_redraw_needed;
        activity->callbacks->onInputQueueCreated = on_queue_created;
        activity->callbacks->onInputQueueDestroyed = on_queue_destroyed;
        activity->callbacks->onContentRectChanged = on_content_rect_changed;
        activity->callbacks->onConfigurationChanged = on_configuration_changed;
        activity->callbacks->onStart = on_start;
        activity->callbacks->onStop = on_stop;
        activity->callbacks->onWindowFocusChanged = on_focus;
        activity->callbacks->onDestroy = on_destroy;

        if (!vulkui_keyboard_open(a) || !vulkui_android_start(a))
                abort();
        vulkui_windows_lock();
        vulkui_windows_add(a);
        vulkui_windows_unlock();
}
