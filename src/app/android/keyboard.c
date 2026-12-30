/* SPDX-License-Identifier: GPL-3.0-only */
/* The keyboard of the system.
 *
 * Android only gives it to a view that edits text, so there is an EditText that
 * nobody sees: the window belongs to Vulkan, and views do not draw on it. It
 * takes care of suggestions, corrections and accents. Only classes of Android
 * are used, through JNI, so the program needs no Java.
 *
 * To know what was typed without a Java class to listen to it, the main thread
 * looks at the EditText 60 times a second, but only while it is in use. */
#include <stdlib.h>
#include <string.h>
#include <sys/timerfd.h>
#include <unistd.h>

#include "android.h"

#define INTERVAL_NS 16000000
#define WAIT_TO_CLOSE 60 /* times */

/* android.text.InputType, android.view.inputmethod.EditorInfo */
#define TYPE_TEXT 0x1
#define TYPE_CAP_SENTENCES 0x4000
#define TYPE_CAP_CHARACTERS 0x1000
#define TYPE_NO_SUGGESTIONS 0x80000
#define TYPE_VISIBLE_PASSWORD 0x90 /* some keyboards only obey this one */
#define IME_DONE_NO_FULLSCREEN (6 | 0x2000000 | 0x10000000)
#define WINDOW_INSETS_TYPE_IME 8

/* ---- UTF-8 and UTF-16: JNI's own functions are for another UTF-8 ---- */

static size_t to_utf16(const char *s, jchar *out)
{
        const unsigned char *p = (const unsigned char *)s;
        size_t n = 0;

        while (*p) {
                uint32_t c = *p++;
                int more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;

                c &= more == 3 ? 0x07 : more == 2 ? 0x0F : more ? 0x1F : 0x7F;
                while (more-- > 0 && (*p & 0xC0) == 0x80)
                        c = c << 6 | (*p++ & 0x3F);
                if (c >= 0x10000) {
                        out[n++] = (jchar)(0xD800 + ((c - 0x10000) >> 10));
                        c = 0xDC00 + ((c - 0x10000) & 0x3FF);
                }
                out[n++] = (jchar)c;
        }
        return n;
}

/* stops before what does not fit; cursor: from UTF-16 units to bytes */
static void to_utf8(const jchar *s, size_t n, size_t cursor, VulkUITyped *out)
{
        size_t i = 0, k = 0;

        out->cursor = 0;
        while (i < n) {
                uint32_t c = s[i++];
                char b[4];
                size_t size, j;

                if (c >= 0xD800 && c < 0xDC00 && i < n)
                        c = 0x10000 + ((c - 0xD800) << 10) + (s[i++] - 0xDC00);
                size = c < 0x80 ? 1 : c < 0x800 ? 2 : c < 0x10000 ? 3 : 4;
                for (j = size; j-- > 1; c >>= 6)
                        b[j] = (char)(0x80 | (c & 0x3F));
                b[0] = (char)(size == 1 ? c : (0xF00 >> size & 0xFF) | c);
                if (k + size >= sizeof out->text)
                        break;
                memcpy(out->text + k, b, size);
                k += size;
                if (i <= cursor)
                        out->cursor = k;
        }
        out->text[k] = '\0';
}

/* ---- JNI ---- */

static jobject input_manager(VulkUIAndroid *a, JNIEnv *env)
{
        jstring name = (*env)->NewStringUTF(env, "input_method");

        return CALL(Object, a->context, "getSystemService",
                    "(Ljava/lang/String;)Ljava/lang/Object;", name);
}

/* ---- the EditText ---- */

