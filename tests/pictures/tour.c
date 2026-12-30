/* SPDX-License-Identifier: GPL-3.0-only */
/* The main.c of the gallery that goes through all of it by itself, for take.sh:
 * each page, from the top to the bottom, and then what opens over them. It says
 * the name of what is on the screen, and leaves it there for some time. */
#include <stdio.h>
#ifdef __ANDROID__
#include <android/log.h>
#endif

#include <vulkui/app.h>

#include "gallery.h"
#include "pages.h"

#define SETTLE 1.5 /* seconds, for the animations */
#ifndef HOLD
#define HOLD 6.0 /* and for the picture, that some systems take long to do */
#endif

static const char *const names[] = { "basics", "actions", "inputs", "content",
                                     "feedback" };

/* what opens over the first page */
static const struct {
        const char *name;
        GalleryModal modal;
        bool drawer, menu, dark;
} opened[] = { { "dialog", DIALOG, false, false, false },
               { "sheet", SHEET, false, false, false },
               { "alert", ALERT, false, false, false },
               { "date", DATE, false, false, false },
               { "time", TIME, false, false, false },
               { "drawer", NOTHING, true, false, false },
               { "menu", NOTHING, false, true, false },
               { "dark", NOTHING, false, false, true } };

#define OPENED (int)(sizeof opened / sizeof *opened)

typedef struct Tour {
        int step, part; /* the pages come first */
        double since; /* when it was put on the screen; 0: not yet */
        bool said;
        bool closing; /* what was open, before the next one */
} Tour;

static void say(const char *what)
{
#ifdef __ANDROID__
        __android_log_print(ANDROID_LOG_INFO, "tour", "%s", what);
#else
        puts(what);
        fflush(stdout);
#endif
}

static void show(const Tour *t, Gallery *g, VulkUI *ui)
{
        *g = gallery_start();
        g->follow_system = false; /* the same in all of them */
        if (t->step < PAGE_COUNT) {
                g->page = (GalleryPage)t->step;
        } else {
                int i = t->step - PAGE_COUNT;

                g->showing = opened[i].modal;
                g->drawer = opened[i].drawer;
                g->menu = opened[i].menu;
                g->dark = opened[i].dark;
        }
        vulkui_scroll_to(ui, ID_LIST + (VulkUIID)g->page, 0);
}

/* false when it was the last one */
static bool next(Tour *t, Gallery *g, VulkUI *ui)
{
        float limit, at, part = vulkui_current_frame(ui)->height * 0.6f;
        VulkUIID list = ID_LIST + (VulkUIID)g->page;

        t->since = 0;
        t->said = false;
        if (t->closing) {
                t->closing = false;
                show(t, g, ui);
                return true;
        }
        at = vulkui_scroll_offset(ui, list, &limit);
        if (t->step < PAGE_COUNT && at < limit - 1) {
                ++t->part;
                vulkui_scroll_to(ui, list,
                                 at + part < limit ? at + part : limit);
                return true;
        }
        ++t->step;
        t->part = 0;
        if (t->step == PAGE_COUNT + OPENED)
                return false;
        if (t->step > PAGE_COUNT) {
                g->showing = NOTHING;
                g->drawer = g->menu = false;
                t->closing = true;
        } else {
                show(t, g, ui);
        }
        return true;
}

static void name(const Tour *t, char out[64])
{
        if (t->step < PAGE_COUNT)
                snprintf(out, 64, "view %02d-%s-%d", t->step + 1,
                         names[t->step], t->part + 1);
        else
                snprintf(out, 64, "view %02d-%s", t->step + 1,
                         opened[t->step - PAGE_COUNT].name);
}

int vulkui_main(VulkUIApp *app)
{
        VulkUI *ui = vulkui_open(app, &(VulkUIAppConfig){ .title = "VulkUI" });
        Gallery gallery;
        Tour tour = { 0 };
        bool going = true;

        if (!ui)
                return 1;
        show(&tour, &gallery, ui);
        while (vulkui_next_frame(app)) {
                double now = vulkui_current_frame(ui)->time;

                if (tour.since == 0)
                        tour.since = now;
                gallery_draw(&gallery, ui);
                if (going && !tour.said && !tour.closing &&
                    now - tour.since > SETTLE) {
                        char text[64];

                        name(&tour, text);
                        say(text);
                        tour.said = true;
                }
                if (going &&
                    now - tour.since > SETTLE + (tour.closing ? 0 : HOLD)) {
                        going = next(&tour, &gallery, ui);
                        if (!going)
                                say("view end");
                }
                vulkui_animate_after(ui, 0.1f);
        }
        return 0;
}
