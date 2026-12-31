/* SPDX-License-Identifier: GPL-3.0-only */
#include <math.h>

#include "lg.h"

#define HEIGHT 62 /* dp */
#define MARGIN 21
#define WIDEST 92 /* of a tab */

static float bottom_of(const VulkUI *ui)
{
        return fmaxf(ui->frame.inset_bottom, vulkui_dp(ui, 12)) +
               vulkui_dp(ui, 4);
}

float glass_tab_bar_height(const VulkUI *ui)
{
        return bottom_of(ui) + vulkui_dp(ui, HEIGHT + 12);
}

/* red, on the corner of the icon */
static void draw_badge(VulkUI *ui, float x, float y, const char *text)
{
        const GlassTheme *t = glass_theme(ui);
        float h = vulkui_dp(ui, text[0] ? 18 : 9), w = h;
        VulkUIRect r;

        if (text[0])
                w = fmaxf(h, vulkui_bold_width(ui, VULKUI_GLASS_CAPTION, text) +
                                     vulkui_dp(ui, 9));
        r = (VulkUIRect){ x - h / 2, y - h / 2, w, h };
        vulkui_draw_rect(ui, r, h / 2, t->red);
        if (text[0])
                vulkui_label(ui, VULKUI_GLASS_CAPTION, r, VULKUI_CENTER,
                             vulkui_rgb(0xFFFFFF), text, true);
}

/* The contents of the bar, in a color of its own where the pill is. */
static void draw_tab(VulkUI *ui, VulkUIRect r, const GlassItem *item, float on)
{
        const GlassTheme *t = glass_theme(ui);
        VulkUIColor c =
                vulkui_blend(t->label, t->accent, vulkui_clamp(on, 0, 1));
        float icon = vulkui_dp(ui, 26);
        float line = vulkui_line_height(ui, VULKUI_GLASS_CAPTION_2);
        float y = r.y + (r.h - icon - line) / 2;

        if (!item->label)
                y = r.y + (r.h - icon) / 2;
        vulkui_icon_at(ui, item->icon | VULKUI_ICON_FILLED, r.x + r.w / 2,
                       y + icon / 2, icon, 0, c);
        if (item->label)
                vulkui_label(ui, VULKUI_GLASS_CAPTION_2,
                             (VulkUIRect){ r.x, y + icon, r.w, line },
                             VULKUI_CENTER, c, item->label, on > 0.5f);
        if (item->badge)
                draw_badge(ui, r.x + (r.w + icon) / 2, y + icon * 0.16f,
                           item->badge);
}

bool glass_tab_bar(VulkUI *ui, VulkUIID id, const GlassTabBar *o, int *selected)
{
        const GlassTheme *t = glass_theme(ui);
        const VulkUIFrame *f = &ui->frame;
        float h = vulkui_dp(ui, HEIGHT), pad = vulkui_dp(ui, 4), one, at, press;
        float margin = vulkui_dp(ui, MARGIN), gap = vulkui_dp(ui, 10), x, y;
        float action = o->action ? h + gap : 0;
        float w = fminf(f->width - 2 * margin - action,
                        vulkui_dp(ui, WIDEST) * (float)o->n + 2 * pad);
        VulkUIRect bar = { (f->width - w - action) / 2,
                           f->height - bottom_of(ui) - h, w, h };
        VulkUIRect in = vulkui_inset(bar, pad), pill;
        bool held, changed = false, tapped = false;
        VulkUIID button = vulkui_sub_id(id, 1);
        int i;

        if (o->n <= 0)
                return false;
        if (o->action && o->n > 1 && w < f->width - 2 * margin - action) {
                bar.x = margin; /* one at each side */
                in.x = margin + pad;
        }
        one = in.w / (float)o->n;
        held = vulkui_dragged(ui, id, bar, &x, &y);
        at = (float)*selected;
        if (held) {
                at = vulkui_clamp((ui->touch.x - in.x) / one - 0.5f, 0,
                                  (float)o->n - 1);
                if (ui->touch.released) {
                        i = (int)(at + 0.5f);
                        changed = i != *selected;
                        *selected = i;
                        at = (float)i;
                        held = false;
                        tapped = true;
                }
        }
        at = vulkui_spring(ui, id, PART_ON, at, VULKUI_SPRING);
        press = glass_moved(ui, id, held, tapped,
                            held ? 0 : at - (float)*selected);

        glass_surface(ui, bar, h / 2, GLASS_REGULAR);
        if (o->action) {
                VulkUIRect r = { f->width - margin - h, bar.y, h, h };
                bool clicked = glass_button(ui, button, r, o->action, NULL,
                                            GLASS_REGULAR);

                if (o->action_clicked)
                        *o->action_clicked = clicked;
        }
        pill = (VulkUIRect){ in.x + at * one, in.y, one, in.h };
        vulkui_draw_rect(ui, pill, pill.h / 2,
                         vulkui_faded(t->fill, vulkui_clamp(1 - press, 0, 1)));
        for (i = 0; i < o->n; ++i)
                draw_tab(ui, vulkui_split(in, i, o->n, 0), &o->items[i],
                         1 - fabsf(at - (float)i));
        glass_lens(ui,
                   vulkui_middle(pill, pill.w + vulkui_dp_exact(ui, 14) * press,
                                 pill.h + vulkui_dp_exact(ui, 20) * press),
                   press);
        return changed;
}
