/* SPDX-License-Identifier: GPL-3.0-only */
/* Tab.kt and TabRow.kt */
#include <math.h>

#include "m3.h"

static const M3Tabs plain;

float m3_tabs_height(const VulkUI *ui, const M3Item *items, int n,
                     const M3Tabs *o)
{
        o = o ? o : &plain;
        if (n > 0 && items[0].icon && items[0].label && !o->sideways)
                return vulkui_dp(ui, 72);
        return vulkui_dp(ui, 48);
}

/* what is in it, without space at the sides */
static float content_width(const VulkUI *ui, const M3Item *item,
                           const M3Tabs *o)
{
        float w = item->label ? vulkui_text_width(ui, VULKUI_TITLE_SMALL,
                                                  item->label) :
                                0;

        if (!item->icon)
                return w;
        if (o->sideways && item->label)
                return w + vulkui_dp(ui, 24 + 8);
        return fmaxf(w, vulkui_dp(ui, 24));
}

static void draw_tab(VulkUI *ui, VulkUIRect r, const M3Item *item,
                     const M3Tabs *o, VulkUIColor color, bool on)
{
        float icon = vulkui_dp(ui, 24), x = r.x + r.w / 2, y = r.y + r.h / 2;
        float pad = vulkui_dp(ui, 16);
        VulkUIIcon image = on && item->icon ? item->icon | VULKUI_ICON_FILLED :
                                              item->icon;
        VulkUIRect at = r;

        if (item->icon && item->label && o->sideways) {
                x -= content_width(ui, item, o) / 2;
                vulkui_icon_at(ui, image, x + icon / 2, y, icon, 0, color);
                at.x = x + icon + vulkui_dp(ui, 8);
                at.w = r.x + r.w - at.x;
                vulkui_label(ui, VULKUI_TITLE_SMALL, at, VULKUI_LEFT, color,
                             item->label, false);
        } else if (item->icon && item->label) {
                vulkui_icon_at(ui, image, x, r.y + vulkui_dp(ui, 11) + icon / 2,
                               icon, 0, color);
                at.y = r.y + vulkui_dp(ui, 40);
                at.h = vulkui_dp(ui, 20);
                vulkui_label(ui, VULKUI_TITLE_SMALL, at, VULKUI_CENTER, color,
                             item->label, false);
        } else if (item->icon) {
                vulkui_icon_at(ui, image, x, y, icon, 0, color);
        } else if (item->label) {
                at.x += pad;
                at.w -= 2 * pad;
                if (at.w < content_width(ui, item, o))
                        at = r;
                at.h = vulkui_line_height(ui, VULKUI_TITLE_SMALL);
                at.y = r.y + floorf((r.h - at.h) / 2);
                vulkui_label(ui, VULKUI_TITLE_SMALL, at, VULKUI_CENTER, color,
                             item->label, false);
        }
}

/* takes the selected tab to the middle when it changes */
static void follow(VulkUI *ui, VulkUIID id, VulkUIID list, int selected,
                   float wanted)
{
        VulkUIMemory *m = vulkui_remember(ui, id);
        float limit, at = vulkui_scroll_offset(ui, list, &limit);

        m = vulkui_remember(ui, id);
        if (!m)
                return;
        if (m->i[0] != selected + 1) {
                bool first = m->i[0] == 0;

                m->i[0] = selected + 1;
                m->i[1] = 1;
                vulkui_spring_put(ui, id, PART_X, first ? wanted : at, 0);
        }
        if (vulkui_is_held(ui, list))
                m->i[1] = 0;
        if (!m->i[1])
                return;
        wanted = vulkui_clamp(wanted, 0, limit);
        at = vulkui_spring(ui, id, PART_X, wanted, VULKUI_SPRING);
        vulkui_scroll_to(ui, list, at);
        if (at == wanted)
                m->i[1] = 0;
}

/* the line of a tab */
static VulkUIRect line_of(const VulkUI *ui, VulkUIRect tab, float content,
                          const M3Tabs *o)
{
        VulkUIRect bar = tab;

        if (!o->secondary) {
                bar.w = fmaxf(content, vulkui_dp(ui, 24));
                bar.x = tab.x + (tab.w - bar.w) / 2;
        }
        return bar;
}

