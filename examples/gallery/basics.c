/* SPDX-License-Identifier: GPL-3.0-only */
/* The simple widgets, the ones in vulkui.h. */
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

static void buttons(Gallery *g, VulkUI *ui, VulkUIColumn *list)
{
        VulkUIColumn c = section_begin(ui, BUTTONS, list, "Buttons");
        float gap = vulkui_dp(ui, 10);
        VulkUIRect row = vulkui_next(&c, vulkui_dp(ui, VULKUI_BUTTON_HEIGHT));

        if (vulkui_button(ui, BUTTON, vulkui_split(row, 0, 2, gap), "Dialog",
                          VULKUI_PRIMARY, true))
                g->showing = DIALOG;
        if (vulkui_button(ui, BUTTON + 1, vulkui_split(row, 1, 2, gap), "Sheet",
                          VULKUI_NORMAL, true))
                g->showing = SHEET;
        row = vulkui_next(&c, vulkui_dp(ui, VULKUI_BUTTON_HEIGHT));
        vulkui_button(ui, BUTTON + 2, vulkui_split(row, 0, 2, gap), "Danger",
                      VULKUI_DANGER, true);
        vulkui_button(ui, BUTTON + 3, vulkui_split(row, 1, 2, gap), "Disabled",
                      VULKUI_NORMAL, false);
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
        int i;

        g->tab = vulkui_segmented(ui, TAB, vulkui_next(&c, vulkui_dp(ui, 40)),
                                  tabs, 3, g->tab);
        for (i = 0; i < 2; ++i) {
                float h = vulkui_option_height(ui, c.w, about[i]);

                if (vulkui_option(ui, OPTION + (VulkUIID)i, vulkui_next(&c, h),
                                  i == 0 ? "Option with a description" :
                                           "Short option",
                                  about[i], g->option == i, true))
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
        vulkui_slider(ui, SLIDER, vulkui_next(&c, vulkui_dp(ui, 44)),
                      &g->volume);
        if (vulkui_switch(ui, DARK, vulkui_next(&c, vulkui_dp(ui, 48)),
                          "Dark theme", &g->dark))
                g->follow_system = false;
        section_end(ui, VALUES, list, &c);
}

static void typing(Gallery *g, VulkUI *ui, VulkUIColumn *list)
{
        VulkUIColumn c = section_begin(ui, TYPING, list, "Text fields");
        float h = vulkui_dp(ui, VULKUI_TEXT_FIELD_HEIGHT);

        vulkui_text_field(ui, NAME, vulkui_next(&c, h), g->name, sizeof g->name,
                          &(VulkUITextField){ .label = "Name" });
        vulkui_text_field(
                ui, EMAIL, vulkui_next(&c, h), g->email, sizeof g->email,
                &(VulkUITextField){ .label = "Email",
                                    .hint = "someone@example.com",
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
        vulkui_color_picker(
                ui, PICKER,
                vulkui_next(&c, vulkui_dp(ui, VULKUI_COLOR_PICKER_HEIGHT)),
                &g->picker);
        section_end(ui, COLOR, list, &c);
}
