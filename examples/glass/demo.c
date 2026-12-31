/* SPDX-License-Identifier: GPL-3.0-only */
/* The widgets of glass.h, in three pages. */
#include "demo.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum {
        ID_TABS = 1,
        ID_BAR,
        ID_LIST,
        ID_DROP = 10,
        ID_PLAY,
        ID_SAVE,
        ID_MENU_BUTTON,
        ID_MENU,
        ID_TOOLS,
        ID_FAVORITE,
        ID_ALERT = 30,
        ID_SHEET,
        ID_OPEN_ALERT,
        ID_OPEN_SHEET,
        ID_CLOSE_SHEET,
        ID_VOLUME,
        ID_LIGHT,
        ID_SIZE,
        ID_SEARCH,
        ID_NAME,
        ID_MODE,
        ID_WIFI,
        ID_AIRPLANE,
        ID_ACCOUNT,
        ID_ROWS = 100,
        ID_COLORS = 200
};

/* 0: the blue of the system */
static const uint32_t accents[] = { 0,        0x34C759, 0xFF8D28,
                                    0xFF2D55, 0xCB30E0, 0x6155F5 };
#define ACCENTS (int)(sizeof accents / sizeof *accents)

Demo demo_start(void)
{
        return (Demo){ .x = 0,
                       .y = 130,
                       .wifi = true,
                       .volume = 0.6f,
                       .light = 0.35f,
                       .size = 1 };
}

/* ---- the picture that is behind ---- */

/* smooth waves of colors: there has to be something to see through the glass */
static VulkUIImage paint_wallpaper(VulkUI *ui)
{
        enum { W = 540, H = 1080 };
        static const float colors[5][3] = { { 0.10f, 0.13f, 0.40f },
                                            { 0.36f, 0.20f, 0.78f },
                                            { 0.93f, 0.30f, 0.52f },
                                            { 1.00f, 0.62f, 0.30f },
                                            { 0.99f, 0.88f, 0.62f } };
        uint8_t *pixels = malloc(W * H * 4), *p = pixels;
        VulkUIImage image;
        int x, y, k;

        if (!pixels)
                return 0;
        for (y = 0; y < H; ++y) {
                for (x = 0; x < W; ++x) {
                        float u = (float)x / W, v = (float)y / H;
                        float t = v * 4.2f + 0.55f * sinf(u * 4.1f + v * 5) +
                                  0.25f * sinf(u * 9 - v * 7);
                        float fold = t * 2.5f - floorf(t * 2.5f), f;
                        int i;
                        float shade = 0.78f + 0.22f * sqrtf(fold) *
                                                      fminf((1 - fold) * 40, 1);

                        t = fminf(fmaxf(t, 0), 3.999f);
                        i = (int)t;
                        f = t - (float)i;
                        f = f * f * (3 - 2 * f);
                        for (k = 0; k < 3; ++k) {
                                float c = colors[i][k] * (1 - f) +
                                          colors[i + 1][k] * f;

                                c *= shade; /* of each fold */
                                *p++ = (uint8_t)(fminf(c, 1) * 255);
                        }
                        *p++ = 255;
                }
        }
        image = vulkui_image_create(ui, pixels, W, H);
        free(pixels);
        return image;
}

/* ---- glass ---- */

/* one drop stays, and a finger moves the other */
static void draw_drops(Demo *d, VulkUI *ui, VulkUIRect area)
{
        float size = vulkui_dp(ui, 92), other = vulkui_dp(ui, 72), tx, ty;
        float x = area.x + area.w / 2, y = area.y + area.h * 0.36f;
        VulkUIRect still = { x - size, y - size / 2, size * 2, size }, drop;
        const VulkUITouch *t = vulkui_touch(ui);

        drop = (VulkUIRect){ x + vulkui_dp(ui, d->x) - other / 2,
                             y + vulkui_dp(ui, d->y) - other / 2, other,
                             other };
        if (vulkui_dragged(ui, ID_DROP, drop, &tx, &ty)) {
                float dp = vulkui_dp_exact(ui, 1);

                d->x = (fminf(fmaxf(t->x, other / 2), area.w - other / 2) - x) /
                       dp;
                d->y = (fminf(fmaxf(t->y, area.y), area.y + area.h) - y) / dp;
                drop.x = x + d->x * dp - other / 2;
                drop.y = y + d->y * dp - other / 2;
        }
        drop.x = vulkui_spring(ui, ID_DROP, 0, drop.x, VULKUI_SPRING);
        drop.y = vulkui_spring(ui, ID_DROP, 1, drop.y, VULKUI_SPRING);
        glass_drops(ui, still, size / 2, drop, other / 2, GLASS_CLEAR);
        vulkui_label(ui, VULKUI_GLASS_TITLE_2, still, VULKUI_CENTER,
                     vulkui_rgb(0xFFFFFF), "Liquid Glass", true);
        vulkui_icon(ui, VULKUI_ICON_TOUCH_APP,
                    vulkui_middle(drop, other * 0.4f, other * 0.4f),
                    vulkui_rgb(0xFFFFFF));
}

