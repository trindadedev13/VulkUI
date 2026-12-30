/* SPDX-License-Identifier: GPL-3.0-only */
/* The windows of the process. This list is the only global of the library: the
 * ones that float have nobody to belong to, since the activity that opened them
 * may be gone, and another one has to be able to find them. */
#include "android.h"

static pthread_mutex_t windows_lock = PTHREAD_MUTEX_INITIALIZER;
static VulkUIAndroid *windows;

void vulkui_windows_lock(void)
{
        pthread_mutex_lock(&windows_lock);
}

void vulkui_windows_unlock(void)
{
        pthread_mutex_unlock(&windows_lock);
}

void vulkui_windows_add(VulkUIAndroid *a)
{
        a->next = windows;
        windows = a;
}

void vulkui_windows_remove(VulkUIAndroid *a)
{
        VulkUIAndroid **p = &windows;

        while (*p && *p != a)
                p = &(*p)->next;
        if (*p)
                *p = a->next;
}

VulkUIAndroid *vulkui_windows_find(VulkUIID id)
{
        VulkUIAndroid *a;

        for (a = windows; a; a = a->next) {
                bool closing;

                pthread_mutex_lock(&a->lock);
                closing = a->quit || a->finished;
                pthread_mutex_unlock(&a->lock);
                if (!a->activity && a->id == id && !closing)
                        return a;
        }
        return NULL;
}

void vulkui_wake_all(VulkUIApp *app)
{
        VulkUIAndroid *a;

        (void)app;
        vulkui_windows_lock();
        for (a = windows; a; a = a->next)
                vulkui_wake(&a->app);
        vulkui_windows_unlock();
}
