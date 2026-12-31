/* SPDX-License-Identifier: GPL-3.0-only */
/* A program with everything that is adaptive: it is of Liquid Glass or of Material
 * 3, and nothing here asks which. */
#include <stdio.h>
#include <string.h>

#include "form.h"

enum {
        ID_LIST = 1, /* one for each place */
        ID_BAR = 5,
        ID_DRAWER,
        ID_DRAWER_ITEM, /* and the ones after it */

        ID_CARD = 20,
        ID_NAME,
        ID_NOTES,
        ID_BACKUP,
        ID_QUALITY,
        ID_PLAN, /* and the one after it */
        ID_SAVE = 30,

        ID_ERASE,
        ID_OFF,
        ID_MENU,
        ID_SHEET,
        ID_SHEET_DONE,
        ID_DIALOG,
        ID_MESSAGE,

        ID_SEARCH = 50,
        ID_TABS,
        ID_GROUP,
        ID_ICON, /* and the two after it */
        ID_CHECK = 60,
        ID_RADIO, /* and the one after it */
        ID_CHIP = 65, /* and the two after it */
        ID_RANGE = 70,
        ID_PROGRESS,
        ID_SPINNER,
        ID_SLIDES,
        ID_DAYS,
        ID_KINDS,
        ID_SPLIT,
        ID_SPLIT_MENU,
        ID_TIP,

        ID_LOOK = 80,
        ID_WIFI,
        ID_BLUETOOTH,
        ID_LANGUAGE,
        ID_DATE,
        ID_TIME,
        ID_DARK,
        ID_REFRESH,
        ID_ASK_DATE,
        ID_ASK_TIME,
        ID_FIND,
        ID_FOUND, /* and the ones after it */
};

Form form_start(void)
{
        return (Form){ .backup = true,
                       .quality = 0.6f,
                       .check = true,
                       .chips = { true },
                       .from = 0.25f,
                       .to = 0.7f,
                       .wifi = true,
                       .date = { 2027, 3, 14 },
                       .time = { 9, 41 } };
}

VulkUIID form_list(int place)
{
        return ID_LIST + (VulkUIID)place;
}

static VulkUIRect next(VulkUI *ui, VulkUIColumn *c, float dp)
{
        return vulkui_next(c, vulkui_dp(ui, dp));
}

/* ---- the album ---- */

static void draw_card(Form *f, VulkUI *ui, VulkUIColumn *page)
{
        VulkUIColumn c =
                vulkui_card_begin(ui, ID_CARD, page, vulkui_dp(ui, 12));

        vulkui_text_field(ui, ID_NAME, next(ui, &c, 56), f->name,
                          sizeof f->name,
                          &(VulkUITextField){ .label = "Name of the album" });
        vulkui_text_field(ui, ID_NOTES, next(ui, &c, 104), f->notes,
                          sizeof f->notes,
                          &(VulkUITextField){ .label = "Notes", .lines = 3 });
        vulkui_switch(ui, ID_BACKUP, next(ui, &c, 48), "Backup", &f->backup);
        vulkui_slider(ui, ID_QUALITY, next(ui, &c, 48), &f->quality);
        vulkui_card_end(ui, ID_CARD, page, &c);
}

