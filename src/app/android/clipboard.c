/* SPDX-License-Identifier: GPL-3.0-only */
/* On the thread of the program: ClipboardManager can be used from any one. */
#include <stdlib.h>
#include <string.h>

#include "android.h"
#include "jni.h"

/* NULL if there is no text there */
static jstring first_text(JNIEnv *env, jobject context, jobject clip)
{
        jobject item, text;

        if (!clip || CALL(Int, clip, "getItemCount", "()I") <= 0)
                return NULL;
        item = CALL(Object, clip, "getItemAt",
                    "(I)Landroid/content/ClipData$Item;", 0);
        text = CALL(Object, item, "coerceToText",
                    "(Landroid/content/Context;)Ljava/lang/CharSequence;",
                    context);
        return text ? CALL(Object, text, "toString", "()Ljava/lang/String;") :
                      NULL;
}

static char *copy_of(JNIEnv *env, jstring s)
{
        size_t n = (size_t)(*env)->GetStringLength(env, s);
        const jchar *units = (*env)->GetStringChars(env, s, NULL);
        char *out = units ? malloc(n * 3 + 1) : NULL;

        if (out)
                vulkui_to_utf8(units, n, out, n * 3 + 1, NULL);
        if (units)
                (*env)->ReleaseStringChars(env, s, units);
        return out;
}

/* attached to this thread by vulkui_android_thread() */
static JNIEnv *begin(VulkUIAndroid *a)
{
        JNIEnv *env = NULL;

        (*a->activity->vm)
                ->GetEnv(a->activity->vm, (void **)&env, JNI_VERSION_1_6);
        (*env)->PushLocalFrame(env, 16);
        return env;
}

static void end(JNIEnv *env)
{
        if ((*env)->ExceptionCheck(env)) {
                (*env)->ExceptionDescribe(env);
                (*env)->ExceptionClear(env);
        }
        (*env)->PopLocalFrame(env, NULL);
}

char *vulkui_os_paste(void *app)
{
        VulkUIAndroid *a = app;
        JNIEnv *env = begin(a);
        jobject context = a->activity->clazz;
        jobject manager = vulkui_jni_service(env, context, "clipboard");
        jobject clip = CALL(Object, manager, "getPrimaryClip",
                            "()Landroid/content/ClipData;");
        jstring s = first_text(env, context, clip);
        char *text = s ? copy_of(env, s) : NULL;

        end(env);
        return text;
}

void vulkui_os_copy(void *app, const char *text)
{
        VulkUIAndroid *a = app;
        jchar *units = malloc((strlen(text) + 1) * sizeof *units);
        JNIEnv *env = begin(a);
        jobject manager, clip;
        jstring s, label;
        jclass c;

        if (units) {
                s = (*env)->NewString(env, units,
                                      (jsize)vulkui_to_utf16(text, units));
                label = (*env)->NewStringUTF(env, "text");
                c = (*env)->FindClass(env, "android/content/ClipData");
                clip = (*env)->CallStaticObjectMethod(
                        env, c,
                        (*env)->GetStaticMethodID(
                                env, c, "newPlainText",
                                "(Ljava/lang/CharSequence;Ljava/lang/"
                                "CharSequence;)Landroid/content/ClipData;"),
                        label, s);
                manager = vulkui_jni_service(env, a->activity->clazz,
                                             "clipboard");
                CALL(Void, manager, "setPrimaryClip",
                     "(Landroid/content/ClipData;)V", clip);
        }
        end(env);
        free(units);
}
