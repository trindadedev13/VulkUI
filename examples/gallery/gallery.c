/* SPDX-License-Identifier: GPL-3.0-only */
/* Everything that VulkUI has, in five pages. */
#include "gallery.h"

#include <string.h>

#include "pages.h"

static const M3Item pages[PAGE_COUNT] = {
        { .label = "Basics", .icon = VULKUI_ICON_WIDGETS },
        { .label = "Actions", .icon = VULKUI_ICON_TOUCH_APP },
        { .label = "Inputs", .icon = VULKUI_ICON_EDIT_NOTE },
        { .label = "Content", .icon = VULKUI_ICON_PHOTO_LIBRARY },
        { .label = "Feedback", .icon = VULKUI_ICON_NOTIFICATIONS, .badge = "" }
};

static const M3Item variants[] = {
        { .label = "Tonal spot" }, { .label = "Neutral" },
        { .label = "Vibrant" },    { .label = "Expressive" },
        { .label = "Rainbow" },    { .label = "Fruit salad" },
        { .label = "Monochrome" }
};

#define VARIANTS (int)(sizeof variants / sizeof *variants)

Gallery gallery_start(void)
{
        return (Gallery){ .follow_system = true,
                          .volume = 0.4f,
                          .group = 1,
                          .connected = 5,
                          .segments = 2,
                          .toolbar_item = 1,
                          .checked = { true },
                          .notify = true,
                          .chips = 1,
                          .typed_chip = true,
                          .city = -1,
                          .level = 0.5f,
                          .balance = 0.7f,
                          .from = 0.25f,
                          .to = 0.7f,
                          .date = { 2025, 8, 17 },
                          .time = { 10, 20 },
                          .progress = 0.6f };
}

/* ---- for the pages ---- */

VulkUIColumn section_begin(VulkUI *ui, VulkUIID id, VulkUIColumn *list,
                           const char *title)
{
        VulkUIColumn c = m3_card_begin(ui, id, list, vulkui_dp(ui, 10));

        vulkui_label(ui, VULKUI_TITLE_MEDIUM,
                     vulkui_next(&c, vulkui_dp(ui, 24)), VULKUI_LEFT,
                     vulkui_theme(ui)->on_surface, title, false);
        return c;
}

void section_end(VulkUI *ui, VulkUIID id, VulkUIColumn *list,
                 const VulkUIColumn *c)
{
        m3_card_end(ui, id, list, c);
}

bool switch_row(VulkUI *ui, VulkUIID id, VulkUIRect r, const char *label,
                bool *on)
{
        float w = vulkui_dp(ui, 52);
        VulkUIRect track = { r.x + r.w - w, r.y, w, r.h }, text = r;

        text.w -= w + vulkui_dp(ui, 16);
        vulkui_label(ui, VULKUI_BODY_LARGE, text, VULKUI_LEFT,
                     vulkui_theme(ui)->on_surface, label, false);
        return m3_switch(ui, id, track, on, &(M3Toggle){ .row = r });
}

void caption(VulkUI *ui, VulkUIColumn *c, const char *text)
{
        vulkui_label(ui, VULKUI_BODY_SMALL, vulkui_next(c, vulkui_dp(ui, 16)),
                     VULKUI_LEFT, vulkui_theme(ui)->on_surface_variant, text,
                     false);
}

/* ---- around the pages ---- */

static void go_to(Gallery *g, int page)
{
        if (page >= 0)
                g->page = (GalleryPage)page;
}

static void draw_page(Gallery *g, VulkUI *ui, VulkUIColumn *list)
{
        static void (*const draw[])(Gallery *, VulkUI *, VulkUIColumn *) = {
                draw_basics, draw_actions, draw_inputs, draw_content,
                draw_feedback
        };

        draw[g->page](g, ui, list);
}

static void draw_drawer(Gallery *g, VulkUI *ui)
{
        VulkUIColumn c;
        float h = vulkui_dp(ui, 56);
        int i;

        if (!m3_drawer_begin(ui, ID_DRAWER, &g->drawer, &c))
                return;
        m3_drawer_title(ui, vulkui_next(&c, h), "VulkUI");
        for (i = 0; i < PAGE_COUNT; ++i) {
                M3Item item = pages[i];

                item.on = i == (int)g->page;
                if (m3_drawer_item(ui, ID_DRAWER_ITEM + (VulkUIID)i,
                                   vulkui_next(&c, h), &item)) {
                        go_to(g, i);
                        g->drawer = false;
                }
        }
        m3_drawer_end(ui);
}

