/* SPDX-License-Identifier: GPL-3.0-only */
/* Windows that float over the other apps.
 *
 * They are views that WindowManager puts on the screen, without an activity nor a
 * service: while one is visible, Android keeps the process as it does for them.
 * The view is a TextureView because the program can own its surface, which then
 * lives exactly as long as the thread that draws on it, and because it can be
 * transparent.
 *
 *      FrameLayout > (EditText, see keyboard.c), TextureView
 *
 * Only what an android.view.Window has can blur what is behind, so when that is
 * wanted the FrameLayout is in the one of a Dialog that is never shown as such.
 *
 * The touches come through listener.py. */
#include <android/asset_manager_jni.h>
#include <android/native_window_jni.h>
#include <math.h>
#include <stdlib.h>

#include "android.h"
#include "listener.h"

#define SLOP 10 /* dp that a finger moves without meaning it */
#define LIFT_WAIT 20 /* times that the keyboard is looked at */

/* android.view.WindowManager.LayoutParams */
#define TYPE_APPLICATION_OVERLAY 2038
#define FLAG_NOT_FOCUSABLE 0x8
#define FLAG_NOT_TOUCH_MODAL 0x20
#define FLAG_LAYOUT_IN_SCREEN 0x100
#define FLAG_WATCH_OUTSIDE_TOUCH 0x40000
#define FLAG_HARDWARE_ACCELERATED 0x1000000
#define FLAGS                                                              \
        (FLAG_NOT_TOUCH_MODAL | FLAG_LAYOUT_IN_SCREEN |                    \
         FLAG_WATCH_OUTSIDE_TOUCH | FLAG_HARDWARE_ACCELERATED)
#define SOFT_INPUT_ADJUST_NOTHING 0x30
#define FORMAT_TRANSLUCENT (-3)
#define GRAVITY_TOP_LEFT (0x30 | 0x3)
/* android.R.style.Theme_Translucent_NoTitleBar */
#define THEME_TRANSLUCENT 0x01030010
#define SDK_BLUR 31
/* android.content.Intent */
#define FLAG_ACTIVITY_NEW_TASK 0x10000000

/* ---- where it is ---- */

static void get_screen(VulkUIAndroid *a, JNIEnv *env, int32_t *width,
                       int32_t *height, float *density)
{
        jobject resources = CALL(Object, a->context, "getResources",
                                 "()Landroid/content/res/Resources;");
        jobject m = CALL(Object, resources, "getDisplayMetrics",
                         "()Landroid/util/DisplayMetrics;");
        jclass c = (*env)->GetObjectClass(env, m);

        *width = (*env)->GetIntField(
                env, m, (*env)->GetFieldID(env, c, "widthPixels", "I"));
        *height = (*env)->GetIntField(
                env, m, (*env)->GetFieldID(env, c, "heightPixels", "I"));
        *density = (*env)->GetFloatField(
                env, m, (*env)->GetFieldID(env, c, "density", "F"));
}

static int32_t clamp(int32_t v, int32_t min, int32_t max)
{
        return v > max ? (max > min ? max : min) : v < min ? min : v;
}

static int32_t to_pixels(float dp, float density, int32_t all)
{
        return dp <= 0 ? all : clamp((int32_t)lroundf(dp * density), 1, all);
}

static void set_param(VulkUIAndroid *a, JNIEnv *env, const char *name,
                      int32_t value)
{
        jclass c = (*env)->GetObjectClass(env, a->floating.params);

        (*env)->SetIntField(env, a->floating.params,
                            (*env)->GetFieldID(env, c, name, "I"), value);
        (*env)->DeleteLocalRef(env, c);
}