static void draw_glass_tab(Demo *d, VulkUI *ui, VulkUIRect area)
{
        const GlassItem tools[] = {
                { .icon = VULKUI_ICON_FAVORITE |
                          (d->favorite ? VULKUI_ICON_FILLED : 0),
                  .on = d->favorite },
                { .icon = VULKUI_ICON_SHARE },
                { .icon = VULKUI_ICON_DELETE, .destructive = true }
        };
        GlassItem menu[] = { { .label = "By name", .icon = VULKUI_ICON_EDIT },
                             { .label = "By date", .icon = VULKUI_ICON_ALARM },
                             { .label = "Share...",
                               .icon = VULKUI_ICON_SHARE,
                               .divider = true },
                             { .label = "Delete",
                               .icon = VULKUI_ICON_DELETE,
                               .destructive = true } };
        float h = vulkui_dp(ui, 50), gap = vulkui_dp(ui, 12), w;
        float margin = vulkui_dp(ui, 21);
        VulkUIRect r = { margin, area.y + area.h - glass_tab_bar_height(ui) - h,
                         h, h };
        int hit;

        vulkui_draw_image(ui, d->wallpaper, area, 0);
        draw_drops(d, ui, area);

        /* over the bar, from the left */
        if (glass_button(ui, ID_MENU_BUTTON, r, VULKUI_ICON_MORE_HORIZ, NULL,
                         GLASS_REGULAR))
                d->menu = true;
        menu[d->sorted].on = true;
        hit = glass_menu(ui, ID_MENU, r, menu, 4, &d->menu);
        if (hit == 0 || hit == 1)
                d->sorted = hit;
        if (hit == 3)
                d->alert = true;

        w = h * 3;
        r = (VulkUIRect){ area.w - margin - w, r.y, w, h };
        hit = glass_button_group(ui, ID_TOOLS, r, tools, 3);
        if (hit == 0)
                d->favorite = !d->favorite;
        if (hit == 1)
                d->sheet = true;
        if (hit == 2)
                d->alert = true;

        r.y -= h + gap;
        r.w = glass_button_width(ui, VULKUI_ICON_PLAY_ARROW, "Play");
        r.x = area.w / 2 - r.w - gap / 2;
        glass_button(ui, ID_PLAY, r, VULKUI_ICON_PLAY_ARROW, "Play",
                     GLASS_CLEAR);
        r.x += r.w + gap;
        r.w = glass_button_width(ui, 0, "Save");
        if (glass_button(ui, ID_SAVE, r, 0, "Save", GLASS_PROMINENT))
                d->sheet = true;
}

/* ---- the lists ---- */

VulkUIID demo_list(int tab)
{
        return ID_LIST + ((VulkUIID)tab << 16);
}

static VulkUIColumn list_begin(VulkUI *ui, VulkUIRect area, int tab,
                               const char *title)
{
        VulkUIID id = demo_list(tab);
        float margin = vulkui_dp(ui, 16);
        VulkUIColumn c;

        if (area.w > vulkui_dp(ui, 600))
                margin = (area.w - vulkui_dp(ui, 568)) / 2;
        area.x += margin;
        area.w -= 2 * margin;
        c = vulkui_scroll_begin(ui, id, area, vulkui_dp(ui, 12));
        c.y += glass_top_bar_height(ui);
        glass_large_title(ui, &c, title);
        return c;
}

static void list_end(VulkUI *ui, int tab, VulkUIColumn *c, const char *title)
{
        VulkUIID id = demo_list(tab);

        c->y += glass_tab_bar_height(ui);
        vulkui_scroll_end(ui, id, c);
        glass_top_bar(ui, ID_BAR, &(GlassTopBar){ .title = title, .list = id });
}

