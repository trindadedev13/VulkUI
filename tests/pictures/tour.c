/* SPDX-License-Identifier: GPL-3.0-only */
/* The main.c of the gallery that goes through all of it by itself, for take.sh:
 * each page, from the top to the bottom, what opens over them, and then other
 * windows. */
#include <stdio.h>

#include <vulkui/app.h>

#include <vulkui/md3.h>

#include "gallery.h"
#include "pages.h"
#include "view.h"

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

static int run_bubble(VulkUIApp *, void *);
static int run_panel(VulkUIApp *, void *);
static int run_glass(VulkUIApp *, void *);

/* these come last. Each one says its own name, and closes itself */
static const struct {
        const char *name;
        VulkUIWindow window;
} windows[] = {
        { "bubble",
          { .run = run_bubble,
            .x = 290,
            .y = 180,
            .width = 72,
            .height = 72,
            .transparent = true,
            .frameless = true,
            .on_top = true } },
        { "window",
          { .run = run_panel, .x = 60, .y = 220, .width = 280, .height = 200 } },
        { "blur",
          { .run = run_glass,
            .x = 60,
            .y = 220,
            .width = 280,
            .height = 200,
            .transparent = true,
            .frameless = true,
            .on_top = true,
            .blur = true } }
};

#define OPENED_END (PAGE_COUNT + OPENED)
#define WINDOWS (int)(sizeof windows / sizeof *windows)

typedef struct Tour {
        int step, part; /* the pages come first */
        double since; /* when it was put on the screen; 0: not yet */
        bool said;
        bool closing; /* what was open, before the next one */
} Tour;

/* of the window I. The tour reads it after it closes */
static bool shown[WINDOWS];

/* false when it already was there for long enough */
static bool stay(VulkUI *ui, int i, double *since)
{
        double now = vulkui_current_frame(ui)->time;

        vulkui_animate_after(ui, 0.1f);
        if (*since == 0)
                *since = now;
        if (!shown[i] && now - *since > SETTLE) {
                char text[64];

                snprintf(text, sizeof text, "view %02d-%s", OPENED_END + i + 1,
                         windows[i].name);
                view_say(text);
                shown[i] = true;
        }
        return !shown[i] || !view_taken(now - *since - SETTLE);
}

static void set_theme(VulkUI *ui)
{
        VulkUITheme theme =
                vulkui_theme_from_color(false, 0x7C5CFF, VULKUI_TONAL_SPOT);

        vulkui_set_theme(ui, &theme);
}

static int run_bubble(VulkUIApp *app, void *data)
{
        VulkUI *ui = vulkui_open(app, &(VulkUIAppConfig){ .title = "Bubble" });
        double since = 0;

        (void)data;
        while (vulkui_next_frame(app)) {
                const VulkUIFrame *f = vulkui_current_frame(ui);
                VulkUIRect all = { 0, 0, f->width, f->height };

                set_theme(ui);
                vulkui_window_handle(app, all);
                m3_fab(ui, 1, all, VULKUI_ICON_ADD, &(M3Fab){ .margin = 8 });
                if (!stay(ui, 0, &since))
                        vulkui_quit(app);
        }
        return 0;
}

static int run_panel(VulkUIApp *app, void *data)
{
        VulkUI *ui = vulkui_open(app, &(VulkUIAppConfig){ .title = "Window" });
        char note[32] = "Another window";
        double since = 0;

        (void)data;
        while (vulkui_next_frame(app)) {
                const VulkUIFrame *f = vulkui_current_frame(ui);
                const float gap = vulkui_dp(ui, 16);
                VulkUIColumn page = { gap, gap, f->width - 2 * gap, gap };
                VulkUIRect title;

                set_theme(ui);
                title = vulkui_next(&page, vulkui_dp(ui, 32));
                vulkui_window_handle(app, title);
                vulkui_label(ui, VULKUI_FONT_TITLE, title, VULKUI_CENTER,
                             vulkui_theme(ui)->on_background, "Window", false);
                m3_text_field(ui, 1, vulkui_next(&page, vulkui_dp(ui, 56)),
                              note, sizeof note,
                              &(M3TextField){ .label = "Note" });
                m3_button(ui, 2, vulkui_next(&page, vulkui_dp(ui, 40)), "Save",
                          NULL);
                if (!stay(ui, 1, &since))
                        vulkui_quit(app);
        }
        return 0;
}

