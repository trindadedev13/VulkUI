/* SPDX-License-Identifier: GPL-3.0-only */
/* Calls to the classes of Android, and texts for them. They leave local
 * references: whoever starts uses PushLocalFrame(). */
#ifndef VULKUI_JNI_H
#define VULKUI_JNI_H

#include <jni.h>
#include <stdbool.h>
#include <stddef.h>

jmethodID vulkui_jni_method(JNIEnv *, jobject, const char *name,
                            const char *type);
jmethodID vulkui_jni_method_of(JNIEnv *, const char *class, const char *name,
                               const char *type);
/* new class(...); NULL if there was an exception */
jobject vulkui_jni_make(JNIEnv *, const char *class, const char *type, ...);
/* context.getSystemService(name) */
jobject vulkui_jni_service(JNIEnv *, jobject context, const char *name);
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

/* UTF-8 and UTF-16: JNI's own functions are for another UTF-8. */

/* out needs room for as many units as there are bytes in s */
size_t vulkui_to_utf16(const char *s, jchar *out);
/* Stops before what does not fit. *cursor goes from units to bytes; it may be
 * NULL. Returns the length. */
size_t vulkui_to_utf8(const jchar *s, size_t n, char *out, size_t cap,
                      size_t *cursor);

#endif
