/* SPDX-License-Identifier: GPL-3.0-only */
#include <math.h>

#include "lg.h"

#define ROW 52 /* dp */
#define RADIUS 26
#define SIDE 16
#define ICON 30

/* a card, or a part of one that has other rows over or under it */
static void draw_card(VulkUI *ui, VulkUIRect r, bool first, bool last,
                      VulkUIColor c)
{
        float radius = vulkui_dp(ui, RADIUS);
        float top = first ? radius : 0, bottom = last ? radius : 0;
        float radii[4] = { top, top, bottom, bottom };

        vulkui_draw_smooth(ui, r, radii, c, c);
}

/* the light also comes from above here */
static void draw_square(VulkUI *ui, VulkUIRect r, VulkUIColor c)
{
        float radius = vulkui_dp(ui, 8);
        float radii[4] = { radius, radius, radius, radius };

        vulkui_draw_smooth(ui, r, radii,
                           vulkui_blend(c, vulkui_rgb(0xFFFFFF), 0.07f),
                           vulkui_blend(c, vulkui_rgb(0x000000), 0.05f));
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
        draw_card(ui, r, true, true, t->group);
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
        if (held > 0.01f && !o->end)
                draw_card(ui, r, i == 0, i + 1 == rows,
                          vulkui_faded(t->fill, held));
        in = (VulkUIRect){ r.x + side, r.y, r.w - 2 * side, r.h };
        if (o->icon) {
                at = (VulkUIRect){ in.x, r.y + (h - icon) / 2, icon, icon };
                if (o->icon_back)
                        draw_square(ui, at, o->icon_back);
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
