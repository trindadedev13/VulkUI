/* SPDX-License-Identifier: GPL-3.0-only */
#include "view.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef __ANDROID__
#include <android/log.h>
#endif

static char said[64]; /* the last one */

void view_say(const char *what)
{
        snprintf(said, sizeof said, "%s", what);
#ifdef __ANDROID__
        __android_log_print(ANDROID_LOG_INFO, "tour", "%s", what);
#else
        puts(what);
        fflush(stdout);
#endif
}

bool view_taken(double seconds)
{
        const char *path = getenv("TOUR_TAKEN");
        char text[sizeof said] = "";
        FILE *f;

        if (!path)
                return seconds > HOLD;
        f = fopen(path, "r");
        if (f) {
                if (!fgets(text, sizeof text, f))
                        text[0] = 0;
                fclose(f);
        }
        text[strcspn(text, "\n")] = 0;
        return !strcmp(text, said);
}