/* what is behind it has to be blurred, where the system can */
static int run_glass(VulkUIApp *app, void *data)
{
        VulkUI *ui = vulkui_open(app, &(VulkUIAppConfig){ .title = "Blur" });
        double since = 0;

        (void)data;
        while (vulkui_next_frame(app)) {
                const VulkUIFrame *f = vulkui_current_frame(ui);
                VulkUIRect all = { 0, 0, f->width, f->height };
                bool blurs = vulkui_window_blur(app, 14, 28);

                set_theme(ui);
                vulkui_window_handle(app, all);
                vulkui_draw_rect(ui, all, vulkui_dp(ui, 28),
                                 vulkui_with_alpha(vulkui_theme(ui)->surface,
                                              blurs ? 0.4f : 1));
                vulkui_label(ui, VULKUI_FONT_TITLE, all, VULKUI_CENTER,
                             vulkui_theme(ui)->on_surface,
                             blurs ? "It blurs" : "There is no blur", false);
                if (!stay(ui, 2, &since))
                        vulkui_quit(app);
        }
        return 0;
}

static void show(const Tour *t, Gallery *g, VulkUI *ui)
{
        *g = gallery_start();
        g->follow_system = false; /* the same in all of them */
        if (t->step < PAGE_COUNT) {
                g->page = (GalleryPage)t->step;
        } else if (t->step < OPENED_END) {
                int i = t->step - PAGE_COUNT;

                g->showing = opened[i].modal;
                g->drawer = opened[i].drawer;
                g->menu = opened[i].menu;
                g->dark = opened[i].dark;
        }
        vulkui_scroll_to(ui, ID_LIST + (VulkUIID)g->page, 0);
}

static void next(Tour *t, Gallery *g, VulkUI *ui)
{
        float limit, at, part = vulkui_current_frame(ui)->height * 0.6f;
        VulkUIID list = ID_LIST + (VulkUIID)g->page;

        t->since = 0;
        t->said = false;
        if (t->closing) {
                t->closing = false;
                show(t, g, ui);
                return;
        }
        at = vulkui_scroll_offset(ui, list, &limit);
        if (t->step < PAGE_COUNT && at < limit - 1) {
                ++t->part;
                vulkui_scroll_to(ui, list,
                                 at + part < limit ? at + part : limit);
                return;
        }
        ++t->step;
        t->part = 0;
        if (t->step > PAGE_COUNT) {
                g->showing = NOTHING;
                g->drawer = g->menu = false;
                t->closing = true;
        } else {
                show(t, g, ui);
        }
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

/* false when there are no more of them, or one could not open */
static bool next_window(VulkUIApp *app, Tour *t)
{
        int i = t->step - OPENED_END;

        if (vulkui_window_is_open(app, (VulkUIID)i + 1))
                return true;
        if (t->since != 0) { /* it was open */
                if (!shown[i]) {
                        view_say("FAIL the window did not open");
                        return false;
                }
                ++t->step;
                t->since = 0;
                if (++i == WINDOWS) {
                        view_say("view end");
                        return false;
                }
        }
        t->since = 1;
        if (!vulkui_window_open(app, (VulkUIID)i + 1, &windows[i].window)) {
                view_say("FAIL no window opens");
                return false;
        }
        return true;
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

                if (going && !tour.closing && tour.step >= OPENED_END) {
                        gallery_draw(&gallery, ui);
                        going = next_window(app, &tour);
                        vulkui_animate_after(ui, 0.1f);
                        continue;
                }
                if (tour.since == 0)
                        tour.since = now;
                gallery_draw(&gallery, ui);
                if (going && !tour.said && !tour.closing &&
                    now - tour.since > SETTLE) {
                        char text[64];

                        name(&tour, text);
                        view_say(text);
                        tour.said = true;
                }
                if (going &&
                    (tour.closing ? now - tour.since > SETTLE :
                                    tour.said && view_taken(now - tour.since -
                                                            SETTLE)))
                        next(&tour, &gallery, ui);
                vulkui_animate_after(ui, 0.1f);
        }
        return 0;
}
