/* SPDX-License-Identifier: GPL-3.0-only */
/* What tells how things are going. */
#include <stdio.h>

#include "pages.h"

enum {
        PROGRESS = ID_FEEDBACK,
        WAITING,
        MESSAGES,
        BADGES,
        VALUE,
        SNACKBAR,
        ALERT_BUTTON,
        TIP,
        BAR = ID_FEEDBACK + 100,
        CIRCLE = ID_FEEDBACK + 200
};

static void progress(Gallery *g, VulkUI *ui, VulkUIColumn *list)
{
        VulkUIColumn c = section_begin(ui, PROGRESS, list, "Progress");
        VulkUIRect r;
        int i;

        m3_slider(ui, VALUE, vulkui_next(&c, vulkui_dp(ui, 44)), &g->progress,
                  NULL);
        for (i = 0; i < 4; ++i)
                m3_linear_progress(ui, BAR + (VulkUIID)i,
                                   vulkui_next(&c, vulkui_dp(ui, 12)),
                                   i < 2 ? g->progress : M3_INDETERMINATE,
                                   &(M3Progress){ .wavy = i % 2 == 1 });
        r = vulkui_next(&c, vulkui_dp(ui, 56));
        for (i = 0; i < 4; ++i)
                m3_circular_progress(ui, CIRCLE + (VulkUIID)i,
                                     vulkui_split(r, i, 4, 0),
                                     i < 2 ? g->progress : M3_INDETERMINATE,
                                     &(M3Progress){ .wavy = i % 2 == 1 });
        section_end(ui, PROGRESS, list, &c);
}

static void waiting(VulkUI *ui, VulkUIColumn *list)
{
        VulkUIColumn c = section_begin(ui, WAITING, list, "Loading");
        VulkUIRect r;

        caption(ui, &c, "Pull the page down to see it there too.");
        r = vulkui_next(&c, vulkui_dp(ui, 56));
        m3_loading(ui, CIRCLE + 10, vulkui_split(r, 0, 2, 0), M3_INDETERMINATE,
                   false);
        m3_loading(ui, CIRCLE + 11, vulkui_split(r, 1, 2, 0), M3_INDETERMINATE,
                   true);
        section_end(ui, WAITING, list, &c);
}

static void messages(Gallery *g, VulkUI *ui, VulkUIColumn *list)
{
        VulkUIColumn c = section_begin(ui, MESSAGES, list, "Messages");
        VulkUIRect r = vulkui_next(&c, vulkui_dp(ui, 40)), one;
        float gap = vulkui_dp(ui, 8);

        if (m3_button(ui, SNACKBAR, vulkui_split(r, 0, 3, gap), "Snackbar",
                      &(M3Button){ .style = M3_TONAL })) {
                g->snackbar = true;
                ++g->snackbars;
        }
        if (m3_button(ui, ALERT_BUTTON, vulkui_split(r, 1, 3, gap), "Alert",
                      &(M3Button){ .style = M3_TONAL }))
                g->showing = ALERT;
        one = vulkui_split(r, 2, 3, gap);
        if (m3_button(ui, TIP, one, "Tooltip",
                      &(M3Button){ .style = M3_TONAL }))
                g->tip = true;
        if (m3_rich_tooltip(
                    ui, TIP + 100, one,
                    &(M3RichTooltip){ .title = "Rich tooltip",
                                      .text = "It has a title, a few lines "
                                              "of text and maybe a button.",
                                      .action = "Got it" },
                    &g->tip))
                g->tip = false;
        section_end(ui, MESSAGES, list, &c);
}

static void badges(VulkUI *ui, VulkUIColumn *list)
{
        static const VulkUIIcon icons[] = { VULKUI_ICON_MAIL, VULKUI_ICON_CHAT,
                                            VULKUI_ICON_NOTIFICATIONS };
        static const char *const texts[] = { "", "3", "99+" };
        VulkUIColumn c = section_begin(ui, BADGES, list, "Badges");
        VulkUIRect r = vulkui_next(&c, vulkui_dp(ui, 32));
        int i;

        for (i = 0; i < 3; ++i) {
                VulkUIRect icon = vulkui_middle(vulkui_split(r, i, 3, 0),
                                                vulkui_dp(ui, 24),
                                                vulkui_dp(ui, 24));

                vulkui_icon(ui, icons[i], icon,
                            vulkui_theme(ui)->on_surface_variant);
                m3_badge(ui, icon, texts[i]);
        }
        section_end(ui, BADGES, list, &c);
}

void draw_feedback(Gallery *g, VulkUI *ui, VulkUIColumn *list)
{
        progress(g, ui, list);
        waiting(ui, list);
        messages(g, ui, list);
        badges(ui, list);
}