/* tells Android what is in a->floating, after putting it inside the screen */
static void place(VulkUIAndroid *a, JNIEnv *env)
{
        VulkUIFloating *f = &a->floating;
        int32_t width, height, w, h;
        float density;

        get_screen(a, env, &width, &height, &density);
        w = to_pixels(f->config.width, density, width);
        h = to_pixels(f->config.height, density, height);
        f->x = clamp(f->x, 0, width - w);
        f->y = clamp(f->y, 0, height - h);
        f->lift = clamp(f->lift, 0, f->y);

        if (w != f->width || h != f->height) {
                f->width = w;
                f->height = h;
                pthread_mutex_lock(&a->lock);
                a->width = w;
                a->height = h;
                a->resized = true;
                ALooper_wake(a->looper);
                pthread_mutex_unlock(&a->lock);
        }
        set_param(a, env, "x", f->x);
        set_param(a, env, "y", f->y - f->lift);
        set_param(a, env, "width", w);
        set_param(a, env, "height", h);
        set_param(a, env, "flags",
                  f->focusable ? FLAGS : FLAGS | FLAG_NOT_FOCUSABLE);
        if (f->added)
                CALL_AS(Void, "android/view/ViewManager", f->manager,
                        "updateViewLayout",
                        "(Landroid/view/View;Landroid/view/ViewGroup$LayoutParams;)V",
                        f->top, f->params);
        vulkui_jni_failed(env);
}

void vulkui_float_focus(VulkUIAndroid *a, JNIEnv *env, bool focusable)
{
        if (a->floating.focusable == focusable)
                return;
        a->floating.focusable = focusable;
        a->floating.lift = a->floating.lift_wait = 0;
        place(a, env);
}

float vulkui_float_lift(VulkUIAndroid *a, JNIEnv *env, float covered)
{
        VulkUIFloating *f = &a->floating;
        int32_t lift = clamp((int32_t)covered, 0, f->y - f->lift);

        /* it takes a while until Android measures it again */
        if (f->lift_wait > 0) {
                --f->lift_wait;
                return a->keyboard_height;
        }
        if (lift == 0)
                return covered;
        f->lift += lift;
        f->lift_wait = LIFT_WAIT;
        place(a, env);
        return covered - (float)lift;
}

/* ---- what Android tells: the methods of the listener ---- */

static VulkUIAndroid *window_of(JNIEnv *env, jobject listener)
{
        jclass c = (*env)->GetObjectClass(env, listener);
        jlong a = (*env)->GetLongField(
                env, listener, (*env)->GetFieldID(env, c, "window", "J"));

        return (VulkUIAndroid *)(intptr_t)a;
}

static void push_touch(VulkUIAndroid *a, const VulkUITouch *t)
{
        VulkUITouch *last;

        pthread_mutex_lock(&a->lock);
        last = a->touch_count ? &a->touches[a->touch_count - 1] : NULL;
        /* of a drag, only where the finger is now matters */
        if (last && last->down && !last->pressed && t->down && !t->pressed)
                *last = *t;
        else if (a->touch_count < MAX_TOUCHES)
                a->touches[a->touch_count++] = *t;
        else /* the program is stuck: at least it will not end pressed */
                *last = (VulkUITouch){ .cancelled = true };
        ALooper_wake(a->looper);
        pthread_mutex_unlock(&a->lock);
}

/* returns true if the finger is moving the window, not touching the program */
static bool drag(VulkUIAndroid *a, JNIEnv *env, int32_t action, bool ours,
                 float x, float y, float screen_x, float screen_y)
{
        VulkUIFloating *f = &a->floating;
        bool dragging = f->dragging;
        VulkUIRect r;

        switch (action) {
        case AMOTION_EVENT_ACTION_DOWN:
                pthread_mutex_lock(&a->lock);
                r = a->handle;
                pthread_mutex_unlock(&a->lock);
                f->may_drag = x >= r.x && x < r.x + r.w && y >= r.y &&
                              y < r.y + r.h;
                f->dragging = false;
                f->start_x = screen_x;
                f->start_y = screen_y;
                return false;
        case AMOTION_EVENT_ACTION_MOVE:
                if (!f->may_drag || !ours)
                        return dragging;
                if (!dragging) {
                        int32_t width, height;
                        float density;

                        get_screen(a, env, &width, &height, &density);
                        if (hypotf(screen_x - f->start_x,
                                   screen_y - f->start_y) <= SLOP * density)
                                return false;
                        push_touch(a, &(VulkUITouch){ .cancelled = true });
                        f->dragging = true;
                        f->from_x = f->x;
                        f->from_y = f->y - f->lift;
                        f->lift = 0;
                }
                f->x = f->from_x + (int32_t)(screen_x - f->start_x);
                f->y = f->from_y + (int32_t)(screen_y - f->start_y);
                place(a, env);
                return true;
        case AMOTION_EVENT_ACTION_UP:
        case AMOTION_EVENT_ACTION_CANCEL:
                f->may_drag = f->dragging = false;
                return dragging;
        default:
                return dragging;
        }
}

