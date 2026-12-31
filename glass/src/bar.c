/* SPDX-License-Identifier: GPL-3.0-only */
/* The bar at the top: nothing but what is in it, over an edge that fades. */
#include <math.h>

#include "lg.h"

#define BUTTON 44 /* dp */
#define MARGIN 16
#define LARGE 52 /* the title in the list */

float glass_top_bar_height(const VulkUI *ui)
{
        return ui->frame.inset_top + vulkui_dp(ui, BUTTON + 12);
}

void glass_large_title(VulkUI *ui, VulkUIColumn *c, const char *text)
{
        VulkUIRect r = vulkui_next(c, vulkui_dp(ui, LARGE));

        vulkui_label(ui, VULKUI_GLASS_LARGE_TITLE, r, VULKUI_LEFT,
                     glass_theme(ui)->label, text, true);
}

int glass_top_bar(VulkUI *ui, VulkUIID id, const GlassTopBar *o)
{
        const GlassTheme *t = glass_theme(ui);
        float w = ui->frame.width - o->left, side = vulkui_dp(ui, BUTTON);
        float margin = vulkui_dp(ui, MARGIN), seen = 1, used = 0;
        VulkUIRect line = { o->left + margin,
                            ui->frame.inset_top + vulkui_dp(ui, 4),
                            w - 2 * margin, side };
        VulkUIRect edge = { o->left, 0, w,
                            glass_top_bar_height(ui) + vulkui_dp(ui, 16) };
        int hit = -1;

        glass_edge(ui, edge, true);
        if (o->list) {
                float gone = vulkui_scroll_offset(ui, o->list, NULL);

                seen = vulkui_spring(ui, id, PART_FADE,
                                     gone > vulkui_dp(ui, LARGE - 12) ? 1 : 0,
                                     VULKUI_SPRING_FLAT_SLOW);
        }
        if (o->back) {
                VulkUIRect r = { line.x, line.y, side, side };

                if (glass_button(ui, vulkui_sub_id(id, 1), r, o->back, NULL,
                                 GLASS_REGULAR))
                        hit = GLASS_BACK;
                used = side + margin / 2;
        }
        if (o->n > 0) {
                float wide = side * (float)o->n;
                VulkUIRect r = { line.x + line.w - wide, line.y, wide, side };
                int i = glass_button_group(ui, vulkui_sub_id(id, 2), r,
                                           o->actions, o->n);

                hit = i >= 0 ? i : hit;
                used = fmaxf(used, wide + margin / 2);
        }
        if (o->title && seen > 0) { /* in the middle of the screen */
                line.x += used;
                line.w -= 2 * used;
                vulkui_label(ui, VULKUI_GLASS_BODY, line, VULKUI_CENTER,
                             vulkui_faded(t->label, vulkui_clamp(seen, 0, 1)),
                             o->title, true);
        }
        return hit;
}
