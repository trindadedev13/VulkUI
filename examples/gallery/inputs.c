/* SPDX-License-Identifier: GPL-3.0-only */
/* Everything that has a value. */
#include <stdio.h>
#include <string.h>

#include "pages.h"

enum {
        SELECTION = ID_INPUTS,
        SLIDERS,
        CHIPS,
        FIELDS,
        PICKERS,
        NOTIFY,
        LEVEL,
        STEPS,
        BALANCE,
        RANGE,
        PASSWORD,
        PRICE,
        NOTES,
        CITY,
        DATE_BUTTON,
        TIME_BUTTON,
        CHECK = ID_INPUTS + 100,
        RADIO = ID_INPUTS + 200,
        CHIP = ID_INPUTS + 300
};

static void selection(Gallery *g, VulkUI *ui, VulkUIColumn *list)
{
        static const char *const checks[] = { "Wi-Fi only", "While charging" };
        static const char *const radios[] = { "Every day", "Every week",
                                              "Never" };
        const VulkUITheme *t = vulkui_theme(ui);
        VulkUIColumn c = section_begin(ui, SELECTION, list, "Selection");
        bool both = g->checked[0] && g->checked[1];
        M3Check all = both                           ? M3_ON :
                      g->checked[0] || g->checked[1] ? M3_MIXED :
                                                       M3_OFF;
        float box = vulkui_dp(ui, 48);
        VulkUIRect r, mark;
        int i;

        for (i = -1; i < 2; ++i) {
                float in = i < 0 ? 0 : vulkui_dp(ui, 24);

                r = vulkui_next(&c, vulkui_dp(ui, 40));
                mark = (VulkUIRect){ r.x + in, r.y, box, r.h };
                if (i < 0 && m3_tristate_checkbox(ui, CHECK, mark, all,
                                                  &(M3Toggle){ .row = r }))
                        g->checked[0] = g->checked[1] = !both;
                if (i >= 0)
                        m3_checkbox(ui, CHECK + 1 + (VulkUIID)i, mark,
                                    &g->checked[i], &(M3Toggle){ .row = r });
                r.x += in + box;
                r.w -= in + box;
                vulkui_label(ui, VULKUI_BODY_LARGE, r, VULKUI_LEFT,
                             t->on_surface,
                             i < 0 ? "Download the updates" : checks[i], false);
        }
        for (i = 0; i < 3; ++i) {
                r = vulkui_next(&c, vulkui_dp(ui, 40));
                mark = (VulkUIRect){ r.x, r.y, box, r.h };
                if (m3_radio_button(ui, RADIO + (VulkUIID)i, mark,
                                    g->radio == i, &(M3Toggle){ .row = r }))
                        g->radio = i;
                r.x += box;
                r.w -= box;
                vulkui_label(ui, VULKUI_BODY_LARGE, r, VULKUI_LEFT,
                             t->on_surface, radios[i], false);
        }
        r = vulkui_next(&c, vulkui_dp(ui, 48));
        vulkui_label(ui, VULKUI_BODY_LARGE, r, VULKUI_LEFT, t->on_surface,
                     "Notifications", false);
        mark = r;
        mark.w = vulkui_dp(ui, 52);
        mark.x = r.x + r.w - mark.w;
        m3_switch(ui, NOTIFY, mark, &g->notify,
                  &(M3Toggle){ .icon = VULKUI_ICON_CHECK,
                               .off_icon = VULKUI_ICON_CLOSE,
                               .row = r });
        section_end(ui, SELECTION, list, &c);
}

static void sliders(Gallery *g, VulkUI *ui, VulkUIColumn *list)
{
        VulkUIColumn c = section_begin(ui, SLIDERS, list, "Sliders");
        float h = vulkui_dp(ui, 44);
        char label[8];

        snprintf(label, sizeof label, "%d", (int)(g->level * 10 + 0.5f));
        caption(ui, &c, "With steps, and the value while it moves");
        m3_slider(ui, STEPS, vulkui_next(&c, h), &g->level,
                  &(M3Slider){ .steps = 9, .label = label });
        caption(ui, &c, "Centered");
        m3_slider(ui, BALANCE, vulkui_next(&c, h), &g->balance,
                  &(M3Slider){ .centered = true });
        caption(ui, &c, "Range");
        m3_range_slider(ui, RANGE, vulkui_next(&c, h), &g->from, &g->to, NULL);
        caption(ui, &c, "Thicker");
        m3_slider(ui, LEVEL, vulkui_next(&c, vulkui_dp(ui, 68)), &g->volume,
                  &(M3Slider){ .thickness = 56 });
        section_end(ui, SLIDERS, list, &c);
}

