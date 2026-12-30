/* SPDX-License-Identifier: GPL-3.0-only */
/* Menu.kt and ExposedDropdownMenu.kt */
#include <math.h>
#include <stdio.h>

#include "m3.h"

typedef struct Style {
        bool apart; /* an expressive one */
        bool wide; /* of a text field */
        VulkUIColor back, text, other, on_back, on_text;
        VulkUIFont font;
        float item, pad, margin, icon, gap; /* dp */
} Style;

static Style style_of(const VulkUITheme *t, const M3Menu *o)
{
        Style s = { .wide = o->as_wide,
                    .back = t->surface_container,
                    .text = t->on_surface,
                    .other = t->on_surface_variant,
                    .on_back = t->secondary_container,
                    .on_text = t->on_secondary_container,
                    .font = o->as_wide ? VULKUI_BODY_LARGE : VULKUI_LABEL_LARGE,
                    .item = 48,
                    .pad = o->as_wide ? 16 : 12,
                    .icon = 24,
                    .gap = 12 };

        if (!o->expressive && !o->vibrant)
                return s;
        s.apart = true;
        s.font = VULKUI_LABEL_LARGE;
        s.item = 44;
        s.margin = 4;
        s.icon = 20;
        s.gap = 8;
        s.back = t->surface_container_low;
        s.on_back = t->tertiary_container;
        s.on_text = t->on_tertiary_container;
        if (o->vibrant) {
                s.back = t->tertiary_container;
                s.text = s.other = t->on_tertiary_container;
                s.on_back = t->tertiary;
                s.on_text = t->on_tertiary;
        }
        return s;
}

static float item_height(const VulkUI *ui, const Style *s, const M3Item *item)
{
        float h = vulkui_dp(ui, s->item);

        if (item->supporting)
                h = fmaxf(h,
                          vulkui_line_height(ui, s->font) +
                                  vulkui_line_height(ui, VULKUI_BODY_MEDIUM) +
                                  vulkui_dp(ui, 16));
        return h;
}

static float item_width(const VulkUI *ui, const Style *s, const M3Item *item)
{
        float w = vulkui_text_width(ui, s->font, item->label);
        float extra = 2 * (s->pad + s->margin);

        if (item->supporting)
                w = fmaxf(w, vulkui_text_width(ui, VULKUI_BODY_MEDIUM,
                                               item->supporting));
        if (item->icon)
                extra += s->icon + s->gap;
        if (item->trailing_icon)
                extra += s->icon + s->gap;
        else if (item->trailing)
                w += vulkui_text_width(ui, VULKUI_LABEL_LARGE, item->trailing) +
                     vulkui_dp(ui, 12);
        return w + vulkui_dp(ui, extra);
}

/* the space between two of them, where one of the parts ends */
static float space_before(const VulkUI *ui, const Style *s, const M3Item *items,
                          int i)
{
        if (i == 0 || !items[i].divider)
                return 0;
        return s->apart ? vulkui_dp(ui, 2 + 2 * 2) :
                          fmaxf(1, roundf(vulkui_dp(ui, 1)));
}

static float height_of(const VulkUI *ui, const Style *s, const M3Item *items,
                       int n)
{
        float h = vulkui_dp(ui, s->apart ? 4 : 16);
        int i;

        for (i = 0; i < n; ++i)
                h += item_height(ui, s, &items[i]) +
                     space_before(ui, s, items, i);
        return h;
}

/* under the anchor if it fits, or else over it, or wherever it fits */
static VulkUIRect place(const VulkUI *ui, VulkUIRect anchor, float w, float h)
{
        const VulkUIFrame *f = &ui->frame;
        float edge = vulkui_dp(ui, 48);
        float top = f->inset_top + vulkui_dp(ui, 8);
        float bottom = f->height - fmaxf(f->inset_bottom, f->inset_keyboard) -
                       vulkui_dp(ui, 8);
        VulkUIRect r = { anchor.x, anchor.y + anchor.h, w, h };

        if (r.x + w > f->width)
                r.x = anchor.x + anchor.w - w;
        r.x = vulkui_clamp(r.x, 0, fmaxf(0, f->width - w));
        if (r.y + h <= f->height - edge || r.y + h <= bottom)
                return r;
        r.y = anchor.y - h;
        if (r.y >= top)
                return r;
        r.h = fminf(h, bottom - top);
        r.y = vulkui_clamp(anchor.y + anchor.h, top, bottom - r.h);
        return r;
}

