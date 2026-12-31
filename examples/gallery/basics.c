/* SPDX-License-Identifier: GPL-3.0-only */
/* The most common widgets. */
#include <stdio.h>
#include <string.h>

#include "pages.h"

enum {
        BUTTONS = ID_BASICS,
        CHOICES,
        VALUES,
        TYPING,
        COLOR,
        TAB,
        SLIDER,
        DARK,
        NAME,
        EMAIL,
        BUTTON,
        OPTION = BUTTON + 10,
        PICKER = OPTION + 10
};

#define BUTTON_HEIGHT 52 /* dp */
#define FIELD_HEIGHT 56

static void buttons(Gallery *g, VulkUI *ui, VulkUIColumn *list)
{
        VulkUIColumn c = section_begin(ui, BUTTONS, list, "Buttons");
        float gap = vulkui_dp(ui, 10);
        VulkUIRect row = vulkui_next(&c, vulkui_dp(ui, BUTTON_HEIGHT));
        const VulkUITheme *t = vulkui_theme(ui);
        const M3Button tonal = { .style = M3_TONAL };
        const M3Button danger = { .container = t->error_container,
                                  .content = t->on_error_container };
        const M3Button disabled = { .style = M3_TONAL, .disabled = true };

        if (m3_button(ui, BUTTON, vulkui_split(row, 0, 2, gap), "Dialog", NULL))
                g->showing = DIALOG;
        if (m3_button(ui, BUTTON + 1, vulkui_split(row, 1, 2, gap), "Sheet",
                      &tonal))
                g->showing = SHEET;
        row = vulkui_next(&c, vulkui_dp(ui, BUTTON_HEIGHT));
        m3_button(ui, BUTTON + 2, vulkui_split(row, 0, 2, gap), "Danger",
                  &danger);
        m3_button(ui, BUTTON + 3, vulkui_split(row, 1, 2, gap), "Disabled",
                  &disabled);
        section_end(ui, BUTTONS, list, &c);
}

static void choices(Gallery *g, VulkUI *ui, VulkUIColumn *list)
{
        static const char *const tabs[] = { "One", "Two", "Three" };
        static const char *const about[] = {
                "The description can take as many lines as it needs, and the "
                "card grows with it.",
                NULL
        };
        VulkUIColumn c = section_begin(ui, CHOICES, list, "Choices");
        int i, clicked;

        clicked = m3_button_group(ui, TAB, vulkui_next(&c, vulkui_dp(ui, 40)),
                                  &(M3ButtonGroup){ .labels = tabs,
                                                    .n = 3,
                                                    .style = M3_TONAL,
                                                    .connected = true,
                                                    .on = 1u << g->tab });
        if (clicked >= 0)
                g->tab = clicked;
        for (i = 0; i < 2; ++i) {
                float h = m3_option_height(ui, c.w, about[i]);

                if (m3_option(ui, OPTION + (VulkUIID)i, vulkui_next(&c, h),
                              i == 0 ? "Option with a description" :
                                       "Short option",
                              about[i], g->option == i, false))
                        g->option = i;
        }
        section_end(ui, CHOICES, list, &c);
}

static void values(Gallery *g, VulkUI *ui, VulkUIColumn *list)
{
        VulkUIColumn c;
        char text[32];

        snprintf(text, sizeof text, "Slider: %d%%",
                 (int)(g->volume * 100 + 0.5f));
        c = section_begin(ui, VALUES, list, text);
        m3_slider(ui, SLIDER, vulkui_next(&c, vulkui_dp(ui, 44)), &g->volume,
                  NULL);
        if (switch_row(ui, DARK, vulkui_next(&c, vulkui_dp(ui, 48)),
                       "Dark theme", &g->dark))
                g->follow_system = false;
        section_end(ui, VALUES, list, &c);
}

static void typing(Gallery *g, VulkUI *ui, VulkUIColumn *list)
{
        VulkUIColumn c = section_begin(ui, TYPING, list, "Text fields");
        float h = vulkui_dp(ui, FIELD_HEIGHT);

        m3_text_field(ui, NAME, vulkui_next(&c, h), g->name, sizeof g->name,
                      &(M3TextField){ .label = "Name" });
        m3_text_field(ui, EMAIL, vulkui_next(&c, h), g->email, sizeof g->email,
                      &(M3TextField){ .label = "Email",
                                      .placeholder = "someone@example.com",
                                      .input = VULKUI_INPUT_CODE,
                                      .error = g->email[0] != '\0' &&
                                               !strchr(g->email, '@') });
        section_end(ui, TYPING, list, &c);
}

void draw_basics(Gallery *g, VulkUI *ui, VulkUIColumn *list)
{
        VulkUIColumn c;

        buttons(g, ui, list);
        choices(g, ui, list);
        values(g, ui, list);
        typing(g, ui, list);
        c = section_begin(ui, COLOR, list, "The color of the theme");
        m3_color_picker(ui, PICKER,
                        vulkui_next(&c, vulkui_dp(ui, M3_COLOR_PICKER_HEIGHT)),
                        &g->picker);
        section_end(ui, COLOR, list, &c);
}