/* What opens over the page. It is drawn after it. */
static void draw_over(Form *f, VulkUI *ui, VulkUIRect more)
{
        static const VulkUIItem items[] = {
                { .label = "Share", .icon = VULKUI_ICON_SHARE },
                { .label = "Favorite", .icon = VULKUI_ICON_FAVORITE },
                { .label = "Erase...",
                  .icon = VULKUI_ICON_DELETE,
                  .destructive = true,
                  .divider = true }
        };
        float h = vulkui_dp(ui, VULKUI_BUTTON_HEIGHT);
        VulkUIRect r;
        VulkUIColumn c;

        if (vulkui_menu(ui, ID_MENU, more, items, 3, &f->menu) == 2)
                f->dialog = true;
        if (f->sheet)
                f->sheet = vulkui_modal_begin(ui, ID_SHEET, VULKUI_SHEET,
                                              vulkui_dp(ui, 320), 2 * h, &r);
        if (f->sheet) {
                c = (VulkUIColumn){ r.x, r.y, r.w, 0 };
                vulkui_label(ui, VULKUI_TITLE_LARGE, next(ui, &c, 32),
                             VULKUI_LEFT, vulkui_theme(ui)->on_surface, "Saved",
                             true);
                c.y = r.y + h;
                if (vulkui_button(ui, ID_SHEET_DONE, vulkui_next(&c, h), "Done",
                                  VULKUI_PRIMARY, true)) {
                        f->sheet = false;
                        f->message = true;
                }
                vulkui_modal_end(ui);
        }
        if (f->dialog) {
                VulkUIAnswer a = vulkui_alert(
                        ui, ID_DIALOG,
                        &(VulkUIAlert){ .title = "Erase the album?",
                                        .text = "It cannot be undone.",
                                        .confirm = "Erase",
                                        .dismiss = "Cancel",
                                        .destructive = true });

                f->erased |= a == VULKUI_CONFIRMED;
                f->dialog = a == VULKUI_WAITING;
        }
        if (f->message) {
                r = vulkui_page_area(ui, true);
                f->message = vulkui_message(ui, ID_MESSAGE, r,
                                            "The album was saved",
                                            "Undo") == VULKUI_WAITING;
        }
}

static void draw_album(Form *f, VulkUI *ui)
{
        static const char *const plans[][2] = {
                { "Only here", "The photos stay in this device" },
                { "Everywhere", "They go to all of your devices" }
        };
        static const VulkUIItem actions[] = {
                { .label = "Places", .icon = VULKUI_ICON_MENU },
                { .label = "More", .icon = VULKUI_ICON_MORE_HORIZ }
        };
        const VulkUIPage page = { .title = "New album",
                                  .actions = actions,
                                  .n = 2,
                                  .navigation = true };
        const VulkUIFrame *frame = vulkui_current_frame(ui);
        float gap = vulkui_dp(ui, 12), h = vulkui_dp(ui, VULKUI_BUTTON_HEIGHT);
        float side = vulkui_dp(ui, 44);
        VulkUIColumn c = vulkui_page_begin(ui, form_list(PLACE_ALBUM), &page);
        VulkUIRect r;
        int i;

        draw_card(f, ui, &c);
        for (i = 0; i < 2; ++i) {
                r = vulkui_next(&c, vulkui_option_height(ui, c.w, plans[i][1]));
                if (vulkui_option(ui, ID_PLAN + (VulkUIID)i, r, plans[i][0],
                                  plans[i][1], f->plan == i, true))
                        f->plan = i;
        }
        if (vulkui_button(ui, ID_SAVE, vulkui_next(&c, h), "Save",
                          VULKUI_PRIMARY, true)) {
                ++f->saved;
                f->sheet = true;
        }
        r = vulkui_next(&c, h);
        vulkui_button(ui, ID_OFF, vulkui_split(r, 0, 2, gap), "Not now",
                      VULKUI_NORMAL, false);
        if (vulkui_button(ui, ID_ERASE, vulkui_split(r, 1, 2, gap), "Erase...",
                          VULKUI_DANGER, true))
                f->dialog = true;
        i = vulkui_page_end(ui, form_list(PLACE_ALBUM), &c, &page);
        f->drawer |= i == 0;
        f->menu |= i == 1;
        /* the last action of the bar */
        r = (VulkUIRect){ frame->width - vulkui_dp(ui, 16) - side,
                          frame->inset_top + vulkui_dp(ui, 4), side, side };
        draw_over(f, ui, r);
}

/* ---- the widgets ---- */

