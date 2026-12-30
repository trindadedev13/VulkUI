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

char *vulkui_os_paste(VulkUIApp *app)
{
        VulkUIAndroid *a = (VulkUIAndroid *)app;
        JNIEnv *env = vulkui_android_env(a);
        jobject manager, clip;
        jstring s;
        char *text;

        if ((*env)->PushLocalFrame(env, 16) != 0)
                return NULL;
        manager = vulkui_jni_service(env, a->context, "clipboard");
        clip = CALL(Object, manager, "getPrimaryClip",
                    "()Landroid/content/ClipData;");
        s = vulkui_jni_failed(env) ? NULL : first_text(env, a->context, clip);
        text = s ? copy_of(env, s) : NULL;
        vulkui_jni_failed(env);
        (*env)->PopLocalFrame(env, NULL);
        return text;
}

void vulkui_copy(VulkUIApp *app, const char *text)
{
        VulkUIAndroid *a = (VulkUIAndroid *)app;
        JNIEnv *env = vulkui_android_env(a);
        jchar *units = malloc((strlen(text) + 1) * sizeof *units);
        jobject manager, clip;
        jstring s;
        jclass c;

        if (!units)
                return;
        if ((*env)->PushLocalFrame(env, 16) != 0) {
                free(units);
                return;
        }
        s = (*env)->NewString(env, units, (jsize)vulkui_to_utf16(text, units));
        free(units);
        manager = vulkui_jni_service(env, a->context, "clipboard");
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