static jboolean on_touch(JNIEnv *env, jobject listener, jobject view,
                         jobject event)
{
        VulkUIAndroid *a = window_of(env, listener);
        jint action = CALL(Int, event, "getActionMasked", "()I");
        jint finger = CALL(Int, event, "getPointerId", "(I)I", 0);
        float x = CALL(Float, event, "getX", "()F");
        float y = CALL(Float, event, "getY", "()F");
        float screen_x = CALL(Float, event, "getRawX", "()F");
        float screen_y = CALL(Float, event, "getRawY", "()F");
        VulkUITouch t;

        (void)view;
        if (!a)
                return JNI_FALSE;
        if (action == AMOTION_EVENT_ACTION_OUTSIDE) {
                /* who was touched may want the keyboard */
                pthread_mutex_lock(&a->lock);
                if (a->typing) {
                        a->keyboard_closed = true;
                        ALooper_wake(a->looper);
                }
                pthread_mutex_unlock(&a->lock);
                return JNI_FALSE;
        }
        if (!drag(a, env, action, finger == a->finger, x, y, screen_x,
                  screen_y) &&
            vulkui_android_touch(a, action, finger, x, y, &t))
                push_touch(a, &t);
        return JNI_TRUE;
}

static void on_configuration(JNIEnv *env, jobject listener, jobject config)
{
        VulkUIAndroid *a = window_of(env, listener);

        (void)config;
        if (!a)
                return;
        pthread_mutex_lock(&a->lock);
        a->config_changed = true;
        ALooper_wake(a->looper);
        pthread_mutex_unlock(&a->lock);
        place(a, env); /* the screen may be another one */
}

static void on_low_memory(JNIEnv *env, jobject listener)
{
        (void)env;
        (void)listener;
}

/* NULL, with an exception, if it could not */
static jobject make_listener(VulkUIAndroid *a, JNIEnv *env)
{
        static const JNINativeMethod methods[] = {
                { "onTouch",
                  "(Landroid/view/View;Landroid/view/MotionEvent;)Z",
                  (void *)on_touch },
                { "onConfigurationChanged",
                  "(Landroid/content/res/Configuration;)V",
                  (void *)on_configuration },
                { "onLowMemory", "()V", (void *)on_low_memory }
        };
        jobject bytes = (*env)->NewDirectByteBuffer(
                env, (void *)listener_dex, sizeof listener_dex);
        jobject loader = vulkui_jni_make(
                env, "dalvik/system/InMemoryDexClassLoader",
                "(Ljava/nio/ByteBuffer;Ljava/lang/ClassLoader;)V", bytes, NULL);
        jobject listener;
        jclass c;

        if (!loader)
                return NULL;
        c = CALL(Object, loader, "loadClass",
                 "(Ljava/lang/String;)Ljava/lang/Class;",
                 (*env)->NewStringUTF(env, "vulkui.Listener"));
        if ((*env)->ExceptionCheck(env) ||
            (*env)->RegisterNatives(env, c, methods,
                                    sizeof methods / sizeof *methods) != 0)
                return NULL;
        listener = (*env)->AllocObject(env, c);
        if (listener)
                (*env)->SetLongField(env, listener,
                                     (*env)->GetFieldID(env, c, "window", "J"),
                                     (jlong)(intptr_t)a);
        return listener;
}

/* ---- opening and closing ---- */

/* the surface of the TextureView, made by us so that it is ours */
static ANativeWindow *make_surface(VulkUIAndroid *a, JNIEnv *env, jobject view)
{
        jobject texture = vulkui_jni_make(
                env, "android/graphics/SurfaceTexture", "(Z)V", JNI_FALSE);
        jobject surface = vulkui_jni_make(
                env, "android/view/Surface",
                "(Landroid/graphics/SurfaceTexture;)V", texture);

        CALL(Void, view, "setSurfaceTexture",
             "(Landroid/graphics/SurfaceTexture;)V", texture);
        a->floating.surface = (*env)->NewGlobalRef(env, surface);
        return ANativeWindow_fromSurface(env, surface);
}

