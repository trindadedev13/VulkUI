/* SPDX-License-Identifier: GPL-3.0-only */
/* The main.c of the adaptive example that goes through all of it by itself, for
 * take.sh. It never says which look it wants: the pictures show what each system
 * gets. */
#include <stdio.h>

#include <vulkui/app.h>

#include "form.h"
#include "view.h"

typedef enum Opened {
        NOTHING,
        MENU,
        DRAWER,
        SHEET,
        ALERT,
        MESSAGE,
        DATE,
        TIME,
        SEARCH,
        SPLIT,
        TIP
} Opened;

static const struct {
        const char *name;
        FormPlace place;
        Opened opened;
        int tab; /* of the widgets */
        bool dark;
        bool end; /* of the page */
} views[] = { { "album", PLACE_ALBUM, NOTHING, 0, false, false },
              { "album-end", PLACE_ALBUM, NOTHING, 0, false, true },
              { "menu", PLACE_ALBUM, MENU, 0, false, false },
              { "drawer", PLACE_ALBUM, DRAWER, 0, false, false },
              { "sheet", PLACE_ALBUM, SHEET, 0, false, false },
              { "alert", PLACE_ALBUM, ALERT, 0, false, false },
              { "message", PLACE_ALBUM, MESSAGE, 0, false, false },
              { "widgets", PLACE_WIDGETS, NOTHING, 0, false, false },
              { "widgets-end", PLACE_WIDGETS, NOTHING, 0, false, true },
              { "split", PLACE_WIDGETS, SPLIT, 0, false, true },
              { "tip", PLACE_WIDGETS, TIP, 0, false, true },
              { "days", PLACE_WIDGETS, NOTHING, 1, false, false },
              { "loading", PLACE_WIDGETS, NOTHING, 2, false, false },
              { "settings", PLACE_SETTINGS, NOTHING, 0, false, false },
              { "search", PLACE_SETTINGS, SEARCH, 0, false, false },
              { "date", PLACE_SETTINGS, DATE, 0, false, false },
              { "time", PLACE_SETTINGS, TIME, 0, false, false },
              { "album-dark", PLACE_ALBUM, NOTHING, 0, true, false },
              { "menu-dark", PLACE_ALBUM, MENU, 0, true, false },
              { "widgets-dark", PLACE_WIDGETS, NOTHING, 0, true, false },
              { "settings-dark", PLACE_SETTINGS, NOTHING, 0, true, false },
              { "time-dark", PLACE_SETTINGS, TIME, 0, true, false } };

#define VIEWS (int)(sizeof views / sizeof *views)

static void show(int i, Form *f, VulkUI *ui)
{
        Opened opened = views[i].opened;

        *f = form_start();
        f->place = views[i].place;
        f->tab = views[i].tab;
        f->appearance = views[i].dark ? VULKUI_ALWAYS_DARK :
                                        VULKUI_ALWAYS_LIGHT;
        f->menu = opened == MENU;
        f->drawer = opened == DRAWER;
        f->sheet = opened == SHEET;
        f->dialog = opened == ALERT;
        f->ask_date = opened == DATE;
        f->ask_time = opened == TIME;
        f->finding = opened == SEARCH;
        f->share = opened == SPLIT;
        f->tip = opened == TIP;
        vulkui_scroll_to(ui, form_list(f->place), views[i].end ? 1e6f : 0);
}

int vulkui_main(VulkUIApp *app)
{
        VulkUI *ui =
                vulkui_open(app, &(VulkUIAppConfig){ .title = "Adaptive" });
        Form form;
        int view = 0;
        double since = 0; /* when it was put on the screen; 0: not yet */
        bool said = false;

        if (!ui)
                return 1;
        show(view, &form, ui);
        while (vulkui_next_frame(app)) {
                double now = vulkui_current_frame(ui)->time;
                char text[64];

                /* it leaves by itself, maybe before the picture */
                if (view < VIEWS && views[view].opened == MESSAGE)
                        form.message = true;
                form_draw(&form, ui);
                vulkui_animate_after(ui, 0.1f);
                if (view == VIEWS)
                        continue;
                if (since == 0)
                        since = now;
                if (now - since <= SETTLE)
                        continue;
                if (!said) {
                        snprintf(text, sizeof text, "view %02d-%s", view + 1,
                                 views[view].name);
                        view_say(text);
                        said = true;
                } else if (view_taken(now - since - SETTLE)) {
                        since = 0;
                        said = false;
                        if (++view < VIEWS)
                                show(view, &form, ui);
                        else
                                view_say("view end");
                }
        }
        return 0;
}