/* it grows from the middle of what it shares with the anchor */
static float pivot(float start, float size, float from, float length)
{
        if (start >= from + length)
                return start;
        if (start + size <= from)
                return start + size;
        return (fmaxf(start, from) + fminf(start + size, from + length)) / 2;
}

static bool draw_item(VulkUI *ui, VulkUIID id, VulkUIRect r, const Style *s,
                      const M3Item *item, const float corners[4])
{
        VulkUIColor text = item->on ? s->on_text : s->text;
        VulkUIColor other = item->on ? s->on_text : s->other;
        float icon = vulkui_dp(ui, s->icon), gap = vulkui_dp(ui, s->gap);
        float radii[4] = { 0 };
        bool clicked = vulkui_clicked(ui, id, r) && !item->disabled;
        VulkUIRect at;
        int i;

        if (s->apart) {
                r.x += vulkui_dp(ui, s->margin);
                r.w -= 2 * vulkui_dp(ui, s->margin);
                for (i = 0; i < 4; ++i)
                        radii[i] = vulkui_dp(ui, item->on ? 12 : corners[i]);
        }
        if (item->on)
                vulkui_draw_corners(ui, r, radii, s->on_back);
        if (item->disabled)
                text = other = vulkui_faded(text, M3_DISABLED);
        else
                vulkui_draw_state_corners(ui, id, r, radii, text);

        at = r;
        at.x += vulkui_dp(ui, s->pad);
        at.w -= 2 * vulkui_dp(ui, s->pad);
        if (item->icon) {
                vulkui_icon_at(ui, item->icon, at.x + icon / 2, r.y + r.h / 2,
                               icon, 0, other);
                at.x += icon + gap;
                at.w -= icon + gap;
        }
        if (item->trailing_icon) {
                vulkui_icon_at(ui, item->trailing_icon, at.x + at.w - icon / 2,
                               r.y + r.h / 2, icon, 0, other);
                at.w -= icon + gap;
        } else if (item->trailing) {
                vulkui_label(ui, VULKUI_LABEL_LARGE, at, VULKUI_RIGHT, other,
                             item->trailing, false);
                at.w -= vulkui_text_width(ui, VULKUI_LABEL_LARGE,
                                          item->trailing) +
                        gap;
        }
        if (item->supporting) {
                float a = vulkui_line_height(ui, s->font);
                float b = vulkui_line_height(ui, VULKUI_BODY_MEDIUM);

                at.y += (at.h - a - b) / 2 + a;
                at.h = b;
                vulkui_label(ui, VULKUI_BODY_MEDIUM, at, VULKUI_LEFT, other,
                             item->supporting, false);
                at.y -= a;
                at.h = a;
        }
        vulkui_label(ui, s->font, at, VULKUI_LEFT, text, item->label, false);
        return clicked;
}

/* the box behind the items from first to the next divider */
static int draw_part(VulkUI *ui, VulkUIRect panel, float y, const Style *s,
                     const M3Item *items, int first, int n)
{
        float outer = vulkui_dp(ui, 16), inner = vulkui_dp(ui, 8), radii[4];
        VulkUIRect r = { panel.x, y, panel.w, vulkui_dp(ui, 4) };
        int i = first;

        do
                r.h += item_height(ui, s, &items[i++]);
        while (i < n && !items[i].divider);
        radii[0] = radii[1] = first == 0 ? outer : inner;
        radii[2] = radii[3] = i == n ? outer : inner;
        vulkui_draw_corner_shadow(ui, r, radii, vulkui_dp(ui, 3));
        vulkui_draw_corners(ui, r, radii, s->back);
        return i;
}

static int draw_items(VulkUI *ui, VulkUIID id, VulkUIRect panel, float y,
                      const Style *s, const M3Item *items, int n)
{
        int i, clicked = -1, end = 0;

        for (i = 0; i < n; ++i) {
                float space = space_before(ui, s, items, i);
                VulkUIRect r = { panel.x, y + space, panel.w,
                                 item_height(ui, s, &items[i]) };
                float corners[4] = { 4, 4, 4, 4 };

                if (s->apart && i == end) {
                        end = draw_part(ui, panel, r.y - vulkui_dp(ui, 2), s,
                                        items, i, n);
                        corners[0] = corners[1] = 12;
                } else if (space > 0) {
                        VulkUIRect line = { r.x, y, r.w, space };

                        m3_divider(ui, line);
                }
                if (i == end - 1)
                        corners[2] = corners[3] = 12;
                if (draw_item(ui, m3_item(id, i), r, s, &items[i], corners))
                        clicked = i;
                y = r.y + r.h;
        }
        return clicked;
}