static void create_edit(VulkUIAndroid *a, JNIEnv *env)
{
        jobject edit = vulkui_jni_make(env, "android/widget/EditText",
                                       "(Landroid/content/Context;)V",
                                       a->context);
        /* at the top, so that Android has no reason to move the window */
        jobject size = vulkui_jni_make(
                env, "android/view/ViewGroup$LayoutParams", "(II)V", -1, -2);

        CALL(Void, edit, "setSingleLine", "()V");
        CALL(Void, edit, "setImeOptions", "(I)V", IME_DONE_NO_FULLSCREEN);
        CALL(Void, edit, "setSaveEnabled", "(Z)V", JNI_FALSE);
        if (a->activity) {
                CALL(Void, a->context, "addContentView",
                     "(Landroid/view/View;Landroid/view/ViewGroup$LayoutParams;)V",
                     edit, size);
        } else { /* behind, where a transparent window would show it */
                CALL(Void, edit, "setAlpha", "(F)V", 0.0);
                CALL(Void, a->floating.root, "addView",
                     "(Landroid/view/View;ILandroid/view/ViewGroup$LayoutParams;)V",
                     edit, 0, size);
        }
        a->edit = (*env)->NewGlobalRef(env, edit);
}

static void limit_length(VulkUIAndroid *a, JNIEnv *env, size_t max)
{
        jclass type = (*env)->FindClass(env, "android/text/InputFilter");
        jobject limit = vulkui_jni_make(
                env, "android/text/InputFilter$LengthFilter", "(I)V",
                (jint)max);
        jobjectArray filters = (*env)->NewObjectArray(env, 1, type, limit);

        CALL(Void, a->edit, "setFilters", "([Landroid/text/InputFilter;)V",
             filters);
}

static void set_text(VulkUIAndroid *a, JNIEnv *env, const VulkUITyped *t)
{
        static jchar units[VULKUI_TEXT_MAX];
        VulkUITyped before = *t;
        jstring text;
        jint length;
        size_t cursor;

        before.text[t->cursor] = '\0';
        cursor = to_utf16(before.text, units);
        text = (*env)->NewString(env, units, (jsize)to_utf16(t->text, units));
        CALL(Void, a->edit, "setText", "(Ljava/lang/CharSequence;)V", text);
        /* the filter may have cut it */
        length = CALL(Int, a->edit, "length", "()I");
        CALL(Void, a->edit, "setSelection", "(I)V",
             (jint)cursor < length ? (jint)cursor : length);
}

static void get_text(VulkUIAndroid *a, JNIEnv *env, VulkUITyped *out)
{
        jobject text =
                CALL(Object, a->edit, "getText", "()Landroid/text/Editable;");
        jstring s = CALL(Object, text, "toString", "()Ljava/lang/String;");
        jint cursor = CALL(Int, a->edit, "getSelectionEnd", "()I");
        const jchar *units = (*env)->GetStringChars(env, s, NULL);

        to_utf8(units, (size_t)(*env)->GetStringLength(env, s),
                cursor > 0 ? (size_t)cursor : 0, out);
        (*env)->ReleaseStringChars(env, s, units);
}

static bool show(VulkUIAndroid *a, JNIEnv *env)
{
        return CALL(Boolean, input_manager(a, env), "showSoftInput",
                    "(Landroid/view/View;I)Z", a->edit, 0);
}

static void hide(VulkUIAndroid *a, JNIEnv *env)
{
        jobject token = CALL(Object, a->edit, "getWindowToken",
                             "()Landroid/os/IBinder;");

        CALL(Boolean, input_manager(a, env), "hideSoftInputFromWindow",
             "(Landroid/os/IBinder;I)Z", token, 0);
        /* it is the only view that takes the focus, so clearFocus() gives it
         * back, and Android opens the keyboard when the window returns */
        CALL(Void, a->edit, "setFocusable", "(Z)V", JNI_FALSE);
}

