/* SPDX-License-Identifier: GPL-3.0-only */
/* ListItem.kt */
#include <math.h>

#include "m3.h"

static const M3ListItem plain;

/* where the things are; pixels */
typedef struct Places {
        float pad, gap; /* sideways */
        float lead, trail; /* widths, without the gap */
        float text; /* width */
        float over, main, under; /* heights */
        float vertical; /* space over and under them */
        float height;
        bool top; /* three lines: everything goes up */
} Places;

static float lead_size(const M3ListItem *o)
{
        return o->image ? 56 : o->avatar ? 40 : o->icon ? 24 : 0;
}

static Places measure(const VulkUI *ui, float width, const char *text,
                      const M3ListItem *o)
{
        Places p = { .pad = vulkui_dp(ui, 16),
                     .gap = vulkui_dp(ui, o->count > 0 ? 12 : 16),
                     .lead = vulkui_dp(ui, lead_size(o)),
                     .trail = vulkui_dp(ui, o->trailing_icon ? 24 : 0) };
        float line = vulkui_line_height(ui, VULKUI_BODY_MEDIUM), least;
        int lines;

        if (o->space > 0)
                p.trail = vulkui_dp(ui, o->space);
        else if (o->trailing && !o->trailing_icon)
                p.trail =
                        vulkui_text_width(ui, VULKUI_LABEL_SMALL, o->trailing);
        p.text = width - 2 * p.pad;
        p.text -= p.lead > 0 ? p.lead + p.gap : 0;
        p.text -= p.trail > 0 ? p.trail + p.gap : 0;
        p.main = vulkui_lines_height(ui, VULKUI_BODY_LARGE, p.text, text, false,
                                     2);
        if (o->overline)
                p.over = vulkui_line_height(ui, VULKUI_LABEL_SMALL);
        if (o->supporting)
                p.under = vulkui_lines_height(ui, VULKUI_BODY_MEDIUM, p.text,
                                              o->supporting, false, 2);
        lines = 1 + (p.over > 0) + (p.under > 0);
        if (p.under > line * 1.5f)
                lines = 3;
        least = lines == 1 ? 56 : lines == 2 ? 72 : 88;
        p.top = lines == 3;
        p.vertical = vulkui_dp(ui, o->count > 0 ? 10 : p.top ? 12 : 8);
        p.height = fmaxf(vulkui_dp(ui, least),
                         fmaxf(p.over + p.main + p.under, p.lead) +
                                 2 * p.vertical);
        return p;
}

float m3_list_item_height(const VulkUI *ui, float width, const char *text,
                          const M3ListItem *o)
{
        return measure(ui, width, text, o ? o : &plain).height;
}

/* the corners: 16 dp at the ends of the group, 4 between the items, and rounder
 * when it is touched or on */
static void corners(VulkUI *ui, VulkUIID id, const M3ListItem *o,
                    float radii[4])
{
        float inner = 4;
        int i;

        if (o->on || (id && vulkui_is_held(ui, id)))
                inner = 16;
        else if (id && vulkui_is_hovered(ui, id))
                inner = 12;
        if (o->count <= 0) {
                inner = o->on ? 16 : 0;
        }
        inner = vulkui_dp(ui, inner);
        if (id)
                inner = m3_size(ui, id, PART_PRESS, inner, VULKUI_SPRING_FAST);
        for (i = 0; i < 4; ++i)
                radii[i] = inner;
        if (o->count <= 0)
                return;
        if (o->index == 0)
                radii[0] = radii[1] = vulkui_dp(ui, 16);
        if (o->index == o->count - 1)
                radii[2] = radii[3] = vulkui_dp(ui, 16);
}

static void draw_lead(VulkUI *ui, VulkUIRect r, const M3ListItem *o,
                      VulkUIColor color)
{
        const VulkUITheme *t = vulkui_theme(ui);

        if (o->image) {
                vulkui_draw_image(ui, o->image, r,
                                  o->count > 0 ? vulkui_dp(ui, 8) : 0);
        } else if (o->avatar) {
                vulkui_draw_rect(ui, r, r.h / 2, t->primary_container);
                vulkui_label(ui, VULKUI_TITLE_MEDIUM, r, VULKUI_CENTER,
                             t->on_primary_container, o->avatar, false);
        } else if (o->icon) {
                vulkui_icon(ui, o->icon, r, color);
        }
}

bool m3_list_item(VulkUI *ui, VulkUIID id, VulkUIRect r, const char *text,
                  const M3ListItem *o)
{
        const VulkUITheme *t = vulkui_theme(ui);
        VulkUIColor main = t->on_surface, other = t->on_surface_variant, back;
        float radii[4], on = 0, y;
        VulkUIRect at;
        bool clicked = false;
        Places p;

        o = o ? o : &plain;
        p = measure(ui, r.w, text, o);
        r = m3_natural(r, 0, p.height);
        if (id && !o->disabled)
                clicked = vulkui_clicked(ui, id, r);
        if (o->on && !id)
                on = 1;
        else if (id)
                on = m3_fraction(ui, id, PART_ON, o->on, VULKUI_SPRING_FLAT);
        main = vulkui_mix(main, t->on_secondary_container, on);
        other = vulkui_mix(other, t->on_secondary_container, on);
        if (o->disabled)
                main = other = vulkui_faded(t->on_surface, M3_DISABLED);
        back = vulkui_blend(o->count > 0 ? t->surface : 0,
                            t->secondary_container, on);

        corners(ui, id, o, radii);
        vulkui_draw_corners(ui, r, radii, back);
        if (id && !o->disabled)
                vulkui_draw_state_corners(ui, id, r, radii, main);

        at.x = r.x + p.pad;
        if (p.lead > 0) {
                at.w = at.h = p.lead;
                at.y = p.top ? r.y + p.vertical : r.y + (r.h - at.h) / 2;
                draw_lead(ui, at, o, other);
                at.x += p.lead + p.gap;
        }
        y = p.over + p.main + p.under;
        y = p.top ? r.y + p.vertical : r.y + (r.h - y) / 2;
        at.y = y;
        at.w = p.text;
        at.h = p.over;
        if (o->overline)
                vulkui_label(ui, VULKUI_LABEL_SMALL, at, VULKUI_LEFT, other,
                             o->overline, false);
        at.y += p.over;
        at.h = p.main;
        vulkui_lines(ui, VULKUI_BODY_LARGE, at, VULKUI_LEFT, main, text, false,
                     2);
        at.y += p.main;
        at.h = p.under;
        if (o->supporting)
                vulkui_lines(ui, VULKUI_BODY_MEDIUM, at, VULKUI_LEFT, other,
                             o->supporting, false, 2);
        if (p.trail > 0) {
                at.w = p.trail;
                at.x = r.x + r.w - p.pad - p.trail;
                at.h = o->trailing_icon ? p.trail : vulkui_dp(ui, 16);
                at.y = p.top ? r.y + p.vertical : r.y + (r.h - at.h) / 2;
                if (o->space > 0) {
                        at.y = r.y;
                        at.h = r.h;
                        if (o->space_at)
                                *o->space_at = at;
                } else if (o->trailing_icon) {
                        vulkui_icon(ui, o->trailing_icon, at, other);
                } else {
                        vulkui_label(ui, VULKUI_LABEL_SMALL, at, VULKUI_RIGHT,
                                     other, o->trailing, false);
                }
        }
        return clicked;
}
