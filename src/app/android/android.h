/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef VULKUI_ANDROID_H
#define VULKUI_ANDROID_H

#include <android/input.h>
#include <android/looper.h>
#include <android/native_activity.h>
#include <pthread.h>

#include "../app_internal.h"

/* What is in the EditText. In C strings, cursor counts bytes. */
typedef struct VulkUIFieldText {
        char text[VULKUI_TEXT_MAX];
        size_t cursor;
} VulkUIFieldText;

/* Android calls activity.c on the main thread. It only records what was asked,
 * with the lock held; the thread of the program (loop.c) does the work. The
 * keyboard is the opposite: the program asks and the main thread does it. */
typedef struct VulkUIAndroid {
        VulkUIApp app; /* has to be the first */
        ANativeActivity *activity;
        pthread_t thread;
        pthread_mutex_t lock;
        pthread_cond_t changed;
        ALooper *looper;

        /* Protected by the lock.
         * wanted_* is the request, the other is in use */
        ANativeWindow *wanted_window, *window;
        AInputQueue *wanted_queue, *queue;
        ARect content_rect; /* the part of the window without system bars */
        bool quit, config_changed, resized, stopped;
        /* for the main thread: see keyboard.c */
        bool want_back, want_keyboard;
        VulkUIFieldText want;
        VulkUIInput want_input;
        size_t want_max;
        uint32_t want_revision;
        /* from it */
        bool typed_changed, keyboard_closed;
        VulkUIFieldText typed;
        float keyboard_height;

        /* program thread only */
        bool dark, told_stop;
        float inset_bottom;
        int32_t finger; /* the one that counts; -1: none */
        float fingers_x, fingers_y, fingers_apart; /* 0: there are not two */

        /* main thread only */
        int timer; /* wakes up keyboard.c */
        jobject edit; /* EditText */
        bool typing, was_visible, keyboard_asked;
        VulkUIInput input;
        uint32_t revision;
        VulkUIFieldText last;
        int waited;
} VulkUIAndroid;

/* loop.c */
void *vulkui_android_thread(void *);

/* events.c */
void vulkui_android_read_events(VulkUIAndroid *);

/* keyboard.c, on the main thread */
bool vulkui_keyboard_open(VulkUIAndroid *);
void vulkui_keyboard_close(VulkUIAndroid *);
void vulkui_keyboard_window_returned(VulkUIAndroid *);
/* on any thread, with the lock: there is something for the main thread */
void vulkui_keyboard_wake(VulkUIAndroid *);

#endif
