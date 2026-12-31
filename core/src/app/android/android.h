/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef VULKUI_ANDROID_H
#define VULKUI_ANDROID_H

#include <android/input.h>
#include <android/looper.h>
#include <android/native_activity.h>
#include <pthread.h>

#include "../app_internal.h"
#include "jni.h"

#define MAX_TOUCHES 64

/* What is in the EditText. In C strings, cursor counts bytes. */
typedef struct VulkUIFieldText {
        char text[VULKUI_TEXT_MAX];
        size_t cursor;
} VulkUIFieldText;

/* A window that floats. The main thread only, see float.c. */
typedef struct VulkUIFloating {
        VulkUIWindow config;
        /* global references */
        jobject manager, root, params, listener, surface;
        /* What is on the screen: the root, or what has it inside to blur what is
         * behind. Then there is an android.view.Window too. */
        jobject top, window, back; /* back: the drawable with the corners */
        float blur, corner; /* dp */
        bool added; /* the root is on the screen */
        bool focusable;
        int32_t x, y; /* where the user left it, in pixels */
        int32_t width, height;
        int32_t lift; /* how much it went up because of the keyboard */
        int lift_wait; /* times */
        /* the finger moves the window */
        bool may_drag, dragging;
        float start_x, start_y; /* of the finger, on the screen */
        int32_t from_x, from_y; /* of the window */
} VulkUIFloating;

/* One for each window: the one of an activity, on the whole screen, and the ones
 * that float, which have no activity and live as long as the process. Each one
 * has a thread for the program.
 *
 * Android calls activity.c and float.c on the main thread. They only record what
 * was asked, with the lock held; the thread of the program (loop.c) does the
 * work. The keyboard, and moving a window that floats, are the opposite: the
 * program asks and the main thread does it. */
typedef struct VulkUIAndroid VulkUIAndroid;
struct VulkUIAndroid {
        VulkUIApp app; /* has to be the first */
        ANativeActivity *activity; /* NULL if it floats */
        JavaVM *vm;
        JNIEnv *env; /* of the main thread */
        ALooper *main_looper;
        jobject context; /* the activity, or the application if it floats */
        AAssetManager *assets;
        jobject assets_owner; /* global reference, or NULL */
        int sdk;
        VulkUIID id; /* 0 if it does not float */
        VulkUIAndroid *next; /* see windows.c */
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
        bool want_bars, over_light;
        VulkUIFieldText want;
        VulkUIInput want_input;
        size_t want_max;
        uint32_t want_revision;
        bool want_move, want_size, want_blur;
        bool can_blur; /* from the main thread */
        float want_x, want_y, want_width, want_height; /* dp */
        float want_radius, want_corner;
        VulkUIRect handle;
        /* from it */
        VulkUITouch touches[MAX_TOUCHES];
        int touch_count;
        int32_t width, height; /* of a window that floats */
        bool finished; /* the thread will not touch this again */
        bool typed_changed, keyboard_closed;
        VulkUIFieldText typed;
        float keyboard_height;

        /* program thread only */
        bool dark, told_stop;
        float inset_bottom;

        /* for who reads the touches */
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
        VulkUIFloating floating;
};

/* loop.c */
/* Starts the thread of the program and waits until it can be woken up. */
bool vulkui_android_start(VulkUIAndroid *);
/* after the thread ended */
void vulkui_android_free(VulkUIAndroid *);
/* of the current thread */
JNIEnv *vulkui_android_env(VulkUIAndroid *);

/* events.c */
void vulkui_android_read_events(VulkUIAndroid *);
/* Only the first finger counts; false if there is nothing to tell. */
bool vulkui_android_touch(VulkUIAndroid *, int32_t action, int32_t finger,
                          float x, float y, VulkUITouch *);

/* windows.c: all the ones of the process. It has a lock, to be taken before the
 * one of a window and not after. */
void vulkui_windows_lock(void);
void vulkui_windows_unlock(void);
/* with the lock */
void vulkui_windows_add(VulkUIAndroid *);
void vulkui_windows_remove(VulkUIAndroid *);
VulkUIAndroid *vulkui_windows_find(VulkUIID);

/* float.c, on the main thread */
/* Does what the program asked. False if the window is no more, nor a. */
bool vulkui_float_update(VulkUIAndroid *, JNIEnv *);
/* the keyboard needs it; without it, who is behind has the keys */
void vulkui_float_focus(VulkUIAndroid *, JNIEnv *, bool);
/* Moves the window out of the way of the keyboard. Returns how much of it still
 * is over the window. */
float vulkui_float_lift(VulkUIAndroid *, JNIEnv *, float covered);

/* keyboard.c, on the main thread */
bool vulkui_keyboard_open(VulkUIAndroid *);
void vulkui_keyboard_close(VulkUIAndroid *);
void vulkui_keyboard_window_returned(VulkUIAndroid *);
/* on any thread, with the lock: there is something for the main thread */
void vulkui_keyboard_wake(VulkUIAndroid *);

#endif
