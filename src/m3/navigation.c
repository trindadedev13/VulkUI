/* SPDX-License-Identifier: GPL-3.0-only */
/* NavigationBar.kt, ShortNavigationBar.kt, NavigationRail.kt and
 * WideNavigationRail.kt */
#include <math.h>

#include "m3.h"

/* ---- one place to go ---- */

/* What an item has in both: a pill behind the icon, that gets wider when it is
 * selected, and the label. side goes from 0 (the label is under it) to 1 (the
 * label is inside of it). */
typedef struct Look {
        VulkUIRect pill;
        float icon_x, icon_y; /* centers */
        float side;
        float under; /* top of the label */
} Look;

static void draw_item(VulkUI *ui, VulkUIID id, VulkUIRect touch, const Look *l,
                      const M3Item *item, bool on, VulkUISpring grows)
{
        const VulkUITheme *t = vulkui_theme(ui);
        float chosen = m3_fraction(ui, id, PART_ON, on, VULKUI_SPRING_FLAT);
        float wide = vulkui_spring(ui, id, PART_SIZE, on ? 1 : 0, grows);
        float size = vulkui_dp(ui, 24);
        VulkUIColor icon = vulkui_mix(t->on_surface_variant,
                                      t->on_secondary_container, chosen);
        VulkUIColor under =
                vulkui_mix(t->on_surface_variant, t->secondary, chosen);
        VulkUIRect pill =
                vulkui_middle(l->pill, l->pill.w * fmaxf(wide, 0), l->pill.h);
        VulkUIRect at;

        if (chosen > 0 && pill.w > 0)
                vulkui_draw_rect(ui, pill, fminf(pill.w, pill.h) / 2,
                                 vulkui_faded(t->secondary_container, chosen));
        if (item->disabled)
                icon = under = vulkui_faded(t->on_surface_variant, M3_DISABLED);
        else
                vulkui_draw_state(ui, id, l->pill, l->pill.h / 2, icon);
        vulkui_icon_at(ui, on ? item->icon | VULKUI_ICON_FILLED : item->icon,
                       l->icon_x, l->icon_y, size, 0, icon);
        at.x = l->icon_x - size / 2;
        at.y = l->icon_y - size / 2;
        at.w = at.h = size;
        if (item->badge)
                m3_badge(ui, at, item->badge);

        if (item->label && l->side < 1) {
                float rest =
                        touch.w -
                        vulkui_text_width(ui, VULKUI_LABEL_MEDIUM, item->label);

                at.x = touch.x + floorf(fmaxf(rest, 0) / 2);
                at.w = touch.x + touch.w - at.x;
                at.y = l->under;
                at.h = vulkui_line_height(ui, VULKUI_LABEL_MEDIUM);
                vulkui_label(ui, VULKUI_LABEL_MEDIUM, at, VULKUI_LEFT,
                             vulkui_faded(under, 1 - l->side), item->label,
                             false);
        }
        if (item->label && l->side > 0) {
                at = l->pill;
                at.x = l->icon_x + size / 2 +
                       vulkui_dp(ui, l->pill.h > vulkui_dp(ui, 48) ? 8 : 4);
                at.w = l->pill.x + l->pill.w - at.x;
                vulkui_label(ui, VULKUI_LABEL_LARGE, at, VULKUI_LEFT,
                             vulkui_faded(icon, l->side), item->label, false);
        }
}

/* ---- bar ---- */

static float bar_height(const VulkUI *ui, const M3NavigationBar *o)
{
        return vulkui_dp(ui, o->compact || o->sideways ? 64 : 80);
}

float m3_navigation_bar_height(const VulkUI *ui, const M3NavigationBar *o)
{
        static const M3NavigationBar plain;

        return bar_height(ui, o ? o : &plain) + ui->frame.inset_bottom;
}

int m3_navigation_bar(VulkUI *ui, VulkUIID id, VulkUIRect area,
                      const M3Item *items, int n, int selected,
                      const M3NavigationBar *o)
{
        static const M3NavigationBar plain;
        VulkUIRect bar = area;
        float h, space, icon = vulkui_dp(ui, 24);
        int i, clicked = -1;

        o = o ? o : &plain;
        h = bar_height(ui, o);
        bar.h = h + ui->frame.inset_bottom;
        bar.y = area.y + area.h - bar.h;
        vulkui_clicked(ui, id, bar); /* nothing goes through it */
        vulkui_draw_rect(ui, bar, 0, vulkui_theme(ui)->surface_container);
        bar.h = h;
        space = vulkui_dp(ui, o->compact || o->sideways ? 0 : 8);
        /* where the icon starts when there is a label under it */
        h = vulkui_dp(ui, o->compact ? 10 : 16);
        for (i = 0; i < n; ++i) {
                VulkUIID item = m3_item(id, i);
                VulkUIRect r = vulkui_split(bar, i, n, space);
                Look l = { .icon_x =
                                   r.x + floorf((r.w - icon) / 2) + icon / 2 };

                if (vulkui_clicked(ui, item, r) && !items[i].disabled)
                        clicked = i;
                if (o->sideways) {
                        float w = vulkui_dp(ui, 24 + 32);

                        if (items[i].label)
                                w += vulkui_dp(ui, 4) +
                                     vulkui_text_width(ui, VULKUI_LABEL_LARGE,
                                                       items[i].label) +
                                     1;
                        l.pill = vulkui_middle(r, w, vulkui_dp(ui, 40));
                        l.icon_x = l.pill.x + vulkui_dp(ui, 16 + 12);
                        l.side = 1;
                } else {
                        l.pill = vulkui_middle(r, vulkui_dp(ui, 56),
                                               vulkui_dp(ui, 32));
                        l.pill.x = r.x + floorf((r.w - l.pill.w) / 2);
                        if (items[i].label)
                                l.pill.y = r.y + h - vulkui_dp(ui, 4);
                        l.icon_y = l.pill.y + vulkui_dp(ui, 4) + icon / 2;
                        l.under = r.y + h + icon + vulkui_dp(ui, 8);
                }
                if (o->sideways)
                        l.icon_y = l.pill.y + l.pill.h / 2;
                draw_item(ui, item, r, &l, &items[i], i == selected,
                          VULKUI_SPRING_FAST);
        }
        return clicked;
}

