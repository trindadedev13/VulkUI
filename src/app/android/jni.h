/* SPDX-License-Identifier: GPL-3.0-only */
/* Shorter ways to call Java from C, and to exchange texts with it. */
#ifndef VULKUI_JNI_H
#define VULKUI_JNI_H

#include <jni.h>
#include <stddef.h>

jmethodID vulkui_jni_method(JNIEnv *, jobject, const char *name,
                            const char *type);
/* new class(...) */
jobject vulkui_jni_make(JNIEnv *, const char *class, const char *type, ...);
/* context.getSystemService(name) */
jobject vulkui_jni_service(JNIEnv *, jobject context, const char *name);

/* Both need a variable called env. */
#define CALL(kind, o, name, type, ...) \
        (*env)->Call##kind##Method(    \
                env, o, vulkui_jni_method(env, o, name, type), ##__VA_ARGS__)

/* UTF-8 and UTF-16: JNI's own functions are for another UTF-8. */

/* out needs room for as many units as there are bytes in s */
size_t vulkui_to_utf16(const char *s, jchar *out);
/* Stops before what does not fit. *cursor goes from units to bytes; it may be
 * NULL. Returns the length. */
size_t vulkui_to_utf8(const jchar *s, size_t n, char *out, size_t cap,
                      size_t *cursor);

#endif
