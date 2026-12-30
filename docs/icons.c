/* SPDX-License-Identifier: GPL-3.0-only */
#include <string.h>

#include "docs.h"

float draw_icons(App *a, VulkUIRect area, bool draw)
{
        VulkUI *ui = a->ui;
        const VulkUITheme *t = vulkui_theme(ui);
        float gap = vulkui_dp(ui, 8), side = vulkui_dp(ui, 44), size;
        float bottom = vulkui_current_frame(ui)->height;
        VulkUIRow line = { area.x, area.y, side, vulkui_dp(ui, 12), area.w, 0 };
        VulkUIRect r = vulkui_next_in_row(&line, vulkui_dp(ui, 360) < area.w ?
                                                         vulkui_dp(ui, 360) :
                                                         area.w);
        VulkUIRect row = vulkui_next_in_row(&line, vulkui_dp(ui, 110)), box = row;
        M3TextField field = { .round = true,
                              .placeholder = "Filter the icons",
                              .input = VULKUI_INPUT_CODE };
        M3Toggle look = { .row = row };
        int across, i, n = 0;
        char wanted[sizeof a->filter], key[64];

        if (draw) {
                if (m3_text_field(ui, ID_FILTER, r, a->filter, sizeof a->filter,
                                  &field))
                        a->laid_out = -1;
                box.w = vulkui_dp(ui, 24);
                m3_checkbox(ui, ID_FILLED, box, &a->filled, &look);
                row.x += vulkui_dp(ui, 34);
                vulkui_label(ui, FONT_TEXT, row, VULKUI_LEFT, t->on_background,
                             "Filled", false);
        }
        clean(a->filter, wanted);
        area.y = line.y + line.h + vulkui_dp(ui, 20);
        across = (int)((area.w + gap) / (vulkui_dp(ui, 112) + gap));
        across = across < 1 ? 1 : across;
        area.h = size = vulkui_dp(ui, 92);
        for (i = 0; i < docs_icon_count; ++i) {
                const Named *icon = &docs_icons[i];
                VulkUIID id = ID_ICON + (VulkUIID)i;
                bool over;

                clean(icon->label, key);
                if (!strstr(key, wanted))
                        continue;
                r = vulkui_split(area, n % across, across, gap);
                r.y += (float)(n / across) * (size + gap);
                ++n;
                if (!draw || r.y + r.h < 0 || r.y > bottom)
                        continue;
                over = vulkui_is_hovered(ui, id);
                vulkui_draw_rect(ui, r, vulkui_dp(ui, 16),
                                 over ? t->secondary_container :
                                        t->surface_container_low);
                vulkui_draw_state(ui, id, r, vulkui_dp(ui, 16), t->on_surface);
                vulkui_icon(ui,
                            icon->icon | (a->filled ? VULKUI_ICON_FILLED : 0),
                            (VulkUIRect){ r.x, r.y + vulkui_dp(ui, 18), r.w,
                                          vulkui_dp(ui, 32) },
                            t->on_background);
                vulkui_label(ui, VULKUI_LABEL_MEDIUM,
                             (VulkUIRect){ r.x + gap / 2, r.y + vulkui_dp(ui, 58),
                                           r.w - gap, vulkui_dp(ui, 20) },
                             VULKUI_CENTER,
                             over ? t->on_secondary_container :
                                    t->on_surface_variant,
                             icon->label, false);
                if (vulkui_clicked(ui, id, r))
                        copy_text(a, icon->name, icon->name);
        }
        n = (n + across - 1) / across;
        return area.y + (float)n * (size + gap) - line.y;
}