static void draw_choices(Form *f, VulkUI *ui, VulkUIColumn *c)
{
        static const char *const names[] = { "People", "Food", "Trips" };
        VulkUIRect r = next(ui, c, 48);
        VulkUIRow row;
        int i;

        vulkui_checkbox(ui, ID_CHECK, vulkui_split(r, 0, 2, 0), "Only the best",
                        &f->check);
        i = f->chips[0] + f->chips[1] + f->chips[2];
        if (vulkui_mixed_checkbox(ui, ID_KINDS, vulkui_split(r, 1, 2, 0),
                                  "All kinds",
                                  i == 0 ? VULKUI_UNCHECKED :
                                  i == 3 ? VULKUI_CHECKED :
                                           VULKUI_MIXED))
                f->chips[0] = f->chips[1] = f->chips[2] = i < 3;
        r = next(ui, c, 48);
        for (i = 0; i < 2; ++i)
                if (vulkui_radio(ui, ID_RADIO + (VulkUIID)i,
                                 vulkui_split(r, i, 2, 0),
                                 i ? "By name" : "By date", f->radio == i))
                        f->radio = i;
        r = next(ui, c, 32);
        row = (VulkUIRow){
                .x = r.x, .y = r.y, .h = r.h, .gap = vulkui_dp(ui, 8)
        };
        for (i = 0; i < 3; ++i) {
                VulkUIID id = ID_CHIP + (VulkUIID)i;
                float w = vulkui_chip_width(ui, id, names[i], f->chips[i]);

                f->chips[i] ^= vulkui_chip(ui, id, vulkui_next_in_row(&row, w),
                                           names[i], f->chips[i]);
        }
}

static void draw_photos(VulkUI *ui, VulkUIRect r)
{
        static const uint32_t colors[] = { 0xE57373, 0xFFB74D, 0x81C784,
                                           0x4FC3F7, 0x9575CD, 0xF06292 };
        VulkUISlides s = vulkui_carousel(ui, ID_SLIDES, r, 6);

        while (vulkui_next_slide(ui, &s))
                vulkui_draw_rect(ui, s.whole, 0, vulkui_rgb(colors[s.i]));
}

static void draw_widgets(Form *f, VulkUI *ui)
{
        static const char *const tabs[] = { "Photos", "Days", "Loading" };
        static const VulkUIItem group[] = { { .icon = VULKUI_ICON_EDIT },
                                            { .icon = VULKUI_ICON_SHARE },
                                            { .icon = VULKUI_ICON_FAVORITE },
                                            { .icon = VULKUI_ICON_DELETE,
                                              .destructive = true } };
        static const VulkUIItem ways[] = {
                { .label = "Copy the link", .icon = VULKUI_ICON_LINK },
                { .label = "Send", .icon = VULKUI_ICON_SEND }
        };
        const VulkUIPage page = { .title = "Widgets", .navigation = true };
        VulkUIColumn c = vulkui_page_begin(ui, form_list(PLACE_WIDGETS), &page);
        VulkUIRect r, tip, share;
        int hit;

        vulkui_search(ui, ID_SEARCH, next(ui, &c, 52), f->search,
                      sizeof f->search, "Search");
        f->tab = vulkui_tabs(ui, ID_TABS, next(ui, &c, 48), tabs, 3, f->tab);
        if (f->tab == 0) {
                draw_photos(ui, next(ui, &c, 160));
        } else if (f->tab == 1) {
                vulkui_date_picker(ui, ID_DAYS,
                                   vulkui_next(&c,
                                               vulkui_date_picker_height(ui)),
                                   &f->date, NULL);
        } else {
                vulkui_progress(ui, ID_PROGRESS, next(ui, &c, 24), f->to);
                vulkui_spinner(ui, ID_SPINNER, next(ui, &c, 48));
        }
        draw_choices(f, ui, &c);
        vulkui_range_slider(ui, ID_RANGE, next(ui, &c, 48), &f->from, &f->to);
        vulkui_divider(ui, next(ui, &c, 8));
        r = next(ui, &c, 48);
        hit = vulkui_button_group(ui, ID_GROUP, r, group, 4);
        if (hit >= 0)
                f->clicked = hit + 1;
        r = next(ui, &c, 48);
        r.w = r.h;
        vulkui_icon_button(ui, ID_ICON, r, VULKUI_ICON_ADD, VULKUI_PRIMARY,
                           true);
        vulkui_tooltip(ui, ID_ICON, r, "Add a photo");
        r.x += r.w + vulkui_dp(ui, 12);
        if (vulkui_icon_button(ui, ID_ICON + 1, r, VULKUI_ICON_INFO,
                               VULKUI_NORMAL, true))
                f->tip = true;
        tip = r;
        r.x += r.w + vulkui_dp(ui, 12);
        vulkui_icon_button(ui, ID_ICON + 2, r, VULKUI_ICON_EDIT, VULKUI_NORMAL,
                           false);
        r.x += r.w + vulkui_dp(ui, 12);
        r.w = vulkui_dp(ui, 148);
        vulkui_split_button(ui, ID_SPLIT, r, "Share", VULKUI_NORMAL, &f->share);
        share = r;
        c.y += vulkui_dp(ui, 72); /* for the button over it */
        vulkui_page_end(ui, form_list(PLACE_WIDGETS), &c, &page);
        vulkui_menu(ui, ID_SPLIT_MENU, share, ways, 2, &f->share);
        vulkui_rich_tooltip(
                ui, ID_TIP, tip,
                &(VulkUIRichTooltip){ .title = "Photos",
                                      .text = "They are sorted by what is in "
                                              "them.",
                                      .action = "Got it" },
                &f->tip);
        r = vulkui_page_area(ui, true);
        if (vulkui_floating_button(ui, ID_SHEET, r, VULKUI_ICON_ADD, "New"))
                f->place = PLACE_ALBUM;
}

