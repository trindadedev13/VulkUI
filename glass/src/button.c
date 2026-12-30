/* SPDX-License-Identifier: GPL-3.0-only */
#include <math.h>

#include "lg.h"

#define ICON 22 /* dp */
#define GAP 6
#define SIDE 18

float glass_button_width(const VulkUI *ui, VulkUIIcon icon, const char *text)
{
        float w = 0;

        if (text)
                w = vulkui_bold_width(ui, VULKUI_GLASS_BODY, text);
        if (icon)
                w += vulkui_dp(ui, ICON) + (text ? vulkui_dp(ui, GAP) : 0);
        return w + 2 * vulkui_dp(ui, SIDE);
}

/* both in the middle, side by side */
static void contents(VulkUI *ui, VulkUIRect r, VulkUIIcon icon,
                     const char *text, VulkUIColor color)
{
        float size = vulkui_dp(ui, ICON), gap = vulkui_dp(ui, GAP), w;

        if (!text) {
                size = fminf(size, r.h * 0.6f);
                vulkui_icon_at(ui, icon, r.x + r.w / 2, r.y + r.h / 2, size, 0,
                               color);
                return;
        }
        if (icon) {
                w = fminf(vulkui_bold_width(ui, VULKUI_GLASS_BODY, text),
                          fmaxf(r.w - size - gap - r.h / 2, 0));
                r.x += (r.w - size - gap - w) / 2;
                vulkui_icon_at(ui, icon, r.x + size / 2, r.y + r.h / 2, size, 0,
                               color);
                r.x += size + gap;
                r.w = w + 1;
        } else {
                r = (VulkUIRect){ r.x + r.h / 4, r.y, r.w - r.h / 2, r.h };
        }
        vulkui_label(ui, VULKUI_GLASS_BODY, r, VULKUI_CENTER, color, text,
                     true);
}

bool glass_button(VulkUI *ui, VulkUIID id, VulkUIRect r, VulkUIIcon icon,
                  const char *text, GlassKind kind)
{
        const GlassTheme *t = glass_theme(ui);
        float radius = fminf(r.w, r.h) / 2;
        bool clicked = vulkui_clicked(ui, id, r);
        VulkUIMark mark = vulkui_mark(ui);

        glass_surface(ui, r, radius, kind);
        glass_glow(ui, id, r, radius);
        contents(ui, r, icon, text,
                 kind == GLASS_PROMINENT ? t->on_accent : t->label);
        glass_give(ui, id, mark, r);
        return clicked;
}

/* an opaque one is only a bit darker while it is held */
static float pressed(VulkUI *ui, VulkUIID id)
{
        return vulkui_spring(ui, id, PART_PRESS, vulkui_is_held(ui, id) ? 1 : 0,
                             VULKUI_SPRING_FLAT);
}

bool glass_text_button(VulkUI *ui, VulkUIID id, VulkUIRect r, const char *text)
{
        bool clicked = vulkui_clicked(ui, id, r);

        vulkui_label(ui, VULKUI_GLASS_BODY, r, VULKUI_CENTER,
                     vulkui_faded(glass_theme(ui)->accent,
                                  1 - 0.7f * pressed(ui, id)),
                     text, false);
        return clicked;
}

bool glass_flat_button(VulkUI *ui, VulkUIID id, VulkUIRect r, const char *text,
                       VulkUIColor back, VulkUIColor color)
{
        bool clicked = vulkui_clicked(ui, id, r);
        VulkUIMark mark = vulkui_mark(ui);

        vulkui_draw_rect(ui, r, r.h / 2, back);
        glass_glow(ui, id, r, r.h / 2);
        contents(ui, r, 0, text, color);
        glass_give(ui, id, mark, r);
        return clicked;
}

int glass_button_group(VulkUI *ui, VulkUIID id, VulkUIRect r,
                       const GlassItem *items, int n)
{
        const GlassTheme *t = glass_theme(ui);
        VulkUIMemory *m = vulkui_remember(ui, id);
        int which = m ? m->i[0] : 0; /* the last one that was held */
        VulkUIMark mark = vulkui_mark(ui);
        int i, clicked = -1;

        glass_surface(ui, r, r.h / 2, GLASS_REGULAR);
        for (i = 0; i < n; ++i) {
                VulkUIRect at = vulkui_split(r, i, n, 0);
                VulkUIID one = vulkui_sub_id(id, (uint32_t)i + 1);
                VulkUIColor c = items[i].destructive ? t->red :
                                items[i].on          ? t->accent :
                                                       t->label;

                if (vulkui_clicked(ui, one, at) && !items[i].disabled)
                        clicked = i;
                if (vulkui_is_held(ui, one))
                        which = i;
                if (items[i].disabled)
                        c = t->tertiary;
                else
                        glass_glow(ui, one, r, r.h / 2);
                contents(ui, at, items[i].icon, items[i].label, c);
        }
        /* all of it is a single piece, so it moves together */
        m = vulkui_remember(ui, id);
        if (m)
                m->i[0] = which;
        glass_give(ui, vulkui_sub_id(id, (uint32_t)which + 1), mark, r);
        return clicked;
}