/* ---- rail ---- */

static const M3NavigationRail plain_rail;

static float expanded(VulkUI *ui, VulkUIID id, const M3NavigationRail *o)
{
        if (!o->wide)
                return 0;
        return vulkui_spring(ui, id, PART_OPEN, o->expanded ? 1 : 0,
                             VULKUI_SPRING);
}

static float pill_width(const VulkUI *ui, const M3Item *item)
{
        return vulkui_dp(ui, 16 + 24 + 8 + 16) + 1 +
               (item->label ?
                        vulkui_text_width(ui, VULKUI_LABEL_LARGE, item->label) :
                        0);
}

float m3_navigation_rail_width(VulkUI *ui, VulkUIID id, const M3Item *items,
                               int n, const M3NavigationRail *o)
{
        float w = vulkui_dp(ui, 220);
        int i;

        o = o ? o : &plain_rail;
        if (!o->wide)
                return vulkui_dp(ui, 80);
        for (i = 0; i < n; ++i)
                w = fmaxf(w, pill_width(ui, &items[i]) + vulkui_dp(ui, 40));
        return vulkui_lerp(vulkui_dp(ui, 96), fminf(w, vulkui_dp(ui, 360)),
                           expanded(ui, id, o));
}

int m3_navigation_rail(VulkUI *ui, VulkUIID id, VulkUIRect area,
                       const M3Item *items, int n, int selected,
                       const M3NavigationRail *o)
{
        float open, y, gap, h, center;
        int i, clicked = -1;

        o = o ? o : &plain_rail;
        open = expanded(ui, id, o);
        area.w = m3_navigation_rail_width(ui, id, items, n, o);
        vulkui_draw_rect(ui, area, 0, vulkui_theme(ui)->surface);
        center = vulkui_dp(ui, o->wide ? 48 : 40);
        y = area.y + ui->frame.inset_top + vulkui_dp(ui, o->wide ? 44 : 4);
        if (o->menu) {
                float size = vulkui_dp(ui, 40);
                VulkUIRect r = { area.x + center - size / 2, y, size, size };

                if (!o->wide)
                        r.y += vulkui_dp(ui, 4);
                if (m3_icon_button(ui, vulkui_sub_id(id, 1), r, o->menu,
                                   NULL) &&
                    o->menu_clicked)
                        *o->menu_clicked = true;
                y = r.y + size + vulkui_dp(ui, o->wide ? 40 : 8);
        }
        gap = vulkui_dp(ui, vulkui_lerp(4, 0, open));
        h = vulkui_dp(ui, vulkui_lerp(64, 56, open));
        open = vulkui_clamp(open, 0, 1);
        for (i = 0; i < n; ++i) {
                VulkUIID item = m3_item(id, i);
                VulkUIRect r = { area.x, y, area.w, h }, small, big;
                Look l = { .side = open };

                small.w = vulkui_dp(ui, 56);
                small.h = vulkui_dp(ui, 32);
                small.x = area.x + center - small.w / 2;
                small.y = y + vulkui_dp(ui, 6);
                big.x = area.x + vulkui_dp(ui, 20);
                big.w = pill_width(ui, &items[i]);
                big.y = y;
                big.h = vulkui_dp(ui, 56);
                l.pill.x = vulkui_lerp(small.x, big.x, open);
                l.pill.y = vulkui_lerp(small.y, big.y, open);
                l.pill.w = vulkui_lerp(small.w, big.w, open);
                l.pill.h = vulkui_lerp(small.h, big.h, open);
                l.icon_x = l.pill.x + vulkui_dp(ui, 16 + 12);
                l.icon_y = l.pill.y + l.pill.h / 2;
                l.under = l.pill.y + l.pill.h + vulkui_dp(ui, 4);
                if (vulkui_clicked(ui, item, r) && !items[i].disabled)
                        clicked = i;
                r.w = 2 * center;
                draw_item(ui, item, r, &l, &items[i], i == selected,
                          VULKUI_SPRING_FAST);
                y += h + gap;
        }
        return clicked;
}
