/* SPDX-License-Identifier: GPL-3.0-only */
/* The main.c of the example of Liquid Glass that goes through all of it by
 * itself, for take.sh: its pages, light and dark, and what opens over them. */
#include <stdio.h>

#include <vulkui/app.h>

#include "demo.h"
#include "view.h"

typedef enum Opened { NOTHING, MENU, SHEET, ALERT } Opened;

static const struct {
        const char *name;
        int tab;
        GlassMode mode;
        Opened opened;
        bool melted; /* the two drops are together */
        bool scrolls; /* one picture for each part of it, down to the end */
} views[] = {
        { "drops", TAB_GLASS, GLASS_LIGHT, NOTHING, false, false },
        { "melted", TAB_GLASS, GLASS_LIGHT, NOTHING, true, false },
        { "menu", TAB_GLASS, GLASS_LIGHT, MENU, false, false },
        { "sheet", TAB_GLASS, GLASS_LIGHT, SHEET, false, false },
        { "controls", TAB_CONTROLS, GLASS_LIGHT, NOTHING, false, true },
        { "alert", TAB_CONTROLS, GLASS_LIGHT, ALERT, false, false },
        { "settings", TAB_SETTINGS, GLASS_LIGHT, NOTHING, false, true },
        { "drops-dark", TAB_GLASS, GLASS_DARK, NOTHING, false, false },
        { "menu-dark", TAB_GLASS, GLASS_DARK, MENU, false, false },
        { "controls-dark", TAB_CONTROLS, GLASS_DARK, NOTHING, false, true },
        { "alert-dark", TAB_CONTROLS, GLASS_DARK, ALERT, false, false },
        { "settings-dark", TAB_SETTINGS, GLASS_DARK, NOTHING, false, true }
};

#define VIEWS (int)(sizeof views / sizeof *views)

typedef struct Tour {
        int view, part;
        double since; /* when it was put on the screen; 0: not yet */
        bool said;
        bool closing; /* what was open, before the next one */
} Tour;

static void show(const Tour *t, Demo *d, VulkUI *ui)
{
        const Demo start = demo_start();
        int i = t->view;

        d->tab = views[i].tab;
        d->mode = views[i].mode;
        d->x = views[i].melted ? 60 : start.x;
        d->y = views[i].melted ? 76 : start.y;
        d->menu = views[i].opened == MENU;
        d->sheet = views[i].opened == SHEET;
        d->alert = views[i].opened == ALERT;
        vulkui_scroll_to(ui, demo_list(d->tab), 0);
}

/* false after the last one */
static bool next(Tour *t, Demo *d, VulkUI *ui)
{
        float limit, at, part = vulkui_current_frame(ui)->height * 0.6f;

        t->since = 0;
        t->said = false;
        if (views[t->view].scrolls) {
                at = vulkui_scroll_offset(ui, demo_list(d->tab), &limit);
                if (at < limit - 1) {
                        ++t->part;
                        vulkui_scroll_to(ui, demo_list(d->tab),
                                         at + part < limit ? at + part : limit);
                        return true;
                }
        }
        if (views[t->view].opened != NOTHING && !t->closing) {
                d->menu = d->sheet = d->alert = false;
                t->closing = true;
                return true;
        }
        t->closing = false;
        t->part = 0;
        if (++t->view == VIEWS)
                return false;
        show(t, d, ui);
        return true;
}

static void say(const Tour *t)
{
        char text[64];

        if (views[t->view].scrolls)
                snprintf(text, sizeof text, "view %02d-%s-%d", t->view + 1,
                         views[t->view].name, t->part + 1);
        else
                snprintf(text, sizeof text, "view %02d-%s", t->view + 1,
                         views[t->view].name);
        view_say(text);
}

int vulkui_main(VulkUIApp *app)
{
        VulkUI *ui =
                vulkui_open(app, &(VulkUIAppConfig){ .title = "Liquid Glass" });
        Demo demo = demo_start();
        Tour tour = { 0 };
        bool going = true;

        if (!ui)
                return 1;
        show(&tour, &demo, ui);
        while (vulkui_next_frame(app)) {
                double now = vulkui_current_frame(ui)->time;

                demo_draw(&demo, ui);
                vulkui_animate_after(ui, 0.1f);
                if (!going)
                        continue;
                if (tour.since == 0)
                        tour.since = now;
                if (now - tour.since <= SETTLE)
                        continue;
                if (!tour.closing && !tour.said) {
                        say(&tour);
                        tour.said = true;
                } else if (tour.closing ||
                           view_taken(now - tour.since - SETTLE)) {
                        going = next(&tour, &demo, ui);
                        if (!going)
                                view_say("view end");
                }
        }
        return 0;
}
