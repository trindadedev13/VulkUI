/* SPDX-License-Identifier: GPL-3.0-only */
/* More than one window: the main one, a bubble that floats over the other
 * programs and opens into a panel, and a plain one. */
#include <stdatomic.h>
#include <stdio.h>

#include <vulkui/app.h>
#include <vulkui/md3.h>

enum { ID_BUBBLE = 1, ID_PLAIN }; /* of the windows */
enum { ID_ADD = 1, ID_FLOAT, ID_WINDOW, ID_OPEN, ID_CLOSE, ID_SHRINK, ID_NOTE };

#define BUBBLE 72 /* dp */
#define PANEL_WIDTH 280
#define PANEL_HEIGHT 184

/* each window has its thread */
static atomic_int count;

static void add(VulkUIApp *app)
{
        ++count;
        vulkui_wake_all(app);
}

static void set_theme(VulkUI *ui)
{
        VulkUITheme theme = vulkui_theme_from_color(
                vulkui_current_frame(ui)->dark, 0x7C5CFF, VULKUI_TONAL_SPOT);

        vulkui_set_theme(ui, &theme);
}

/* ---- the one that floats ---- */

/* returns false to become a bubble again */
static bool draw_panel(VulkUIApp *app, VulkUI *ui, char *note, size_t size)
{
        const VulkUIFrame *f = vulkui_current_frame(ui);
        const VulkUITheme *t = vulkui_theme(ui);
        const float gap = vulkui_dp(ui, 12), icon = vulkui_dp(ui, 40);
        VulkUIRect all = { 0, 0, f->width, f->height };
        VulkUIRect bar = { gap, gap, f->width - 2 * gap, icon }, r = bar;
        VulkUIColumn page = { gap, bar.y + bar.h + gap, bar.w, gap };
        bool open = true;
        char text[32];

        vulkui_window_handle(app, (VulkUIRect){ 0, 0, f->width, page.y });
        vulkui_draw_rect(ui, all, vulkui_dp(ui, 28), t->surface_container_high);

        snprintf(text, sizeof text, "Count: %d", (int)count);
        vulkui_label(ui, VULKUI_FONT_TITLE, bar, VULKUI_LEFT, t->on_surface,
                     text, false);
        r.w = icon;
        r.x = bar.x + bar.w - icon;
        if (m3_icon_button(ui, ID_CLOSE, r, VULKUI_ICON_CLOSE, NULL))
                vulkui_quit(app);
        r.x -= icon;
        if (m3_icon_button(ui, ID_SHRINK, r, VULKUI_ICON_REMOVE, NULL))
                open = false;

        m3_text_field(ui, ID_NOTE, vulkui_next(&page, vulkui_dp(ui, 56)), note,
                      size, &(M3TextField){ .label = "Note" });
        r = vulkui_next(&page, icon);
        if (m3_button(ui, ID_ADD, vulkui_split(r, 0, 2, gap), "Add", NULL))
                add(app);
        if (m3_button(ui, ID_OPEN, vulkui_split(r, 1, 2, gap), "Open the app",
                      &(M3Button){ .style = M3_TONAL }))
                vulkui_show_main(app);
        return open;
}

static int run_bubble(VulkUIApp *app, void *data)
{
        VulkUI *ui = vulkui_open(app, &(VulkUIAppConfig){ .title = "Bubble" });
        char note[64] = "";
        bool open = false;

        (void)data;
        while (vulkui_next_frame(app)) {
                const VulkUIFrame *f = vulkui_current_frame(ui);
                VulkUIRect all = { 0, 0, f->width, f->height };
                bool was_open = open;

                set_theme(ui);
                if (open) {
                        open = draw_panel(app, ui, note, sizeof note);
                } else {
                        vulkui_window_handle(app, all);
                        open = m3_fab(ui, ID_ADD, all, VULKUI_ICON_ADD,
                                      &(M3Fab){ .margin = 8 });
                }
                if (open != was_open) {
                        vulkui_focus(ui, 0);
                        vulkui_window_resize(app, open ? PANEL_WIDTH : BUBBLE,
                                             open ? PANEL_HEIGHT : BUBBLE);
                }
        }
        return 0;
}

