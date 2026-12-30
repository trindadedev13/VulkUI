/* SPDX-License-Identifier: GPL-3.0-only */
/* Card.kt and Divider.kt */
#include <math.h>

#include "m3.h"

bool m3_card(VulkUI *ui, VulkUIID id, VulkUIRect r, const M3Card *o)
{
        static const M3Card plain;
        const VulkUITheme *t = vulkui_theme(ui);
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
        vulkui_draw_rect(ui, r, 0, vulkui_theme(ui)->outline_variant);
}

/* ---- one that grows with what is in it ---- */

#define CARD_RADIUS 28
#define CARD_PADDING 16

VulkUIColumn vulkui_card_begin(VulkUI *ui, VulkUIID id, VulkUIColumn *parent,
                               float gap)
{
        const VulkUIMemory *m = vulkui_remember(ui, id);
        float pad = vulkui_dp(ui, CARD_PADDING);
        VulkUIRect r = { parent->x, parent->y, parent->w, m ? m->height : 0 };
        VulkUIColumn inner = { r.x + pad, r.y + pad, r.w - 2 * pad, gap };

        if (r.h > 0)
                vulkui_draw_rect(ui, r, vulkui_dp(ui, CARD_RADIUS),
                                 vulkui_theme(ui)->surface_container);
        else /* the next frame knows the height */
                vulkui_animate(ui);
        return inner;
}

void vulkui_card_end(VulkUI *ui, VulkUIID id, VulkUIColumn *parent,
                     const VulkUIColumn *card)
{
        VulkUIMemory *m = vulkui_remember(ui, id);
        float height =
                card->y - card->gap + vulkui_dp(ui, CARD_PADDING) - parent->y;

        if (m && m->height != height) {
                m->height = height;
                vulkui_animate(ui);
        }
        vulkui_next(parent, height);
}
