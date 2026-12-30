/* SPDX-License-Identifier: GPL-3.0-only */
/* FloatingToolbar.kt */
#include <math.h>

#include "m3.h"

typedef struct Colors {
        VulkUIColor back, content, on_back, on_content, fab, on_fab;
} Colors;

static Colors colors(const VulkUITheme *t, bool vibrant)
{
        if (vibrant)
                return (Colors){
                        t->primary_container,  t->on_primary_container,
                        t->surface_container,  t->on_surface,
                        t->tertiary_container, t->on_tertiary_container
                };
        return (Colors){ t->surface_container,   t->on_surface_variant,
                         t->secondary_container, t->on_secondary_container,
                         t->secondary_container, t->on_secondary_container };
}

static bool draw_item(VulkUI *ui, VulkUIID id, VulkUIRect cell,
                      const M3Item *item, const Colors *c)
{
        float on = m3_fraction(ui, id, PART_ON, item->on, VULKUI_SPRING_FLAT);
        float size = vulkui_dp(ui, 40), radius;
        VulkUIRect r = vulkui_middle(cell, size, size);
        VulkUIColor color = vulkui_mix(c->content, c->on_content, on);
        bool clicked = vulkui_clicked(ui, id, cell) && !item->disabled;

        radius = m3_size(ui, id, PART_PRESS,
                         vulkui_is_held(ui, id) ? vulkui_dp(ui, 8) :
                         item->on               ? vulkui_dp(ui, 12) :
                                                  size / 2,
                         VULKUI_SPRING_FAST);
        if (on > 0)
                vulkui_draw_rect(ui, r, radius, vulkui_faded(c->on_back, on));
        if (item->disabled)
                color = vulkui_faded(c->content, M3_DISABLED);
        else
                vulkui_draw_state(ui, id, r, radius, color);
        vulkui_icon_at(ui,
                       item->on ? item->icon | VULKUI_ICON_FILLED : item->icon,
                       r.x + size / 2, r.y + size / 2, vulkui_dp(ui, 24), 0,
                       color);
        return clicked;
}

/* the button gets larger when the toolbar goes into it */
static bool draw_fab(VulkUI *ui, VulkUIID id, VulkUIRect r, VulkUIIcon icon,
                     float open, const Colors *c)
{
        float grown = 1 - open;
        M3Surface s = { .container = c->fab,
                        .content = c->on_fab,
                        .elevation = m3_elevation(ui, id, 3, 6) };
        bool clicked = vulkui_clicked(ui, id, r);

        m3_round_surface(ui, id, r, vulkui_dp(ui, vulkui_lerp(16, 20, grown)),
                         &s);
        vulkui_icon_at(ui, icon, r.x + r.w / 2, r.y + r.h / 2,
                       vulkui_dp(ui, vulkui_lerp(24, 28, grown)), 0, c->on_fab);
        return clicked;
}

int m3_floating_toolbar(VulkUI *ui, VulkUIID id, VulkUIRect area,
                        const M3Item *items, int n, const M3Toolbar *o)
{
        static const M3Toolbar plain;
        float cell = vulkui_dp(ui, 48), pad = vulkui_dp(ui, 8), open, shown;
        float before, after, length, full, thick = vulkui_dp(ui, 64);
        float edge = vulkui_dp(ui, 16) + ui->frame.inset_bottom, x, y;
        int i, clicked = -1, first = 0, last = n;
        VulkUIRect bar, at;
        Colors c;

        o = o ? o : &plain;
        c = colors(vulkui_theme(ui), o->vibrant);
        open = vulkui_spring(ui, id, PART_OPEN, o->collapsed ? 0 : 1,
                             VULKUI_SPRING_FAST);
        shown = fmaxf(open, 0);
        full = (float)n * cell + 2 * pad;
        if (o->fab) {
                float fab = vulkui_dp(ui, vulkui_lerp(80, 56, open));
                float whole = full + pad + vulkui_dp(ui, 56), middle;
                VulkUIRect r = { 0, 0, fab, fab };

                /* the toolbar goes into the button */
                length = full * shown;
                if (o->vertical) {
                        middle =
                                area.x + area.w - vulkui_dp(ui, 16) - thick / 2;
                        y = area.y + (area.h - whole) / 2;
                        r.x = middle - fab / 2;
                        r.y = y + whole - fab;
                        bar = (VulkUIRect){ middle - thick / 2,
                                            y + full - length, thick, length };
                } else {
                        middle = area.y + area.h - edge - vulkui_dp(ui, 40);
                        x = area.x + (area.w - whole) / 2;
                        r.x = x + whole - fab;
                        r.y = middle - fab / 2;
                        bar = (VulkUIRect){ x + full - length,
                                            middle - thick / 2, length, thick };
                }
                if (draw_fab(ui, vulkui_sub_id(id, 2), r, o->fab, open, &c))
                        clicked = n;
                before = 0;
        } else {
                /* what is not the main part closes at both sides */
                first = o->count > 0 ? o->first : 0;
                last = o->count > 0 ? o->first + o->count : n;
                before = (float)first * cell * shown;
                after = (float)(n - last) * cell * shown;
                length =
                        before + after + (float)(last - first) * cell + 2 * pad;
                if (o->vertical)
                        bar = (VulkUIRect){ area.x + area.w -
                                                    vulkui_dp(ui, 16) - thick,
                                            area.y + (area.h - length) / 2,
                                            thick, length };
                else
                        bar = (VulkUIRect){ area.x + (area.w - length) / 2,
                                            area.y + area.h - edge - thick,
                                            length, thick };
                /* the first ones leave to the start */
                before -= (float)first * cell;
        }
        if (length < 1)
                return clicked;
        vulkui_clicked(ui, id, bar);
        if (o->fab && shown > 0)
                vulkui_draw_shadow(ui, bar, fminf(bar.w, bar.h) / 2,
                                   vulkui_dp(ui, fminf(shown, 1)));
        vulkui_draw_rect(ui, bar, fminf(bar.w, bar.h) / 2, c.back);
        vulkui_push_round_clip(ui, bar, fminf(bar.w, bar.h) / 2);
        at = bar;
        at.x += o->vertical ? 0 : pad + before;
        at.y += o->vertical ? pad + before : 0;
        at.w = o->vertical ? bar.w : cell;
        at.h = o->vertical ? cell : bar.h;
        for (i = 0; i < n; ++i) {
                bool stays = !o->collapsed || (i >= first && i < last);

                if (draw_item(ui, m3_item(id, i), at, &items[i], &c) && stays)
                        clicked = i;
                if (o->vertical)
                        at.y += cell;
                else
                        at.x += cell;
        }
        vulkui_pop_clip(ui);
        return clicked;
}
