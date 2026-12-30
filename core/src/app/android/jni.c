/* SPDX-License-Identifier: GPL-3.0-only */
#include "jni.h"

#include <stdarg.h>
#include <stdint.h>
#include <string.h>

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

jobject vulkui_jni_service(JNIEnv *env, jobject context, const char *name)
{
        jstring s = (*env)->NewStringUTF(env, name);
        jobject service = CALL(Object, context, "getSystemService",
                               "(Ljava/lang/String;)Ljava/lang/Object;", s);

        (*env)->DeleteLocalRef(env, s);
        return service;
}

size_t vulkui_to_utf16(const char *s, jchar *out)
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

size_t vulkui_to_utf8(const jchar *s, size_t n, char *out, size_t cap,
                      size_t *cursor)
{
        size_t i = 0, k = 0, at = 0;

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
                if (k + size >= cap)
                        break;
                memcpy(out + k, b, size);
                k += size;
                if (cursor && i <= *cursor)
                        at = k;
        }
        out[k] = '\0';
        if (cursor)
                *cursor = at;
        return k;
}