/* False if this Android does not tell (before 11). */
static bool keyboard_state(VulkUIAndroid *a, JNIEnv *env, bool *visible,
                           float *height)
{
        jobject insets, ime;
        jclass c;

        if (a->sdk < 30)
                return false;
        insets = CALL(Object, a->edit, "getRootWindowInsets",
                      "()Landroid/view/WindowInsets;");
        if (!insets)
                return false;
        *visible = CALL(Boolean, insets, "isVisible", "(I)Z",
                        WINDOW_INSETS_TYPE_IME);
        ime = CALL(Object, insets, "getInsets", "(I)Landroid/graphics/Insets;",
                   WINDOW_INSETS_TYPE_IME);
        c = (*env)->GetObjectClass(env, ime);
        *height = (float)(*env)->GetIntField(
                env, ime, (*env)->GetFieldID(env, c, "bottom", "I"));
        return true;
}

/* ---- the main thread ---- */

static void set_timer(VulkUIAndroid *a, bool on)
{
        struct itimerspec t = { 0 };

        if (on) {
                t.it_value.tv_nsec = 1;
                t.it_interval.tv_nsec = INTERVAL_NS;
        }
        timerfd_settime(a->timer, 0, &t, NULL);
}

void vulkui_keyboard_window_returned(VulkUIAndroid *a)
{
        a->waited = 0;
        set_timer(a, true);
}

void vulkui_keyboard_wake(VulkUIAndroid *a)
{
        set_timer(a, true);
}

static void start_typing(VulkUIAndroid *a, JNIEnv *env, const VulkUITyped *t,
                         VulkUIInput input, size_t max)
{
        if (!a->edit)
                create_edit(a, env);
        if (!a->typing || input != a->input) {
                CALL(Void, a->edit, "setInputType", "(I)V",
                     input == VULKUI_INPUT_CODE ?
                             TYPE_TEXT | TYPE_CAP_CHARACTERS |
                                     TYPE_NO_SUGGESTIONS |
                                     TYPE_VISIBLE_PASSWORD :
                             TYPE_TEXT | TYPE_CAP_SENTENCES);
                a->input = input;
        }
        if (!a->typing)
                a->was_visible = false;
        limit_length(a, env, max);
        set_text(a, env, t);
        get_text(a, env, &a->last);
        CALL(Void, a->edit, "setFocusableInTouchMode", "(Z)V", JNI_TRUE);
        CALL(Boolean, a->edit, "requestFocus", "()Z");
        if (!a->activity)
                vulkui_float_focus(a, env, true);
        a->typing = true;
        a->keyboard_asked = false;
        a->waited = 0;
}

/* looks at the EditText and tells the program what changed */
static void look(VulkUIAndroid *a, JNIEnv *env)
{
        static VulkUITyped now;
        bool visible = false, news = false, known;
        float height = 0;

        /* it is refused until the window notices the focus */
        if (a->typing && !a->keyboard_asked)
                a->keyboard_asked = show(a, env);
        if (a->typing)
                get_text(a, env, &now);
        known = keyboard_state(a, env, &visible, &height);
        if (visible && !a->typing)
                hide(a, env); /* it was refused while another app was open */
        if (known && a->typing && !a->activity)
                height = vulkui_float_lift(a, env, height);

        pthread_mutex_lock(&a->lock);
        /* if the program asked for another text, this one is old */
        if (a->typing && a->want_keyboard && a->want_revision == a->revision &&
            (now.cursor != a->last.cursor ||
             strcmp(now.text, a->last.text) != 0)) {
                a->typed = a->last = now;
                a->typed_changed = news = true;
        }
        if (known && height != a->keyboard_height) {
                a->keyboard_height = height;
                news = true;
        }
        if (a->typing && a->was_visible && !visible) {
                a->keyboard_closed = news = true;
                a->was_visible = false;
        }
        if (visible)
                a->was_visible = true;
        if (news)
                ALooper_wake(a->looper);
        /* after closing, waits a little to see if it did */
        if (!a->typing && !a->want_keyboard && !a->want_back &&
            !a->want_move && !a->want_size && !a->finished &&
            ++a->waited > WAIT_TO_CLOSE)
                set_timer(a, false);
        pthread_mutex_unlock(&a->lock);
}

