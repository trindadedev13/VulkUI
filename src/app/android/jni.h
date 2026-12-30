/* SPDX-License-Identifier: GPL-3.0-only */
/* Calls to the classes of Android. They leave local references: whoever starts
 * uses PushLocalFrame(). */
#ifndef VULKUI_JNI_H
#define VULKUI_JNI_H

#include <jni.h>
#include <stdbool.h>

jmethodID vulkui_jni_method(JNIEnv *, jobject, const char *name,
                            const char *type);
jmethodID vulkui_jni_method_of(JNIEnv *, const char *class, const char *name,
                               const char *type);
/* new class(...); NULL if there was an exception */
jobject vulkui_jni_make(JNIEnv *, const char *class, const char *type, ...);
/* forgets the exception, if any, after writing it in the log */
bool vulkui_jni_failed(JNIEnv *);

/* they need a variable called env */
#define CALL(kind, o, name, type, ...)                                       \
        (*env)->Call##kind##Method(env, o,                                   \
                                   vulkui_jni_method(env, o, name, type),    \
                                   ##__VA_ARGS__)
/* when the real class of the object is one that Android hides */
#define CALL_AS(kind, class, o, name, type, ...)                             \
        (*env)->Call##kind##Method(                                          \
                env, o, vulkui_jni_method_of(env, class, name, type),        \
                ##__VA_ARGS__)

#endif