/* what floats over the page */
static void draw_over(Gallery *g, VulkUI *ui, VulkUIRect area)
{
        static const M3Item actions[] = {
                { .label = "Photo", .icon = VULKUI_ICON_PHOTO_CAMERA },
                { .label = "Note", .icon = VULKUI_ICON_EDIT_NOTE },
                { .label = "Reminder", .icon = VULKUI_ICON_ALARM }
        };
        M3Item tools[] = { { .icon = VULKUI_ICON_EDIT },
                           { .icon = VULKUI_ICON_STAR },
                           { .icon = VULKUI_ICON_SHARE },
                           { .icon = VULKUI_ICON_DELETE } };
        int hit;

        if (g->page == PAGE_ACTIONS && g->toolbar) {
                tools[g->toolbar_item].on = true;
                hit = m3_floating_toolbar(ui, ID_TOOLBAR, area, tools, 4,
                                          &(M3Toolbar){ .vibrant = true });
                if (hit >= 0 && hit < 4)
                        g->toolbar_item = hit;
        } else if (g->page == PAGE_ACTIONS) {
                if (m3_fab_menu(ui, ID_FAB, area, VULKUI_ICON_ADD, actions, 3,
                                &g->fab_menu) >= 0)
                        g->fab_menu = false;
        } else {
                g->fab_menu = false;
        }

        if (g->page == PAGE_FEEDBACK) {
                double now = vulkui_current_frame(ui)->time;

                if (m3_pull_to_refresh(ui, ID_PULL, area,
                                       ID_LIST + PAGE_FEEDBACK, &g->refreshing,
                                       &(M3Pull){ .expressive = true }))
                        g->refresh_end = now + 2;
                if (g->refreshing && now > g->refresh_end)
                        g->refreshing = false;
        }
        if (g->snackbar &&
            m3_snackbar(ui, ID_SNACKBAR + (VulkUIID)(g->snackbars % 2) * 100,
                        area, "The message was archived",
                        &(M3Snackbar){ .action = "Undo" }) != M3_WAITING)
                g->snackbar = false;
}

static void set_theme(Gallery *g, VulkUI *ui)
{
        VulkUITheme theme;

        if (g->follow_system)
                g->dark = vulkui_current_frame(ui)->dark;
        if (g->picker.color == 0)
                m3_color_picker_set(&g->picker, 0x7C5CFF);
        theme = vulkui_theme_from_color(g->dark, g->picker.color, g->variant);
        vulkui_set_theme(ui, &theme);
}

static void draw_bar(Gallery *g, VulkUI *ui, VulkUIRect area,
                     const M3AppBar *bar)
{
        M3Item items[sizeof variants / sizeof *variants];
        VulkUIRect button = { area.x + area.w - vulkui_dp(ui, 52),
                              vulkui_current_frame(ui)->inset_top +
                                      vulkui_dp(ui, 8),
                              vulkui_dp(ui, 48), vulkui_dp(ui, 48) };
        int hit = m3_app_bar(ui, ID_BAR, area, g->name[0] ? g->name : "VulkUI",
                             bar);

        if (hit == M3_NAVIGATION)
                g->drawer = true;
        if (hit == 0) {
                g->dark = !g->dark;
                g->follow_system = false;
        }
        if (hit == 1)
                g->menu = true;
        memcpy(items, variants, sizeof items);
        items[g->variant].on = true;
        hit = m3_menu(ui, ID_THEME_MENU, button, items, VARIANTS, &g->menu,
                      &(M3Menu){ .expressive = true });
        if (hit >= 0)
                g->variant = (VulkUIVariant)hit;
}

void gallery_draw(Gallery *g, VulkUI *ui)
{
        const VulkUIFrame *f = vulkui_current_frame(ui);
        const M3Item actions[] = { { .icon = g->dark ? VULKUI_ICON_LIGHT_MODE :
                                                       VULKUI_ICON_DARK_MODE },
                                   { .icon = VULKUI_ICON_PALETTE } };
        VulkUIID id = ID_LIST + (VulkUIID)g->page;
        M3AppBar bar = { .list = id, .actions = actions, .n = 2 };
        VulkUIRect area = { 0, 0, f->width, 0 }, page;
        bool wide = f->width >= vulkui_dp(ui, 600);
        bool typing = f->inset_keyboard > f->inset_bottom;
        float bottom = typing ? f->inset_keyboard : f->inset_bottom, side;
        VulkUIColumn list;
        int hit = -1;

        set_theme(g, ui);
        /* the navigation: at the bottom, or on the left if there is room */
        if (wide)
                area.x = m3_navigation_rail_width(ui, ID_NAVIGATION, pages,
                                                  PAGE_COUNT, NULL);
        else if (!typing)
                bottom = m3_navigation_bar_height(ui, NULL);
        area.w = f->width - area.x;
        area.h = f->height - bottom;
        bar.icon = wide ? 0 : VULKUI_ICON_MENU;

        page = m3_app_bar_page(ui, area, &bar);
        side = vulkui_dp(ui, 12);
        if (page.w > vulkui_dp(ui, 600))
                side = (page.w - vulkui_dp(ui, 576)) / 2;
        page.x += side;
        page.w -= 2 * side;
        list = vulkui_scroll_begin(ui, id, page, vulkui_dp(ui, 12));
        list.y += m3_app_bar_space(ui, &bar);
        draw_page(g, ui, &list);
        vulkui_scroll_end(ui, id, &list);

        draw_bar(g, ui, area, &bar);
        page.x = area.x;
        page.w = area.w;
        draw_over(g, ui, page);
        if (wide)
                hit = m3_navigation_rail(ui, ID_NAVIGATION,
                                         (VulkUIRect){ 0, 0, f->width,
                                                       f->height },
                                         pages, PAGE_COUNT, (int)g->page, NULL);
        else if (!typing)
                hit = m3_navigation_bar(ui, ID_NAVIGATION,
                                        (VulkUIRect){ 0, 0, f->width,
                                                      f->height },
                                        pages, PAGE_COUNT, (int)g->page, NULL);
        go_to(g, hit);
        draw_drawer(g, ui);
        draw_modal(g, ui);
}
