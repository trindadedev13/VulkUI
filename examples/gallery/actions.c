/* SPDX-License-Identifier: GPL-3.0-only */
/* Everything that is pressed to do something. */
#include "pages.h"

enum {
        BUTTONS = ID_ACTIONS,
        SIZES,
        ICONS,
        GROUPS,
        MORE,
        GROUP,
        CONNECTED,
        SEGMENTS,
        SPLIT,
        SPLIT_MENU,
        TOOLBAR,
        BUTTON = ID_ACTIONS + 100,
        SIZE = ID_ACTIONS + 200,
        ICON = ID_ACTIONS + 300
};

static void buttons(VulkUI *ui, VulkUIColumn *list)
{
        static const char *const labels[] = { "Filled", "Tonal", "Elevated",
                                              "Outlined", "Text" };
        static const VulkUIIcon icons[] = { VULKUI_ICON_ADD, VULKUI_ICON_EDIT,
                                            VULKUI_ICON_SHARE,
                                            VULKUI_ICON_DOWNLOAD, 0 };
        VulkUIColumn c = section_begin(ui, BUTTONS, list, "Styles");
        VulkUIRow row = {
                c.x, c.y, vulkui_dp(ui, 40), vulkui_dp(ui, 8), c.w, 0
        };
        int i;

        for (i = 0; i < 15; ++i) {
                M3Button look = { .style = (M3ButtonStyle)(i % 5),
                                  .icon = i / 5 == 1 ? icons[i % 5] : 0,
                                  .disabled = i / 5 == 2 };
                float w = m3_button_width(ui, labels[i % 5], &look);

                m3_button(ui, BUTTON + (VulkUIID)i, vulkui_next_in_row(&row, w),
                          labels[i % 5], &look);
        }
        c.y = row.y + row.h + c.gap;
        section_end(ui, BUTTONS, list, &c);
}

static void sizes(VulkUI *ui, VulkUIColumn *list)
{
        static const M3Size all[] = { M3_XSMALL, M3_SMALL, M3_MEDIUM,
                                      M3_LARGE };
        static const char *const names[] = { "Extra small", "Small", "Medium",
                                             "Large" };
        VulkUIColumn c = section_begin(ui, SIZES, list, "Sizes and shapes");
        int i;

        caption(ui, &c, "The corners change while they are pressed.");
        for (i = 0; i < 4; ++i) {
                M3Button look = { .size = all[i],
                                  .square = i % 2 == 1,
                                  .icon = VULKUI_ICON_STAR };
                float h = m3_button_height(ui, all[i]);
                VulkUIRect r = vulkui_next(&c, h);

                r.w = 0;
                m3_button(ui, SIZE + (VulkUIID)i, r, names[i], &look);
        }
        section_end(ui, SIZES, list, &c);
}

static void icon_buttons(Gallery *g, VulkUI *ui, VulkUIColumn *list)
{
        static const M3Width widths[] = { M3_NARROW, M3_UNIFORM, M3_WIDE };
        VulkUIColumn c = section_begin(ui, ICONS, list, "Icon buttons");
        VulkUIRect r;
        float gap = vulkui_dp(ui, 8);
        int i, j;

        for (j = 0; j < 2; ++j) {
                r = vulkui_next(&c, vulkui_dp(ui, 48));
                for (i = 0; i < 4; ++i) {
                        M3IconButton look = { .style = (M3IconStyle)i,
                                              .toggle = j == 0,
                                              .on = g->favorite,
                                              .width = widths[i % 3] };
                        VulkUIID id = ICON + (VulkUIID)(j * 10 + i);

                        r.w = m3_icon_button_width(ui, &look);
                        if (m3_icon_button(ui, id, r,
                                           j ? VULKUI_ICON_SETTINGS :
                                               VULKUI_ICON_FAVORITE,
                                           &look) &&
                            j == 0)
                                g->favorite = !g->favorite;
                        m3_tooltip(ui, id, r, j ? "Settings" : "Favorite");
                        r.x += r.w + gap;
                }
        }
        section_end(ui, ICONS, list, &c);
}

static void groups(Gallery *g, VulkUI *ui, VulkUIColumn *list)
{
        static const char *const days[] = { "Day", "Week", "Month" };
        static const VulkUIIcon styles[] = { VULKUI_ICON_FORMAT_BOLD,
                                             VULKUI_ICON_FORMAT_ITALIC,
                                             VULKUI_ICON_FORMAT_UNDERLINED };
        VulkUIColumn c = section_begin(ui, GROUPS, list, "Groups");
        int hit;

        caption(ui, &c, "A pressed one pushes its neighbors.");
        hit = m3_button_group(ui, GROUP, vulkui_next(&c, vulkui_dp(ui, 40)),
                              &(M3ButtonGroup){ .labels = days,
                                                .n = 3,
                                                .on = g->group,
                                                .style = M3_TONAL });
        if (hit >= 0)
                g->group = 1u << hit;
        caption(ui, &c, "Connected, for one choice or a few");
        hit = m3_button_group(ui, CONNECTED, vulkui_next(&c, vulkui_dp(ui, 40)),
                              &(M3ButtonGroup){ .icons = styles,
                                                .n = 3,
                                                .on = g->connected,
                                                .style = M3_TONAL,
                                                .connected = true });
        if (hit >= 0)
                g->connected ^= 1u << hit;
        caption(ui, &c, "Segmented buttons");
        hit = m3_segmented_buttons(ui, SEGMENTS,
                                   vulkui_next(&c, vulkui_dp(ui, 40)), days, 3,
                                   g->segments);
        if (hit >= 0)
                g->segments = 1u << hit;
        section_end(ui, GROUPS, list, &c);
}

static void more(Gallery *g, VulkUI *ui, VulkUIColumn *list)
{
        static const M3Item items[] = {
                { .label = "Send later", .icon = VULKUI_ICON_SCHEDULE },
                { .label = "Save the draft", .icon = VULKUI_ICON_DRAFTS },
                { .label = "Discard",
                  .icon = VULKUI_ICON_DELETE,
                  .divider = true }
        };
        M3Button look = { .icon = VULKUI_ICON_SEND };
        VulkUIColumn c = section_begin(ui, MORE, list, "Split button and bar");
        VulkUIRect r = vulkui_next(&c, vulkui_dp(ui, 40));

        r.w = m3_split_button_width(ui, "Send", &look);
        m3_split_button(ui, SPLIT, r, "Send", &g->split, &look);
        m3_menu(ui, SPLIT_MENU, r, items, 3, &g->split,
                &(M3Menu){ .expressive = true });
        vulkui_switch(ui, TOOLBAR, vulkui_next(&c, vulkui_dp(ui, 48)),
                      "Floating toolbar", &g->toolbar);
        section_end(ui, MORE, list, &c);
}

void draw_actions(Gallery *g, VulkUI *ui, VulkUIColumn *list)
{
        buttons(ui, list);
        sizes(ui, list);
        icon_buttons(g, ui, list);
        groups(g, ui, list);
        more(g, ui, list);
        /* what floats over the end of the list */
        vulkui_next(list, vulkui_dp(ui, 88));
}