static void draw_controls(Demo *d, VulkUI *ui, VulkUIRect area)
{
        static const char *const sizes[] = { "Small", "Medium", "Large" };
        const GlassTheme *t = glass_theme(ui);
        VulkUIColumn c = list_begin(ui, area, TAB_CONTROLS, "Controls");
        VulkUIRect r, end, group;
        float h = vulkui_dp(ui, 50), gap = vulkui_dp(ui, 12);

        r = vulkui_next(&c, h);
        glass_field(ui, ID_SEARCH, r, d->search, sizeof d->search,
                    &(GlassField){ .placeholder = "Search",
                                   .icon = VULKUI_ICON_SEARCH,
                                   .end = VULKUI_ICON_MIC,
                                   .flat = true });
        if (d->wants_search)
                vulkui_focus(ui, ID_SEARCH);
        d->wants_search = false;

        group = glass_group(ui, &c, NULL, 2);
        glass_row(ui, ID_ROWS, group, 0, 2,
                  &(GlassRow){ .title = "Wi-Fi",
                               .icon = VULKUI_ICON_WIFI,
                               .icon_back = t->blue,
                               .end = &end });
        glass_switch(ui, ID_WIFI, end, &d->wifi);
        glass_row(ui, ID_ROWS + 1, group, 1, 2,
                  &(GlassRow){ .title = "Airplane mode",
                               .icon = VULKUI_ICON_FLIGHT,
                               .icon_back = t->orange,
                               .end = &end });
        glass_switch(ui, ID_AIRPLANE, end, &d->airplane);

        glass_segments(ui, ID_SIZE, vulkui_next(&c, vulkui_dp(ui, 36)), sizes,
                       3, &d->size);

        group = glass_group(ui, &c, "Volume and light", 2);
        r = (VulkUIRect){ group.x + vulkui_dp(ui, 20), group.y,
                          group.w - vulkui_dp(ui, 40), group.h / 2 };
        glass_slider(ui, ID_VOLUME, r, &d->volume);
        r.y += r.h;
        glass_slider(ui, ID_LIGHT, r, &d->light);

        r = vulkui_next(&c, h);
        if (glass_button(ui, ID_OPEN_ALERT, vulkui_split(r, 0, 2, gap), 0,
                         "Alert", GLASS_REGULAR))
                d->alert = true;
        if (glass_button(ui, ID_OPEN_SHEET, vulkui_split(r, 1, 2, gap), 0,
                         "Sheet", GLASS_PROMINENT))
                d->sheet = true;

        glass_progress(ui, vulkui_next(&c, vulkui_dp(ui, 20)), d->volume);
        glass_spinner(ui, vulkui_next(&c, vulkui_dp(ui, 28)));
        list_end(ui, TAB_CONTROLS, &c, "Controls");
}

static void draw_settings(Demo *d, VulkUI *ui, VulkUIRect area)
{
        static const char *const modes[] = { "System", "Light", "Dark" };
        static const struct {
                const char *title, *detail;
                VulkUIIcon icon;
        } rows[] = { { "Notifications", NULL, VULKUI_ICON_NOTIFICATIONS },
                     { "Sounds", "Chord", VULKUI_ICON_VOLUME_UP },
                     { "Storage", "64 GB", VULKUI_ICON_FOLDER },
                     { "Language", "English", VULKUI_ICON_LANGUAGE },
                     { "Privacy", NULL, VULKUI_ICON_LOCK } };
        const GlassTheme *t = glass_theme(ui);
        const VulkUIColor colors[] = { t->red, t->pink, t->gray, t->blue,
                                       t->indigo };
        VulkUIColumn c = list_begin(ui, area, TAB_SETTINGS, "Settings");
        VulkUIRect r, group;
        int i, k;

        if (glass_account(ui, ID_ACCOUNT, &c,
                          &(GlassAccount){ .name = "Ada Lovelace",
                                           .text = "Account, backup and more",
                                           .initials = "AL" }))
                d->sheet = true;

        r = vulkui_next(&c, vulkui_dp(ui, 36));
        glass_segments(ui, ID_MODE, r, modes, 3, &d->mode);

        /* the accent color */
        r = vulkui_next(&c, vulkui_dp(ui, 44));
        for (i = 0; i < ACCENTS; ++i) {
                VulkUIRect at = vulkui_split(r, i, ACCENTS, 0);
                VulkUIID id = ID_COLORS + (VulkUIID)i;
                float radius = vulkui_spring(
                        ui, id, 0, vulkui_dp(ui, i == d->color ? 18 : 13),
                        VULKUI_SPRING_FAST);

                vulkui_draw_circle(ui, at.x + at.w / 2, at.y + at.h / 2, radius,
                                   accents[i] ? vulkui_rgb(accents[i]) :
                                                t->blue);
                if (vulkui_clicked(ui, id, at))
                        d->color = i;
        }

        for (k = 0; k < 3; ++k) { /* enough to scroll */
                group = glass_group(ui, &c, k ? "More" : NULL, 5);
                for (i = 0; i < 5; ++i)
                        glass_row(ui, ID_ROWS + 10 + (VulkUIID)(k * 5 + i),
                                  group, i, 5,
                                  &(GlassRow){ .title = rows[i].title,
                                               .detail = rows[i].detail,
                                               .icon = rows[i].icon,
                                               .icon_back = colors[i],
                                               .arrow = true });
        }
        group = glass_group(ui, &c, NULL, 1);
        if (glass_row(ui, ID_ROWS + 50, group, 0, 1,
                      &(GlassRow){ .title = "Erase everything",
                                   .destructive = true }))
                d->alert = true;
        list_end(ui, TAB_SETTINGS, &c, "Settings");
}