/* ---- a plain one: only in Android it has no frame ---- */

static int run_plain(VulkUIApp *app, void *data)
{
        VulkUI *ui = vulkui_open(app, &(VulkUIAppConfig){ .title = "Another" });

        (void)data;
        while (vulkui_next_frame(app)) {
                const VulkUIFrame *f = vulkui_current_frame(ui);
                const float gap = vulkui_dp(ui, 16);
                VulkUIColumn page = { gap, gap, f->width - 2 * gap, gap };
                VulkUIRect title;
                char text[32];

                set_theme(ui);
                title = vulkui_next(&page, vulkui_dp(ui, 40));
                vulkui_window_handle(app, title);
                snprintf(text, sizeof text, "Count: %d", (int)count);
                vulkui_label(ui, VULKUI_FONT_TITLE, title, VULKUI_CENTER,
                             vulkui_theme(ui)->on_background, text, false);
                if (m3_button(ui, ID_ADD, vulkui_next(&page, vulkui_dp(ui, 40)),
                              "Add", NULL))
                        add(app);
        }
        return 0;
}

/* ---- opening them ---- */

static void toggle(VulkUIApp *app, VulkUIID id, const VulkUIWindow *window)
{
        if (vulkui_window_is_open(app, id))
                vulkui_window_close(app, id);
        else if (!vulkui_window_allowed(app))
                vulkui_window_ask(app);
        else
                vulkui_window_open(app, id, window);
}

static void toggle_bubble(VulkUIApp *app)
{
        toggle(app, ID_BUBBLE,
               &(VulkUIWindow){ .run = run_bubble,
                                .x = 24,
                                .y = 160,
                                .width = BUBBLE,
                                .height = BUBBLE,
                                .transparent = true,
                                .frameless = true,
                                .on_top = true });
}

static void toggle_plain(VulkUIApp *app)
{
        toggle(app, ID_PLAIN,
               &(VulkUIWindow){ .run = run_plain,
                                .x = 60,
                                .y = 60,
                                .width = 260,
                                .height = 140 });
}

/* ---- the main one ---- */

int vulkui_main(VulkUIApp *app)
{
        VulkUI *ui =
                vulkui_open(app, &(VulkUIAppConfig){ .title = "Floating" });

        while (vulkui_next_frame(app)) {
                const VulkUIFrame *f = vulkui_current_frame(ui);
                const float side = vulkui_dp(ui, 24);
                VulkUIColumn page = { side, f->height / 2, f->width - 2 * side,
                                      vulkui_dp(ui, 12) };
                char text[32];

                set_theme(ui);
                snprintf(text, sizeof text, "Count: %d", (int)count);
                vulkui_label(ui, VULKUI_FONT_TITLE,
                             vulkui_next(&page, vulkui_dp(ui, 40)),
                             VULKUI_CENTER, vulkui_theme(ui)->on_background,
                             text, false);
                if (m3_button(ui, ID_ADD, vulkui_next(&page, vulkui_dp(ui, 48)),
                              "Add", NULL))
                        add(app);
                if (m3_button(ui, ID_FLOAT,
                              vulkui_next(&page, vulkui_dp(ui, 48)),
                              vulkui_window_is_open(app, ID_BUBBLE) ?
                                      "Close the bubble" :
                                      "Float over the others",
                              &(M3Button){ .style = M3_TONAL }))
                        toggle_bubble(app);
                if (m3_button(ui, ID_WINDOW,
                              vulkui_next(&page, vulkui_dp(ui, 48)),
                              vulkui_window_is_open(app, ID_PLAIN) ?
                                      "Close the window" :
                                      "Open another window",
                              &(M3Button){ .style = M3_TONAL }))
                        toggle_plain(app);
        }
        return ui ? 0 : 1;
}
