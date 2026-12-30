/* SPDX-License-Identifier: GPL-3.0-only */
#include "jni.h"

#include <stdarg.h>

jmethodID vulkui_jni_method(JNIEnv *env, jobject o, const char *name,
                            const char *type)
{
        jclass c = (*env)->GetObjectClass(env, o);
        jmethodID m = (*env)->GetMethodID(env, c, name, type);

        (*env)->DeleteLocalRef(env, c);
        return m;
}

jmethodID vulkui_jni_method_of(JNIEnv *env, const char *class,
                               const char *name, const char *type)
{
        jclass c = (*env)->FindClass(env, class);
        jmethodID m = (*env)->GetMethodID(env, c, name, type);

        (*env)->DeleteLocalRef(env, c);
        return m;
}

jobject vulkui_jni_make(JNIEnv *env, const char *class, const char *type, ...)
{
        jclass c = (*env)->FindClass(env, class);
        va_list args;
        jobject o;

        va_start(args, type);
        o = (*env)->NewObjectV(
                env, c, (*env)->GetMethodID(env, c, "<init>", type), args);
        va_end(args);
        (*env)->DeleteLocalRef(env, c);
        return o;
}

bool vulkui_jni_failed(JNIEnv *env)
{
        if (!(*env)->ExceptionCheck(env))
                return false;
        (*env)->ExceptionDescribe(env);
        (*env)->ExceptionClear(env);
        return true;
}
