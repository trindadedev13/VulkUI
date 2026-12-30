/* SPDX-License-Identifier: GPL-3.0-only */
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "android.h"

#define FONT_DIR "/system/fonts"

static void *read_ttf(const char *name, size_t *size, char *path)
{
        void *data;

        snprintf(path, MAX_PATH_SIZE, FONT_DIR "/%s", name);
        data = vulkui_app_read(path, size);
        /* plain TrueType only: starts with 00 01 00 00 */
        if (data && (*size <= 1024 || memcmp(data, "\0\1\0\0", 4) != 0)) {
                free(data);
                data = NULL;
        }
        return data;
}

void *vulkui_os_font(size_t *size, char path[MAX_PATH_SIZE])
{
        static const char *const names[] = { "Roboto-Regular.ttf",
                                             "RobotoStatic-Regular.ttf",
                                             "DroidSans.ttf" };
        struct dirent *e;
        void *data = NULL;
        size_t i;
        DIR *dir;

        for (i = 0; i < sizeof names / sizeof *names && !data; ++i)
                data = read_ttf(names[i], size, path);
        if (data || !(dir = opendir(FONT_DIR)))
                return data;
        while (!data && (e = readdir(dir)) != NULL)
                if (strstr(e->d_name, "-Regular.ttf"))
                        data = read_ttf(e->d_name, size, path);
        closedir(dir);
        return data;
}