static void chips(Gallery *g, VulkUI *ui, VulkUIColumn *list)
{
        static const char *const filters[] = { "Photos", "Videos", "Music",
                                               "Documents" };
        VulkUIColumn c = section_begin(ui, CHIPS, list, "Chips");
        VulkUIRow row = {
                c.x, c.y, vulkui_dp(ui, 32), vulkui_dp(ui, 8), c.w, 0
        };
        M3Chip look = { .icon = VULKUI_ICON_EVENT };
        bool remove = false;
        int i;

        m3_chip(ui, CHIP,
                vulkui_next_in_row(&row,
                                   m3_chip_width(ui, CHIP, "Assist", &look)),
                "Assist", &look);
        for (i = 0; i < 4; ++i) {
                VulkUIID id = CHIP + 1 + (VulkUIID)i;

                look = (M3Chip){ .style = M3_CHIP_FILTER,
                                 .on = g->chips >> i & 1 };
                if (m3_chip(ui, id,
                            vulkui_next_in_row(&row,
                                               m3_chip_width(ui, id, filters[i],
                                                             &look)),
                            filters[i], &look))
                        g->chips ^= 1u << i;
        }
        if (g->typed_chip) {
                look = (M3Chip){ .style = M3_CHIP_INPUT,
                                 .icon = VULKUI_ICON_PERSON,
                                 .trailing_icon = VULKUI_ICON_CLOSE,
                                 .trailing_clicked = &remove };
                m3_chip(ui, CHIP + 10,
                        vulkui_next_in_row(&row, m3_chip_width(ui, CHIP + 10,
                                                               "Ana", &look)),
                        "Ana", &look);
                g->typed_chip = !remove;
        }
        look = (M3Chip){ .style = M3_CHIP_SUGGESTION, .elevated = true };
        if (m3_chip(ui, CHIP + 11,
                    vulkui_next_in_row(&row,
                                       m3_chip_width(ui, CHIP + 11,
                                                     "Suggestion", &look)),
                    "Suggestion", &look))
                g->typed_chip = true;
        c.y = row.y + row.h + c.gap;
        section_end(ui, CHIPS, list, &c);
}

/* gives the field the height that it needs */
static bool field(VulkUI *ui, VulkUIID id, VulkUIColumn *c, char *text,
                  size_t size, const M3TextField *look)
{
        return m3_text_field(
                ui, id, vulkui_next(c, m3_text_field_height(ui, c->w, look)),
                text, size, look);
}

static void fields(Gallery *g, VulkUI *ui, VulkUIColumn *list)
{
        static const char *const cities[] = { "Fortaleza",      "Lisboa",
                                              "Mumbai",         "New York",
                                              "Rio de Janeiro", "Tokyo" };
        VulkUIColumn c = section_begin(ui, FIELDS, list, "Text fields");
        M3TextField look = { .outlined = true, .label = "City" };
        bool show = false;

        field(ui, PRICE, &c, g->price, sizeof g->price,
              &(M3TextField){ .label = "Price",
                              .prefix = "$",
                              .suffix = "/month",
                              .icon = VULKUI_ICON_PAYMENTS,
                              .supporting = "Without taxes",
                              .limit = 6,
                              .input = VULKUI_INPUT_CODE,
                              .error = strlen(g->price) > 6 });
        field(ui, PASSWORD, &c, g->password, sizeof g->password,
              &(M3TextField){ .outlined = true,
                              .label = "Password",
                              .password = !g->show_password,
                              .icon = VULKUI_ICON_LOCK,
                              .trailing_icon =
                                      g->show_password ?
                                              VULKUI_ICON_VISIBILITY_OFF :
                                              VULKUI_ICON_VISIBILITY,
                              .trailing_clicked = &show });
        if (show)
                g->show_password = !g->show_password;
        field(ui, NOTES, &c, g->notes, sizeof g->notes,
              &(M3TextField){ .outlined = true, .label = "Notes", .lines = 3 });
        m3_select(ui, CITY,
                  vulkui_next(&c, m3_text_field_height(ui, c.w, &look)), cities,
                  6, &g->city, &look);
        section_end(ui, FIELDS, list, &c);
}

static void pickers(Gallery *g, VulkUI *ui, VulkUIColumn *list)
{
        VulkUIColumn c = section_begin(ui, PICKERS, list, "Date and time");
        VulkUIRect r = vulkui_next(&c, vulkui_dp(ui, 40));
        float gap = vulkui_dp(ui, 8);
        char text[32];

        snprintf(text, sizeof text, "%04d-%02d-%02d", g->date.year,
                 g->date.month, g->date.day);
        if (m3_button(ui, DATE_BUTTON, vulkui_split(r, 0, 2, gap), text,
                      &(M3Button){ .style = M3_OUTLINED,
                                   .icon = VULKUI_ICON_CALENDAR_TODAY }))
                g->showing = DATE;
        snprintf(text, sizeof text, "%02d:%02d", g->time.hour, g->time.minute);
        if (m3_button(ui, TIME_BUTTON, vulkui_split(r, 1, 2, gap), text,
                      &(M3Button){ .style = M3_OUTLINED,
                                   .icon = VULKUI_ICON_SCHEDULE }))
                g->showing = TIME;
        section_end(ui, PICKERS, list, &c);
}

void draw_inputs(Gallery *g, VulkUI *ui, VulkUIColumn *list)
{
        selection(g, ui, list);
        sliders(g, ui, list);
        chips(g, ui, list);
        fields(g, ui, list);
        pickers(g, ui, list);
}