/* Puts the root in a window that can blur. If it fails, the root goes alone. */
static void make_top(VulkUIAndroid *a, JNIEnv *env)
{
        VulkUIFloating *f = &a->floating;
        jobject dialog, window, back, top;

        f->top = (*env)->NewGlobalRef(env, f->root);
        if (!f->config.blur || a->sdk < SDK_BLUR)
                return;
        dialog = vulkui_jni_make(env, "android/app/Dialog",
                                 "(Landroid/content/Context;I)V", a->context,
                                 THEME_TRANSLUCENT);
        if (vulkui_jni_failed(env) || !dialog)
                return;
        window = CALL(Object, dialog, "getWindow", "()Landroid/view/Window;");
        back = vulkui_jni_make(env, "android/graphics/drawable/GradientDrawable",
                               "()V");
        if (vulkui_jni_failed(env) || !window || !back)
                return;
#define ON_WINDOW(kind, name, type, ...) \
        CALL_AS(kind, "android/view/Window", window, name, type, ##__VA_ARGS__)
        CALL(Void, back, "setColor", "(I)V", 0);
        ON_WINDOW(Void, "setBackgroundDrawable",
                  "(Landroid/graphics/drawable/Drawable;)V", back);
        /* it is not an activity: nothing of the bars goes in it */
        ON_WINDOW(Void, "setDecorFitsSystemWindows", "(Z)V", JNI_FALSE);
        ON_WINDOW(Void, "setStatusBarColor", "(I)V", 0);
        ON_WINDOW(Void, "setNavigationBarColor", "(I)V", 0);
        top = ON_WINDOW(Object, "getDecorView", "()Landroid/view/View;");
        if (vulkui_jni_failed(env) || !top)
                return;
        ON_WINDOW(Void, "setContentView", "(Landroid/view/View;)V", f->root);
        CALL_AS(Void, "android/view/View", top, "setOnTouchListener",
                "(Landroid/view/View$OnTouchListener;)V", f->listener);
#undef ON_WINDOW
        if (vulkui_jni_failed(env)) {
                /* it may already be in the other one */
                jobject parent = CALL(Object, f->root, "getParent",
                                      "()Landroid/view/ViewParent;");

                if (parent)
                        CALL_AS(Void, "android/view/ViewManager", parent,
                                "removeView", "(Landroid/view/View;)V",
                                f->root);
                vulkui_jni_failed(env);
                return;
        }
        (*env)->DeleteGlobalRef(env, f->top);
        f->top = (*env)->NewGlobalRef(env, top);
        f->window = (*env)->NewGlobalRef(env, window);
        f->back = (*env)->NewGlobalRef(env, back);
        pthread_mutex_lock(&a->lock);
        a->can_blur = true;
        pthread_mutex_unlock(&a->lock);
}

static void set_blur(VulkUIAndroid *a, JNIEnv *env)
{
        VulkUIFloating *f = &a->floating;
        int32_t width, height;
        float density;

        if (!f->window)
                return;
        get_screen(a, env, &width, &height, &density);
        CALL(Void, f->back, "setCornerRadius", "(F)V",
             (jdouble)(f->corner * density));
        CALL_AS(Void, "android/view/Window", f->window,
                "setBackgroundBlurRadius", "(I)V",
                (jint)lroundf(f->blur * density));
        vulkui_jni_failed(env);
}

static bool open_window(VulkUIAndroid *a, JNIEnv *env)
{
        VulkUIFloating *f = &a->floating;
        jobject o, view;
        ANativeWindow *window;
        int32_t width, height;
        float density;

        o = make_listener(a, env);
        if (!o)
                return false;
        f->listener = (*env)->NewGlobalRef(env, o);
        o = CALL(Object, a->context, "getSystemService",
                 "(Ljava/lang/String;)Ljava/lang/Object;",
                 (*env)->NewStringUTF(env, "window"));
        f->manager = (*env)->NewGlobalRef(env, o);
        o = vulkui_jni_make(env, "android/view/WindowManager$LayoutParams",
                            "(IIIII)V", 1, 1, TYPE_APPLICATION_OVERLAY, FLAGS,
                            FORMAT_TRANSLUCENT);
        f->params = (*env)->NewGlobalRef(env, o);
        set_param(a, env, "gravity", GRAVITY_TOP_LEFT);
        set_param(a, env, "softInputMode", SOFT_INPUT_ADJUST_NOTHING);

        view = vulkui_jni_make(env, "android/view/TextureView",
                               "(Landroid/content/Context;)V", a->context);
        CALL(Void, view, "setOpaque", "(Z)V",
             f->config.transparent ? JNI_FALSE : JNI_TRUE);
        CALL(Void, view, "setOnTouchListener",
             "(Landroid/view/View$OnTouchListener;)V", f->listener);
        window = make_surface(a, env, view);
        o = vulkui_jni_make(env, "android/widget/FrameLayout",
                            "(Landroid/content/Context;)V", a->context);
        f->root = (*env)->NewGlobalRef(env, o);
        CALL(Void, f->root, "addView", "(Landroid/view/View;)V", view);
        /* the touches outside of the window only get here */
        CALL(Void, f->root, "setOnTouchListener",
             "(Landroid/view/View$OnTouchListener;)V", f->listener);
        make_top(a, env);

        get_screen(a, env, &width, &height, &density);
        f->x = (int32_t)(f->config.x * density);
        f->y = (int32_t)(f->config.y * density);
        place(a, env);
        CALL_AS(Void, "android/view/ViewManager", f->manager, "addView",
                "(Landroid/view/View;Landroid/view/ViewGroup$LayoutParams;)V",
                f->top, f->params);
        if (!(*env)->ExceptionCheck(env)) {
                f->added = true;
                CALL(Void, a->context, "registerComponentCallbacks",
                     "(Landroid/content/ComponentCallbacks;)V", f->listener);
                set_blur(a, env);
        }
        /* even if it failed: close_window() lets go of it */
        pthread_mutex_lock(&a->lock);
        a->wanted_window = window;
        ALooper_wake(a->looper);
        pthread_mutex_unlock(&a->lock);
        return f->added;
}

/* the thread already ended */
static void close_window(VulkUIAndroid *a, JNIEnv *env)
{
        VulkUIFloating *f = &a->floating;
        jobject refs[] = { f->manager,  f->root,    f->params,
                           f->listener, f->surface, f->top,
                           f->window,   f->back,    a->assets_owner,
                           a->context };
        size_t i;

        vulkui_windows_lock();
        vulkui_windows_remove(a);
        vulkui_windows_unlock();
        pthread_join(a->thread, NULL);

        if (f->added) {
                CALL(Void, a->context, "unregisterComponentCallbacks",
                     "(Landroid/content/ComponentCallbacks;)V", f->listener);
                CALL_AS(Void, "android/view/WindowManager", f->manager,
                        "removeViewImmediate", "(Landroid/view/View;)V",
                        f->top);
                vulkui_jni_failed(env);
        }
        if (f->listener) { /* a touch may still be on its way */
                jclass c = (*env)->GetObjectClass(env, f->listener);

                (*env)->SetLongField(env, f->listener,
                                     (*env)->GetFieldID(env, c, "window", "J"),
                                     0);
        }
        if (a->wanted_window)
                ANativeWindow_release(a->wanted_window);
        if (f->surface)
                CALL(Void, f->surface, "release", "()V");
        vulkui_keyboard_close(a);
        for (i = 0; i < sizeof refs / sizeof *refs; ++i)
                if (refs[i])
                        (*env)->DeleteGlobalRef(env, refs[i]);
        vulkui_wake_all(&a->app); /* they may show if it is open */
        vulkui_android_free(a);
}

bool vulkui_float_update(VulkUIAndroid *a, JNIEnv *env)
{
        VulkUIFloating *f = &a->floating;
        bool finished, quit, move, size, blur;

        pthread_mutex_lock(&a->lock);
        finished = a->finished;
        quit = a->quit;
        move = a->want_move;
        size = a->want_size;
        blur = a->want_blur;
        a->want_move = a->want_size = a->want_blur = false;
        f->blur = a->want_radius;
        f->corner = a->want_corner;
        if (move) {
                f->config.x = a->want_x;
                f->config.y = a->want_y;
        }
        if (size) {
                f->config.width = a->want_width;
                f->config.height = a->want_height;
        }
        pthread_mutex_unlock(&a->lock);

        if (finished) {
                close_window(a, env);
                return false;
        }
        if (!f->listener && !quit) {
                if (!open_window(a, env)) {
                        vulkui_jni_failed(env);
                        vulkui_os_log(&a->app, "Could not open a window that "
                                               "floats");
                        vulkui_quit(&a->app);
                }
        } else if (f->added && (move || size)) {
                if (move) {
                        int32_t width, height;
                        float density;

                        get_screen(a, env, &width, &height, &density);
                        f->x = (int32_t)(f->config.x * density);
                        f->y = (int32_t)(f->config.y * density);
                }
                place(a, env);
        }
        if (f->added && blur)
                set_blur(a, env);
        return true;
}

/* ---- for the program, on any thread of it ---- */

static bool may_float(VulkUIAndroid *a, JNIEnv *env)
{
        jclass c = (*env)->FindClass(env, "android/provider/Settings");

        return (*env)->CallStaticBooleanMethod(
                env, c,
                (*env)->GetStaticMethodID(env, c, "canDrawOverlays",
                                          "(Landroid/content/Context;)Z"),
                a->context);
}

bool vulkui_window_allowed(VulkUIApp *app)
{
        VulkUIAndroid *a = (VulkUIAndroid *)app;
        JNIEnv *env = vulkui_android_env(a);
        bool yes;

        (*env)->PushLocalFrame(env, 8);
        yes = may_float(a, env);
        (*env)->PopLocalFrame(env, NULL);
        return yes;
}

static void start_activity(VulkUIAndroid *a, JNIEnv *env, jobject intent)
{
        if (intent) {
                CALL(Object, intent, "addFlags",
                     "(I)Landroid/content/Intent;", FLAG_ACTIVITY_NEW_TASK);
                CALL(Void, a->context, "startActivity",
                     "(Landroid/content/Intent;)V", intent);
        }
        vulkui_jni_failed(env);
}

void vulkui_window_ask(VulkUIApp *app)
{
        VulkUIAndroid *a = (VulkUIAndroid *)app;
        JNIEnv *env = vulkui_android_env(a);
        jobject package, uri;
        jclass c;

        (*env)->PushLocalFrame(env, 16);
        package = CALL(Object, a->context, "getPackageName",
                       "()Ljava/lang/String;");
        c = (*env)->FindClass(env, "android/net/Uri");
        uri = (*env)->CallStaticObjectMethod(
                env, c,
                (*env)->GetStaticMethodID(
                        env, c, "fromParts",
                        "(Ljava/lang/String;Ljava/lang/String;"
                        "Ljava/lang/String;)Landroid/net/Uri;"),
                (*env)->NewStringUTF(env, "package"), package, NULL);
        start_activity(
                a, env,
                vulkui_jni_make(
                        env, "android/content/Intent",
                        "(Ljava/lang/String;Landroid/net/Uri;)V",
                        (*env)->NewStringUTF(
                                env, "android.settings.action.MANAGE_OVERLAY_"
                                     "PERMISSION"),
                        uri));
        (*env)->PopLocalFrame(env, NULL);
}

void vulkui_show_main(VulkUIApp *app)
{
        VulkUIAndroid *a = (VulkUIAndroid *)app;
        JNIEnv *env = vulkui_android_env(a);
        jobject package, manager;

        (*env)->PushLocalFrame(env, 16);
        package = CALL(Object, a->context, "getPackageName",
                       "()Ljava/lang/String;");
        manager = CALL(Object, a->context, "getPackageManager",
                       "()Landroid/content/pm/PackageManager;");
        start_activity(a, env,
                       CALL_AS(Object, "android/content/pm/PackageManager",
                               manager, "getLaunchIntentForPackage",
                               "(Ljava/lang/String;)Landroid/content/Intent;",
                               package));
        (*env)->PopLocalFrame(env, NULL);
}

/* with the lock of the windows */
static bool open_float(VulkUIAndroid *from, JNIEnv *env, VulkUIID id,
                       const VulkUIWindow *config)
{
        VulkUIAndroid *a = calloc(1, sizeof *a);
        jobject assets;

        if (!a)
                return false;
        a->vm = from->vm;
        a->env = from->env;
        a->sdk = from->sdk;
        a->id = id;
        a->main_looper = from->main_looper;
        ALooper_acquire(a->main_looper);
        a->floating.config = *config;
        a->context = (*env)->NewGlobalRef(
                env, CALL(Object, from->context, "getApplicationContext",
                          "()Landroid/content/Context;"));
        assets = CALL(Object, a->context, "getAssets",
                      "()Landroid/content/res/AssetManager;");
        a->assets_owner = (*env)->NewGlobalRef(env, assets);
        a->assets = AAssetManager_fromJava(env, assets);
        if (vulkui_keyboard_open(a)) {
                if (vulkui_android_start(a)) {
                        vulkui_windows_add(a);
                        pthread_mutex_lock(&a->lock);
                        vulkui_keyboard_wake(a); /* to open_window() */
                        pthread_mutex_unlock(&a->lock);
                        return true;
                }
                vulkui_keyboard_close(a);
        }
        (*env)->DeleteGlobalRef(env, a->assets_owner);
        (*env)->DeleteGlobalRef(env, a->context);
        ALooper_release(a->main_looper);
        free(a);
        return false;
}

bool vulkui_window_open(VulkUIApp *app, VulkUIID id, const VulkUIWindow *config)
{
        VulkUIAndroid *from = (VulkUIAndroid *)app;
        JNIEnv *env = vulkui_android_env(from);
        bool ok;

        (*env)->PushLocalFrame(env, 16);
        vulkui_windows_lock();
        ok = vulkui_windows_find(id) != NULL ||
             (may_float(from, env) && open_float(from, env, id, config));
        vulkui_windows_unlock();
        (*env)->PopLocalFrame(env, NULL);
        return ok;
}

bool vulkui_window_is_open(VulkUIApp *app, VulkUIID id)
{
        bool open;

        (void)app;
        vulkui_windows_lock();
        open = vulkui_windows_find(id) != NULL;
        vulkui_windows_unlock();
        return open;
}

void vulkui_window_close(VulkUIApp *app, VulkUIID id)
{
        VulkUIAndroid *a;

        (void)app;
        vulkui_windows_lock();
        a = vulkui_windows_find(id);
        if (a) {
                pthread_mutex_lock(&a->lock);
                a->quit = true;
                ALooper_wake(a->looper);
                pthread_mutex_unlock(&a->lock);
        }
        vulkui_windows_unlock();
}

void vulkui_window_handle(VulkUIApp *app, VulkUIRect r)
{
        VulkUIAndroid *a = (VulkUIAndroid *)app;

        pthread_mutex_lock(&a->lock);
        a->handle = r;
        pthread_mutex_unlock(&a->lock);
}

void vulkui_window_move(VulkUIApp *app, float x, float y)
{
        VulkUIAndroid *a = (VulkUIAndroid *)app;

        if (a->activity)
                return;
        pthread_mutex_lock(&a->lock);
        a->want_move = true;
        a->want_x = x;
        a->want_y = y;
        vulkui_keyboard_wake(a);
        pthread_mutex_unlock(&a->lock);
}

void vulkui_window_resize(VulkUIApp *app, float width, float height)
{
        VulkUIAndroid *a = (VulkUIAndroid *)app;

        if (a->activity)
                return;
        pthread_mutex_lock(&a->lock);
        a->want_size = true;
        a->want_width = width;
        a->want_height = height;
        vulkui_keyboard_wake(a);
        pthread_mutex_unlock(&a->lock);
}

bool vulkui_window_blur(VulkUIApp *app, float radius, float corner)
{
        VulkUIAndroid *a = (VulkUIAndroid *)app;
        JNIEnv *env;
        jobject manager;
        bool on;

        pthread_mutex_lock(&a->lock);
        on = a->can_blur;
        if (a->want_radius != radius || a->want_corner != corner) {
                a->want_radius = radius;
                a->want_corner = corner;
                a->want_blur = true;
                if (!a->activity)
                        vulkui_keyboard_wake(a);
        }
        pthread_mutex_unlock(&a->lock);
        if (!on || radius <= 0)
                return false;

        /* the user may change it at any time */
        env = vulkui_android_env(a);
        (*env)->PushLocalFrame(env, 16);
        manager = vulkui_jni_service(env, a->context, "window");
        on = CALL_AS(Boolean, "android/view/WindowManager", manager,
                     "isCrossWindowBlurEnabled", "()Z");
        if (vulkui_jni_failed(env))
                on = false;
        (*env)->PopLocalFrame(env, NULL);
        return on;
}
