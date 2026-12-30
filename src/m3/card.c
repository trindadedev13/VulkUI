/* SPDX-License-Identifier: GPL-3.0-only */
/* Card.kt and Divider.kt */
#include <math.h>

#include "m3.h"

bool m3_card(VulkUI *ui, VulkUIID id, VulkUIRect r, const M3Card *o)
{
        static const M3Card plain;
        const VulkUITheme *t = &ui->theme;
        M3Surface s = { .container = t->surface_container_highest,
                        .content = t->on_surface };
        float radius, normal = 0;
        bool clicked = false;

        o = o ? o : &plain;
        radius = vulkui_dp(ui, o->radius > 0 ? o->radius : 12);
        s.disabled = o->disabled || id == 0;
        if (id)
                clicked = vulkui_clicked(ui, id, r) && !o->disabled;
        if (o->style == M3_CARD_ELEVATED) {
                s.container = t->surface_container_low;
                normal = 1;
        } else if (o->style == M3_CARD_OUTLINED) {
                s.container = t->surface;
                s.border = vulkui_border(ui, 1);
                s.outline = t->outline_variant;
        }
        s.elevation = normal;
        if (id && !o->disabled)
                s.elevation = m3_elevation(ui, id, normal, normal > 0 ? 3 : 1);
        if (o->disabled) {
                if (o->style == M3_CARD_FILLED)
                        s.container = vulkui_mix(t->surface_container_highest,
                                                 t->surface_variant,
                                                 M3_DISABLED);
                s.outline = vulkui_faded(t->outline, 0.12f);
        }
        m3_round_surface(ui, id, r, radius, &s);
        return clicked;
}

float m3_line(const VulkUI *ui)
{
        return fmaxf(1, vulkui_dp_exact(ui, 1));
}

void m3_divider(VulkUI *ui, VulkUIRect r)
{
        float line = fmaxf(1, vulkui_dp(ui, 1)), real = m3_line(ui);

        if (r.w >= r.h) {
                r = vulkui_middle(r, r.w, line);
                r.h = real;
        } else {
                r = vulkui_middle(r, line, r.h);
                r.w = real;
        }
        vulkui_draw_rect(ui, r, 0, ui->theme.outline_variant);
}