static int on_timer(int fd, int events, void *data)
{
        static VulkUITyped want;
        VulkUIAndroid *a = data;
        JNIEnv *env = a->env;
        uint64_t times;
        uint32_t revision;
        bool back, keyboard;
        VulkUIInput input;
        size_t max;

        (void)events;
        if (read(fd, &times, sizeof times) < 0)
                return 1;
        pthread_mutex_lock(&a->lock);
        back = a->want_back;
        a->want_back = false;
        keyboard = a->want_keyboard;
        want = a->want;
        input = a->want_input;
        max = a->want_max;
        revision = a->want_revision;
        /* here, not to lose what is asked from now on */
        if (!a->edit)
                set_timer(a, false);
        pthread_mutex_unlock(&a->lock);

        (*env)->PushLocalFrame(env, 64);
        if (!a->activity && !vulkui_float_update(a, env)) {
                (*env)->PopLocalFrame(env, NULL);
                return 0;
        }
        if (!a->activity && !a->floating.added)
                keyboard = false;
        if (back)
                CALL(Void, a->context, "onBackPressed", "()V");
        if (keyboard && (!a->typing || revision != a->revision)) {
                a->revision = revision;
                start_typing(a, env, &want, input, max);
                set_timer(a, true);
        } else if (!keyboard && a->typing) {
                hide(a, env);
                if (!a->activity)
                        vulkui_float_focus(a, env, false);
                a->typing = false;
                a->waited = 0;
        }
        if (a->edit)
                look(a, env);
        vulkui_jni_failed(env);
        (*env)->PopLocalFrame(env, NULL);
        return 1;
}

bool vulkui_keyboard_open(VulkUIAndroid *a)
{
        a->timer = timerfd_create(CLOCK_MONOTONIC, TFD_CLOEXEC | TFD_NONBLOCK);
        return a->timer >= 0 &&
               ALooper_addFd(a->main_looper, a->timer,
                             ALOOPER_POLL_CALLBACK, ALOOPER_EVENT_INPUT,
                             on_timer, a) == 1;
}

void vulkui_keyboard_close(VulkUIAndroid *a)
{
        JNIEnv *env = a->env;

        ALooper_removeFd(a->main_looper, a->timer);
        close(a->timer);
        if (a->edit)
                (*env)->DeleteGlobalRef(env, a->edit);
}

/* ---- copying ---- */

void vulkui_copy(VulkUIApp *app, const char *text)
{
        VulkUIAndroid *a = (VulkUIAndroid *)app;
        JNIEnv *env = vulkui_android_env(a);
        jchar *units = malloc((strlen(text) + 1) * sizeof *units);
        jobject manager, clip;
        jstring name, s;
        size_t length;
        jclass c;

        if (!units)
                return;
        if ((*env)->PushLocalFrame(env, 16) != 0) {
                free(units);
                return;
        }
        length = to_utf16(text, units);
        s = (*env)->NewString(env, units, (jsize)length);
        free(units);
        name = (*env)->NewStringUTF(env, "clipboard");
        manager = CALL(Object, a->context, "getSystemService",
                       "(Ljava/lang/String;)Ljava/lang/Object;", name);
        c = (*env)->FindClass(env, "android/content/ClipData");
        clip = (*env)->CallStaticObjectMethod(
                env, c,
                (*env)->GetStaticMethodID(
                        env, c, "newPlainText",
                        "(Ljava/lang/CharSequence;Ljava/lang/CharSequence;)"
                        "Landroid/content/ClipData;"),
                s, s);
        if (!vulkui_jni_failed(env) && manager)
                CALL(Void, manager, "setPrimaryClip",
                     "(Landroid/content/ClipData;)V", clip);
        vulkui_jni_failed(env);
        (*env)->PopLocalFrame(env, NULL);
}