int m3_menu(VulkUI *ui, VulkUIID id, VulkUIRect anchor, const M3Item *items,
            int n, bool *open, const M3Menu *o)
{
        static const M3Menu plain;
        VulkUIRect all = { 0, 0, ui->frame.width, ui->frame.height };
        VulkUILayer what = { .id = id,
                             .entrance = ENTER_GROWING,
                             .level = LEVEL_MENU,
                             .modal = true };
        VulkUIID list = vulkui_sub_id(id, 1);
        float w = vulkui_dp(ui, 112), h, radius = vulkui_dp(ui, 4), top;
        VulkUIColumn column = { 0 };
        int i, clicked;
        bool outside, scrolls;
        Style s;

        if (!*open)
                return -1;
        o = o ? o : &plain;
        s = style_of(vulkui_theme(ui), o);
        for (i = 0; i < n; ++i)
                w = fmaxf(w, item_width(ui, &s, &items[i]));
        w = fminf(w, vulkui_dp(ui, 280));
        if (o->as_wide)
                w = anchor.w;
        h = height_of(ui, &s, items, n);
        what.panel = place(ui, anchor, w, h);
        what.pivot_x = pivot(what.panel.x, what.panel.w, anchor.x, anchor.w);
        what.pivot_y = pivot(what.panel.y, what.panel.h, anchor.y, anchor.h);
        if (!vulkui_layer_begin(ui, &what))
                return -1;

        outside = vulkui_clicked(ui, id, all) &&
                  !vulkui_touches(ui, what.panel);
        vulkui_clicked(ui, vulkui_sub_id(id, 0), what.panel);
        if (!s.apart) {
                vulkui_draw_shadow(ui, what.panel, radius, vulkui_dp(ui, 3));
                vulkui_draw_rect(ui, what.panel, radius, s.back);
        }
        scrolls = h > what.panel.h + 1;
        top = what.panel.y;
        if (scrolls) {
                column = vulkui_scroll_begin(ui, list, what.panel, 0);
                top = column.y;
        }
        clicked = draw_items(ui, id, what.panel,
                             top + vulkui_dp(ui, s.apart ? 2 : 8), &s, items,
                             n);
        if (scrolls) {
                column.y = top + h;
                vulkui_scroll_end(ui, list, &column);
        }
        if (clicked >= 0 || outside ||
            (vulkui_layer_is_old(ui, id) && !ui->muted &&
             vulkui_back_pressed(ui)))
                *open = false;
        vulkui_layer_end(ui);
        return clicked;
}

bool m3_select(VulkUI *ui, VulkUIID id, VulkUIRect r,
               const char *const *options, int n, int *selected,
               const M3TextField *o)
{
        VulkUIID menu = vulkui_sub_id(id, 2);
        VulkUIMemory *m = vulkui_remember(ui, id);
        M3TextField look = { 0 };
        M3Menu style = { .as_wide = true };
        char text[256] = "";
        M3Item items[64] = { { 0 } };
        int i, clicked;
        bool open = m && m->i[0];

        if (o)
                look = *o;
        look.trailing_icon = VULKUI_ICON_ARROW_DROP_DOWN;
        look.trailing_clicked = NULL;
        n = n < 64 ? n : 64;
        if (*selected >= 0 && *selected < n)
                snprintf(text, sizeof text, "%s", options[*selected]);
        r = m3_natural(r, vulkui_dp(ui, 280),
                       m3_text_field_height(ui, r.w, &look));
        if (m3_field(ui, id, r, text, sizeof text, &look, true, open))
                open = !open;
        for (i = 0; i < n; ++i) {
                items[i].label = options[i];
                items[i].on = i == *selected;
        }
        /* the anchor does not have what is under the field */
        r.h = fminf(r.h, vulkui_dp(ui, look.outlined && look.label ? 64 : 56));
        clicked = m3_menu(ui, menu, r, items, n, &open, &style);
        m = vulkui_remember(ui, id);
        if (m)
                m->i[0] = open;
        if (clicked < 0 || clicked == *selected)
                return false;
        *selected = clicked;
        return true;
}