/* ---- the settings ---- */

static void draw_rows(Form *f, VulkUI *ui, VulkUIColumn *c)
{
        char date[32], time[16];
        bool dark = f->appearance == VULKUI_ALWAYS_DARK;
        VulkUIRows rows = vulkui_rows_begin(ui, c, "Network", 2);

        vulkui_row(ui, ID_WIFI, &rows,
                   &(VulkUIRowLook){ .title = "Wi-Fi",
                                     .icon = VULKUI_ICON_WIFI,
                                     .toggle = &f->wifi });
        vulkui_row(ui, ID_BLUETOOTH, &rows,
                   &(VulkUIRowLook){ .title = "Bluetooth",
                                     .icon = VULKUI_ICON_BLUETOOTH,
                                     .toggle = &f->bluetooth });

        snprintf(date, sizeof date, "%d-%02d-%02d", f->date.year, f->date.month,
                 f->date.day);
        snprintf(time, sizeof time, "%02d:%02d", f->time.hour, f->time.minute);
        rows = vulkui_rows_begin(ui, c, "Reminder", 3);
        f->ask_date |= vulkui_row(ui, ID_DATE, &rows,
                                  &(VulkUIRowLook){ .title = "Date",
                                                    .detail = date,
                                                    .icon = VULKUI_ICON_EVENT,
                                                    .opens = true });
        f->ask_time |=
                vulkui_row(ui, ID_TIME, &rows,
                           &(VulkUIRowLook){ .title = "Time",
                                             .detail = time,
                                             .icon = VULKUI_ICON_SCHEDULE,
                                             .opens = true });
        if (vulkui_row(ui, ID_DARK, &rows,
                       &(VulkUIRowLook){ .title = "Always dark",
                                         .icon = VULKUI_ICON_DARK_MODE,
                                         .toggle = &dark }))
                f->appearance = dark ? VULKUI_ALWAYS_DARK :
                                       VULKUI_FOLLOW_SYSTEM;
}