/* ---- over the pages ---- */

static void draw_modals(Demo *d, VulkUI *ui)
{
        VulkUIRect r;

        if (d->sheet) {
                float h = vulkui_dp(ui, 50), gap = vulkui_dp(ui, 14);
                VulkUIColumn c;

                if (glass_sheet_begin(ui, ID_SHEET, 3 * h + 2 * gap, &r)) {
                        c = (VulkUIColumn){ r.x, r.y, r.w, gap };
                        vulkui_label(ui, VULKUI_GLASS_TITLE_2,
                                     vulkui_next(&c, h), VULKUI_LEFT,
                                     glass_theme(ui)->label, "New album", true);
                        glass_field(ui, ID_NAME, vulkui_next(&c, h), d->name,
                                    sizeof d->name,
                                    &(GlassField){ .placeholder = "Name",
                                                   .flat = true });
                        if (glass_button(ui, ID_CLOSE_SHEET, vulkui_next(&c, h),
                                         0, "Save", GLASS_PROMINENT))
                                d->sheet = false;
                        glass_sheet_end(ui);
                } else {
                        d->sheet = false;
                }
        }
        if (d->alert &&
            glass_alert(ui, ID_ALERT,
                        &(GlassAlert){ .title = "Delete the photo?",
                                       .text = "It goes away from all of your "
                                               "devices.",
                                       .confirm = "Delete",
                                       .dismiss = "Cancel",
                                       .destructive = true }) != GLASS_WAITING)
                d->alert = false;
}

void demo_draw(Demo *d, VulkUI *ui)
{
        static const GlassItem tabs[] = {
                { .label = "Glass", .icon = VULKUI_ICON_PHOTO_LIBRARY },
                { .label = "Controls", .icon = VULKUI_ICON_WIDGETS },
                { .label = "Settings", .icon = VULKUI_ICON_SETTINGS }
        };
        const VulkUIFrame *f = vulkui_current_frame(ui);
        VulkUIRect area = { 0, 0, f->width, f->height };
        bool search = false;

        if (d->made_by != ui)
                d->wallpaper = paint_wallpaper(ui);
        d->made_by = ui;
        glass_set_theme(ui, (GlassMode)d->mode, accents[d->color]);
        /* the picture covers it, and it is dark at the top, under the clock */
        vulkui_set_background(ui, d->tab == TAB_GLASS ?
                                          vulkui_rgb(0x1A2166) :
                                          glass_theme(ui)->background);

        if (d->tab == TAB_GLASS)
                draw_glass_tab(d, ui, area);
        else if (d->tab == TAB_CONTROLS)
                draw_controls(d, ui, area);
        else
                draw_settings(d, ui, area);

        if (f->inset_keyboard <= f->inset_bottom)
                glass_tab_bar(ui, ID_TABS,
                              &(GlassTabBar){ .items = tabs,
                                              .n = 3,
                                              .action = VULKUI_ICON_SEARCH,
                                              .action_clicked = &search },
                              &d->tab);
        if (search) {
                d->tab = TAB_CONTROLS;
                d->wants_search = true;
        }
        draw_modals(d, ui);
}
