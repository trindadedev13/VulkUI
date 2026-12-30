/* SPDX-License-Identifier: GPL-3.0-only */
/* Chip.kt and Badge.kt */
#include <math.h>

#include "m3.h"

static const M3Chip plain;

/* sizes in pixels, as they are now */
typedef struct Parts {
        float start, lead, lead_gap, text, trail, trail_gap, end;
        float open; /* how much of the first icon is there */
} Parts;

static bool has_mark(const M3Chip *o)
{
        return o->style == M3_CHIP_FILTER && !o->icon && !o->avatar;
}

static Parts measure(VulkUI *ui, VulkUIID id, const char *label,
                     const M3Chip *o)
{
        float eight = vulkui_dp(ui, 8), icon = vulkui_dp(ui, 18);
        bool input = o->style == M3_CHIP_INPUT;
        Parts p = { .start = eight,
                    .lead_gap = eight,
                    .trail_gap = eight,
                    .end = eight,
                    .text = vulkui_text_width(ui, VULKUI_LABEL_LARGE, label),
                    .open = 1 };

        if (o->avatar) {
                p.lead = vulkui_dp(ui, 24);
                p.start = vulkui_dp(ui, 4);
        } else if (o->icon) {
                p.lead = icon;
        } else if (has_mark(o)) {
                p.open = m3_fraction(ui, id, PART_OPEN, o->on,
                                     o->on ? VULKUI_SPRING_FAST :
                                             VULKUI_SPRING_FLAT);
                p.lead = icon * p.open;
        } else if (input) {
                p.start = vulkui_dp(ui, 4);
        }
        if (o->trailing_icon)
                p.trail = icon;
        else if (input)
                p.end = vulkui_dp(ui, 4);
        return p;
}

float m3_chip_width(VulkUI *ui, VulkUIID id, const char *label, const M3Chip *o)
{
        Parts p = measure(ui, id, label, o ? o : &plain);

        return p.start + p.lead + p.lead_gap + p.text + p.trail_gap + p.trail +
               p.end;
}

typedef struct Colors {
        M3Surface surface;
        VulkUIColor lead, trail;
} Colors;

static Colors colors(VulkUI *ui, VulkUIID id, const M3Chip *o)
{
        const VulkUITheme *t = vulkui_theme(ui);
        bool input = o->style == M3_CHIP_INPUT;
        bool on = o->on && (input || o->style == M3_CHIP_FILTER);
        Colors c = { .surface = { .content = t->on_surface_variant,
                                  .outline = t->outline_variant,
                                  .disabled = o->disabled },
                     .lead = input ? t->on_surface_variant : t->primary,
                     .trail = t->on_surface_variant };

        if (o->style == M3_CHIP_ASSIST) {
                c.surface.content = t->on_surface;
                c.trail = t->primary;
        }
        if (o->elevated && !input)
                c.surface.container = t->surface_container_low;
        else if (!on)
                c.surface.border = vulkui_border(ui, 1);
        if (on) {
                c.surface.container = t->secondary_container;
                c.surface.content = c.trail = t->on_secondary_container;
                c.lead = input ? t->primary : t->on_secondary_container;
        }
        if (o->disabled) {
                VulkUIColor gray = vulkui_faded(t->on_surface, M3_DISABLED);

                if (c.surface.container)
                        c.surface.container =
                                vulkui_faded(t->on_surface, 0.12f);
                c.surface.outline = vulkui_faded(t->on_surface, 0.12f);
                c.surface.content = c.lead = c.trail = gray;
        } else if (o->elevated && !input) {
                c.surface.elevation = m3_elevation(ui, id, 1, 3);
        } else if (on && !input) {
                c.surface.elevation = m3_elevation(ui, id, 0, 1);
        }
        return c;
}

bool m3_chip(VulkUI *ui, VulkUIID id, VulkUIRect r, const char *label,
             const M3Chip *o)
{
        VulkUIID trailing = vulkui_sub_id(id, 1);
        float radius = vulkui_dp(ui, 8), icon = vulkui_dp(ui, 18), x, y;
        VulkUIRect at;
        bool clicked, removed = false;
        Colors c;
        Parts p;

        o = o ? o : &plain;
        p = measure(ui, id, label, o);
        r = m3_natural(r, m3_chip_width(ui, id, label, o), vulkui_dp(ui, 32));
        clicked = vulkui_clicked(ui, id, m3_touch_area(ui, r)) && !o->disabled;
        if (o->trailing_icon && o->trailing_clicked && !o->disabled) {
                at = r;
                at.w = p.trail_gap + p.trail + p.end;
                at.x = r.x + r.w - at.w;
                removed = vulkui_clicked(ui, trailing, at);
        }
        c = colors(ui, id, o);
        m3_round_surface(ui, id, r, radius, &c.surface);

        x = r.x + p.start;
        y = r.y + r.h / 2;
        if (o->avatar) {
                at.x = x;
                at.y = y - p.lead / 2;
                at.w = at.h = p.lead;
                vulkui_draw_image(ui, o->avatar, at, p.lead / 2);
        } else if (o->icon || (has_mark(o) && p.open > 0)) {
                vulkui_icon_at(ui, o->icon ? o->icon : VULKUI_ICON_CHECK,
                               x + p.lead / 2, y, icon, 0,
                               vulkui_faded(c.lead, p.open));
        }
        at.x = x + p.lead + p.lead_gap;
        at.y = r.y;
        at.h = r.h;
        at.w = r.x + r.w - p.end - p.trail - p.trail_gap - at.x + 1;
        vulkui_label(ui, VULKUI_LABEL_LARGE, at, VULKUI_LEFT, c.surface.content,
                     label, false);
        if (o->trailing_icon) {
                x = r.x + r.w - p.end - icon / 2;
                if (o->trailing_clicked && !o->disabled)
                        vulkui_draw_state_circle(ui, trailing, x, y,
                                                 vulkui_dp(ui, 14), c.trail);
                vulkui_icon_at(ui, o->trailing_icon, x, y, icon, 0, c.trail);
        }
        if (removed)
                *o->trailing_clicked = true;
        return clicked && !removed;
}

void m3_badge(VulkUI *ui, VulkUIRect icon, const char *text)
{
        const VulkUITheme *t = vulkui_theme(ui);
        VulkUIRect r = { icon.x + icon.w, icon.y, 0, 0 };

        if (!text || !text[0]) {
                r.w = r.h = vulkui_dp(ui, 6);
                r.x -= r.w;
                vulkui_draw_rect(ui, r, r.h / 2, t->error);
                return;
        }
        r.h = vulkui_dp(ui, 16);
        r.w = fmaxf(r.h, vulkui_text_width(ui, VULKUI_LABEL_SMALL, text) +
                                 vulkui_dp(ui, 8));
        r.x -= vulkui_dp(ui, 12);
        r.y -= vulkui_dp(ui, 2);
        vulkui_draw_rect(ui, r, r.h / 2, t->error);
        vulkui_label(ui, VULKUI_LABEL_SMALL, r, VULKUI_CENTER, t->on_error,
                     text, false);
}