static void draw_search(Form *f, VulkUI *ui, VulkUIRect r)
{
        static const char *const all[] = { "Wi-Fi", "Bluetooth", "Date", "Time",
                                           "Language" };
        VulkUIRect results;
        int i, n = 0, found[5];

        if (!vulkui_search_begin(ui, ID_FIND, r, f->find, sizeof f->find,
                                 &f->finding, "Search the settings", &results))
                return;
        for (i = 0; i < 5; ++i) /* a real one would not care about capitals */
                if (strstr(all[i], f->find))
                        found[n++] = i;
        if (n > 0) {
                VulkUIColumn c = { results.x, results.y, results.w, 0 };
                VulkUIRows rows = vulkui_rows_begin(ui, &c, "Found", n);

                for (i = 0; i < n; ++i)
                        if (vulkui_row(ui, ID_FOUND + (VulkUIID)found[i], &rows,
                                       &(VulkUIRowLook){ .title = all[found[i]],
                                                         .opens = true }))
                                f->finding = false;
        }
        vulkui_search_end(ui);
}

static void draw_settings(Form *f, VulkUI *ui)
{
        static const char *const looks[] = { "System", "Material", "Glass" };
        static const char *const languages[] = { "English", "Portuguese",
                                                 "Spanish" };
        const VulkUIPage page = { .title = "Settings",
                                  .back = true,
                                  .navigation = true };
        const VulkUIFrame *frame = vulkui_current_frame(ui);
        VulkUIID list = form_list(PLACE_SETTINGS);
        VulkUIColumn c = vulkui_page_begin(ui, list, &page);
        VulkUIRect area = vulkui_page_area(ui, true);

        area.y += frame->inset_top;
        area.h -= frame->inset_top;
        draw_search(f, ui, next(ui, &c, 52));
        f->look = vulkui_segmented(ui, ID_LOOK, next(ui, &c, 48), looks, 3,
                                   f->look);
        draw_rows(f, ui, &c);
        vulkui_select(ui, ID_LANGUAGE, next(ui, &c, 56), "Language", languages,
                      3, &f->language);
        if (vulkui_page_end(ui, list, &c, &page) == VULKUI_BACK)
                f->place = PLACE_ALBUM;

        if (vulkui_pull_to_refresh(ui, ID_REFRESH, area, list, &f->refreshing))
                f->refreshed = frame->time;
        if (f->refreshing) { /* a real program would be loading something */
                f->refreshing = frame->time < f->refreshed + 2;
                vulkui_animate_after(ui, 0.1f);
        }
        if (f->ask_date)
                f->ask_date = vulkui_date_dialog(ui, ID_ASK_DATE, &f->date,
                                                 NULL) == VULKUI_WAITING;
        if (f->ask_time)
                f->ask_time = vulkui_time_dialog(ui, ID_ASK_TIME, &f->time,
                                                 NULL) == VULKUI_WAITING;
}

/* ---- all of it ---- */

void form_draw(Form *f, VulkUI *ui)
{
        const VulkUIItem places[] = {
                { .label = "Album", .icon = VULKUI_ICON_IMAGE },
                { .label = "Widgets",
                  .icon = VULKUI_ICON_WIDGETS,
                  .badge = f->clicked ? NULL : "4" },
                { .label = "Settings", .icon = VULKUI_ICON_SETTINGS }
        };
        VulkUIColumn c;
        int i;

        /* A real program only needs vulkui_adaptive(ui, NULL). */
        vulkui_adaptive(ui, &(VulkUIAdaptive){
                                    .look = (VulkUILook)f->look,
                                    .appearance =
                                            (VulkUIAppearance)f->appearance });
        if (f->place == PLACE_ALBUM)
                draw_album(f, ui);
        else if (f->place == PLACE_WIDGETS)
                draw_widgets(f, ui);
        else
                draw_settings(f, ui);
        vulkui_navigation_bar(ui, ID_BAR, places, 3, &f->place);

        if (vulkui_drawer_begin(ui, ID_DRAWER, &f->drawer, &c)) {
                for (i = 0; i < 3; ++i) {
                        VulkUIItem item = places[i];

                        item.on = f->place == i;
                        if (vulkui_drawer_item(ui, ID_DRAWER_ITEM + (VulkUIID)i,
                                               next(ui, &c, 56), &item)) {
                                f->place = i;
                                f->drawer = false;
                        }
                }
                vulkui_drawer_end(ui);
        }
}
