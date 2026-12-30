/* SPDX-License-Identifier: GPL-3.0-only */
#include <math.h>

#include "lg.h"

#define ROW 52 /* dp */
#define RADIUS 26
#define SIDE 16
#define ICON 30

static float radius_of(const VulkUI *ui, VulkUIRect group)
{
        return fminf(vulkui_dp(ui, RADIUS), group.h / 2);
}

VulkUIRect glass_group(VulkUI *ui, VulkUIColumn *c, const char *header,
                       int rows)
{
        const GlassTheme *t = glass_theme(ui);
        VulkUIRect r;

        if (header) {
                r = vulkui_next(c, vulkui_dp(ui, 32));
                r.x += vulkui_dp(ui, SIDE);
                r.w -= 2 * vulkui_dp(ui, SIDE);
                vulkui_label(ui, VULKUI_GLASS_BODY, r, VULKUI_LEFT,
                             t->secondary, header, true);
                c->y -= vulkui_dp(ui, 6);
        }
        r = vulkui_next(c, vulkui_dp(ui, ROW) * (float)rows);
        vulkui_draw_rect(ui, r, radius_of(ui, r), t->group);
        return r;
}

bool glass_row(VulkUI *ui, VulkUIID id, VulkUIRect group, int i, int rows,
               const GlassRow *o)
{
        const GlassTheme *t = glass_theme(ui);
        float h = group.h / (float)rows, side = vulkui_dp(ui, SIDE);
        float icon = vulkui_dp(ui, ICON), held;
        VulkUIRect r = { group.x, group.y + (float)i * h, group.w, h }, in, at;
        bool clicked = vulkui_clicked(ui, id, r);

        held = vulkui_spring(ui, id, PART_PRESS, vulkui_is_held(ui, id) ? 1 : 0,
                             VULKUI_SPRING_FLAT);
        if (held > 0.01f && !o->end) {
                vulkui_push_round_clip(ui, group, radius_of(ui, group));
                vulkui_draw_rect(ui, r, 0, vulkui_faded(t->fill, held));
                vulkui_pop_clip(ui);
        }
        in = (VulkUIRect){ r.x + side, r.y, r.w - 2 * side, r.h };
        if (o->icon) {
                at = (VulkUIRect){ in.x, r.y + (h - icon) / 2, icon, icon };
                if (o->icon_back)
                        vulkui_draw_rect(ui, at, vulkui_dp(ui, 8),
                                         o->icon_back);
                vulkui_icon_at(ui, o->icon | VULKUI_ICON_FILLED,
                               at.x + icon / 2, at.y + icon / 2,
                               vulkui_dp(ui, o->icon_back ? 20 : 24), 0,
                               o->icon_back ? vulkui_rgb(0xFFFFFF) : t->accent);
                in.x += icon + vulkui_dp(ui, 12);
                in.w -= icon + vulkui_dp(ui, 12);
        }
        if (i + 1 < rows) {
                float thin = fmaxf(1, roundf(vulkui_dp_exact(ui, 0.5f)));

                vulkui_draw_rect(
                        ui, (VulkUIRect){ in.x, r.y + h - thin, in.w, thin }, 0,
                        t->separator);
        }
        if (o->arrow) {
                float size = vulkui_dp(ui, 20);

                vulkui_icon_at(ui, VULKUI_ICON_CHEVRON_RIGHT,
                               in.x + in.w - size * 0.35f, r.y + h / 2, size, 0,
                               t->tertiary);
                in.w -= size * 0.8f;
        }
        if (o->end)
                *o->end = (VulkUIRect){ in.x + in.w - vulkui_dp(ui, 63), r.y,
                                        vulkui_dp(ui, 63), h };
        if (o->detail) {
                float w = fminf(
                        vulkui_text_width(ui, VULKUI_GLASS_BODY, o->detail) + 1,
                        in.w / 2);

                at = (VulkUIRect){ in.x + in.w - w, r.y, w, h };
                vulkui_label(ui, VULKUI_GLASS_BODY, at, VULKUI_RIGHT,
                             t->secondary, o->detail, false);
                in.w -= w + vulkui_dp(ui, 8);
        }
        if (o->end)
                in.w -= vulkui_dp(ui, 63 + 8);
        if (o->title)
                vulkui_label(ui, VULKUI_GLASS_BODY, in, VULKUI_LEFT,
                             o->destructive ? t->red : t->label, o->title,
                             false);
        return clicked;
}
