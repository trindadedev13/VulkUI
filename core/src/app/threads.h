/* SPDX-License-Identifier: GPL-3.0-only */
/* The little that is needed of the threads of each system: the ones of C11 are
 * missing in macOS. */
#ifndef VULKUI_THREADS_H
#define VULKUI_THREADS_H

#include <stdbool.h>

#define STACK_SIZE (8 << 20) /* what a main thread has, for vulkui_main() */

#ifdef _WIN32
#include <windows.h>

#include <process.h>

typedef HANDLE VulkUIThread;
typedef SRWLOCK VulkUILock;
typedef CONDITION_VARIABLE VulkUICondition;
#define VULKUI_LOCK_INIT SRWLOCK_INIT
#define VULKUI_THREAD(name, arg) static unsigned __stdcall name(void *arg)

static inline bool thread_start(VulkUIThread *t,
                                unsigned(__stdcall *run)(void *), void *arg)
{
        *t = (HANDLE)_beginthreadex(NULL, STACK_SIZE, run, arg,
                                    STACK_SIZE_PARAM_IS_A_RESERVATION, NULL);
        return *t != NULL;
}

static inline void thread_join(VulkUIThread t)
{
        WaitForSingleObject(t, INFINITE);
        CloseHandle(t);
}

static inline void lock(VulkUILock *l)
{
        AcquireSRWLockExclusive(l);
}

static inline void unlock(VulkUILock *l)
{
        ReleaseSRWLockExclusive(l);
}

static inline void condition_open(VulkUICondition *c)
{
        InitializeConditionVariable(c);
}

static inline void condition_close(VulkUICondition *c)
{
        (void)c;
}

static inline void condition_tell(VulkUICondition *c)
{
        WakeAllConditionVariable(c);
}

/* less than 0 seconds: for as long as it takes */
static inline void condition_wait(VulkUICondition *c, VulkUILock *l,
                                  float seconds)
{
        SleepConditionVariableSRW(
                c, l, seconds < 0 ? INFINITE : (DWORD)(seconds * 1000) + 1, 0);
}
#else
#include <pthread.h>
#include <time.h>

typedef pthread_t VulkUIThread;
typedef pthread_mutex_t VulkUILock;
typedef pthread_cond_t VulkUICondition;
#define VULKUI_LOCK_INIT PTHREAD_MUTEX_INITIALIZER
#define VULKUI_THREAD(name, arg) static void *name(void *arg)

static inline bool thread_start(VulkUIThread *t, void *(*run)(void *),
                                void *arg)
{
        pthread_attr_t attr;
        bool ok;

        pthread_attr_init(&attr);
        pthread_attr_setstacksize(&attr, STACK_SIZE);
        ok = pthread_create(t, &attr, run, arg) == 0;
        pthread_attr_destroy(&attr);
        return ok;
}

static inline void thread_join(VulkUIThread t)
{
        pthread_join(t, NULL);
}

static inline void lock(VulkUILock *l)
{
        pthread_mutex_lock(l);
}

static inline void unlock(VulkUILock *l)
{
        pthread_mutex_unlock(l);
}

static inline void condition_open(VulkUICondition *c)
{
        pthread_condattr_t attr;

        pthread_condattr_init(&attr);
#ifndef __APPLE__ /* it waits for a time from now, not until one */
        pthread_condattr_setclock(&attr, CLOCK_MONOTONIC);
#endif
        pthread_cond_init(c, &attr);
        pthread_condattr_destroy(&attr);
}

static inline void condition_close(VulkUICondition *c)
{
        pthread_cond_destroy(c);
}

static inline void condition_tell(VulkUICondition *c)
{
        pthread_cond_broadcast(c);
}

/* less than 0 seconds: for as long as it takes */
static inline void condition_wait(VulkUICondition *c, VulkUILock *l,
                                  float seconds)
{
        struct timespec t = { 0 };
        long ns;

        if (seconds < 0) {
                pthread_cond_wait(c, l);
                return;
        }
        ns = (long)((seconds - (float)(long)seconds) * 1e9f);
#ifdef __APPLE__
        t.tv_sec = (time_t)seconds;
        t.tv_nsec = ns;
        pthread_cond_timedwait_relative_np(c, l, &t);
#else
        clock_gettime(CLOCK_MONOTONIC, &t);
        t.tv_sec += (time_t)seconds + (t.tv_nsec + ns) / 1000000000;
        t.tv_nsec = (t.tv_nsec + ns) % 1000000000;
        pthread_cond_timedwait(c, l, &t);
#endif
}
#endif

#endif