int m3_tabs(VulkUI *ui, VulkUIID id, VulkUIRect r, const M3Item *items, int n,
            int selected, const M3Tabs *o)
{
        const VulkUITheme *t = vulkui_theme(ui);
        VulkUIID list = vulkui_sub_id(id, 1);
        VulkUIColor active, line = t->outline_variant;
        VulkUIRow row = { 0 };
        VulkUIRect bar = { 0 }, from = { 0 }, to = { 0 }, divider;
        float thick, each, start = 0, radius = 0, position = 0;
        int i, clicked = -1;

        o = o ? o : &plain;
        r = m3_natural(r, 0, m3_tabs_height(ui, items, n, o));
        active = o->secondary ? t->on_surface : t->primary;
        vulkui_draw_rect(ui, r, 0, t->surface);
        divider = r;
        divider.h = fmaxf(1, roundf(vulkui_dp(ui, 1)));
        divider.y = r.y + r.h - divider.h;
        divider.h = m3_line(ui);
        vulkui_draw_rect(ui, divider, 0, line);
        if (o->scrolls) {
                row = vulkui_scroll_row_begin(ui, list, r, 0);
                start = row.x;
                row.used = vulkui_dp(ui, 52);
        }
        each = floorf(r.w / (float)(n > 0 ? n : 1));
        if (o->position)
                position = vulkui_clamp(*o->position, 0, (float)(n - 1));
        for (i = 0; i < n; ++i) {
                VulkUIID item = m3_item(id, i);
                float w = content_width(ui, &items[i], o), on;
                VulkUIRect part = { r.x + (float)i * each, r.y, each, r.h };
                VulkUIColor color;

                if (o->scrolls)
                        part = vulkui_next_in_row(&row,
                                                  fmaxf(vulkui_dp(ui, 90),
                                                        w + vulkui_dp(ui, 32)));
                if (vulkui_clicked(ui, item, part) && !items[i].disabled)
                        clicked = i;
                on = m3_fraction(ui, item, PART_ON, i == selected,
                                 i == selected ? VULKUI_SPRING_FLAT :
                                                 VULKUI_SPRING_FLAT_FAST);
                color = vulkui_mix(t->on_surface_variant, active, on);
                if (items[i].disabled)
                        color = vulkui_faded(t->on_surface, M3_DISABLED);
                else
                        vulkui_draw_state(ui, item, part, 0, active);
                draw_tab(ui, part, &items[i], o, color, i == selected);
                if (items[i].badge) {
                        /* over the icon, or else after the label */
                        bool icon = items[i].icon != 0;
                        float x = part.x + part.w / 2;
                        float size = vulkui_dp(ui, 24);
                        VulkUIRect at = { x - size / 2, part.y, size, size };

                        if (icon && items[i].label && !o->sideways)
                                at.y += vulkui_dp(ui, 11);
                        else
                                at.y += (part.h - size) / 2;
                        if (icon && items[i].label && o->sideways)
                                at.x = x - w / 2;
                        else if (!icon)
                                at.x = x + w / 2 - size + vulkui_dp(ui, 6);
                        m3_badge(ui, at, items[i].badge);
                }
                if (i == selected)
                        bar = line_of(ui, part, w, o);
                if (i == (int)position)
                        from = to = line_of(ui, part, w, o);
                else if (i == (int)position + 1)
                        to = line_of(ui, part, w, o);
        }
        if (selected >= 0 && selected < n) {
                /* relative to the start, not to move while it scrolls */
                thick = vulkui_dp(ui, 3);
                if (o->position) {
                        float part = position - floorf(position);

                        bar.x = vulkui_lerp(from.x, to.x, part);
                        bar.w = vulkui_lerp(from.w, to.w, part);
                        vulkui_spring_put(ui, id, PART_DRAG, bar.x - start, 0);
                        vulkui_spring_put(ui, id, PART_W, bar.w, 0);
                }
                bar.x = vulkui_spring(ui, id, PART_DRAG, bar.x - start,
                                      VULKUI_SPRING);
                bar.w = m3_size(ui, id, PART_W, bar.w, VULKUI_SPRING);
                if (o->scrolls)
                        follow(ui, id, list, selected,
                               bar.x + bar.w / 2 - r.w / 2);
                bar.x += start;
                bar.y = r.y + r.h - thick;
                bar.h = thick;
                if (!o->secondary)
                        radius = thick / 2;
                vulkui_draw_rect(ui, bar, radius, t->primary);
        }
        if (o->scrolls) {
                row.used += vulkui_dp(ui, 52);
                vulkui_scroll_row_end(ui, list, &row);
        }
        return clicked;
}
