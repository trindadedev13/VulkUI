/* SPDX-License-Identifier: GPL-3.0-only */
/* Tooltip.kt */
#include <math.h>

#include "m3.h"

#define STAY 1.5f /* seconds after a long press */

/* whether it is there now */
static bool wanted(VulkUI *ui, VulkUIID widget, VulkUIID id)
{
        VulkUIMemory *m;
        bool pressed = vulkui_long_pressed(ui, widget);

        m = vulkui_remember(ui, id);
        if (!m)
                return false;
        if (pressed) {
                m->f[0] = STAY;
                ui->held = id; /* it is not a click anymore */
        } else if (m->f[0] > 0 && ui->held != id) {
                m->f[0] -= ui->dt;
                if (m->f[0] > 0)
                        vulkui_animate_after(ui, m->f[0]);
        }
        return m->f[0] > 0 || vulkui_is_hovered(ui, widget);
}

void m3_tooltip(VulkUI *ui, VulkUIID widget, VulkUIRect anchor,
                const char *text)
{
        VulkUIID id = vulkui_sub_id(widget, 77);
        const VulkUITheme *t = vulkui_theme(ui);
        VulkUILayer what = { .id = id,
                             .entrance = ENTER_GROWING,
                             .level = LEVEL_TOOLTIP };
        float limit = vulkui_dp(ui, 200 - 16), w, h;
        VulkUIRect in;

        if (!wanted(ui, widget, id))
                return;
        w = fminf(vulkui_text_width(ui, VULKUI_BODY_SMALL, text), limit);
        h = vulkui_lines_height(ui, VULKUI_BODY_SMALL, w + 1, text, false, 0);
        what.panel = m3_next_to(ui, anchor,
                                fmaxf(w + vulkui_dp(ui, 16), vulkui_dp(ui, 40)),
                                fmaxf(h + vulkui_dp(ui, 8), vulkui_dp(ui, 24)),
                                vulkui_dp(ui, 4));
        what.pivot_x = anchor.x + anchor.w / 2;
        what.pivot_y = what.panel.y < anchor.y ? what.panel.y + what.panel.h :
                                                 what.panel.y;
        if (!vulkui_layer_begin(ui, &what))
                return;
        vulkui_draw_rect(ui, what.panel, vulkui_dp(ui, 4), t->inverse_surface);
        in = vulkui_middle(what.panel, w + 1, h);
        vulkui_lines(ui, VULKUI_BODY_SMALL, in, VULKUI_LEFT,
                     t->inverse_on_surface, text, false, 0);
        vulkui_layer_end(ui);
}

bool m3_rich_tooltip(VulkUI *ui, VulkUIID id, VulkUIRect anchor,
                     const M3RichTooltip *o, bool *open)
{
        const VulkUITheme *t = vulkui_theme(ui);
        VulkUILayer what = { .id = id,
                             .entrance = ENTER_GROWING,
                             .level = LEVEL_TOOLTIP };
        float pad = vulkui_dp(ui, 16), w, text, h, x;
        VulkUIRect in;
        bool clicked = false;

        if (!*open)
                return false;
        w = vulkui_text_width(ui, VULKUI_BODY_MEDIUM, o->text);
        if (o->title)
                w = fmaxf(w,
                          vulkui_bold_width(ui, VULKUI_TITLE_SMALL, o->title));
        w = vulkui_clamp(w + 1, vulkui_dp(ui, 40),
                         fminf(vulkui_dp(ui, 320),
                               ui->frame.width - vulkui_dp(ui, 16)) -
                                 2 * pad);
        text = vulkui_lines_height(ui, VULKUI_BODY_MEDIUM, w, o->text, false,
                                   0);
        h = text + vulkui_dp(ui, o->title ? 36 : 16) +
            vulkui_dp(ui, o->action ? 52 : 12);
        what.panel = m3_next_to(ui, anchor, w + 2 * pad, h, vulkui_dp(ui, 4));
        what.pivot_x = anchor.x + anchor.w / 2;
        what.pivot_y = what.panel.y < anchor.y ? what.panel.y + h :
                                                 what.panel.y;
        if (!vulkui_layer_begin(ui, &what))
                return false;
        vulkui_clicked(ui, id, what.panel);
        vulkui_draw_shadow(ui, what.panel, vulkui_dp(ui, 12), vulkui_dp(ui, 3));
        vulkui_draw_rect(ui, what.panel, vulkui_dp(ui, 12),
                         t->surface_container);
        in = what.panel;
        in.x += pad;
        in.w = w;
        in.y += vulkui_dp(ui, 12);
        if (o->title) {
                in.h = vulkui_dp(ui, 20);
                vulkui_label(ui, VULKUI_TITLE_SMALL, in, VULKUI_LEFT,
                             t->on_surface_variant, o->title, false);
                in.y += vulkui_dp(ui, 24);
        }
        in.h = text;
        vulkui_lines(ui, VULKUI_BODY_MEDIUM, in, VULKUI_LEFT,
                     t->on_surface_variant, o->text, false, 0);
        if (o->action) {
                x = what.panel.x + vulkui_dp(ui, 8) +
                    m3_text_button_width(ui, o->action);
                clicked = m3_text_button(ui, vulkui_sub_id(id, 1), &x,
                                         what.panel.y + h - vulkui_dp(ui, 28),
                                         o->action, t->primary);
        }
        /* a tap anywhere else closes it, and still does what it does */
        if (clicked || (vulkui_layer_is_old(ui, id) && ui->real.pressed &&
                        !vulkui_touches(ui, what.panel)))
                *open = false;
        vulkui_layer_end(ui);
        return clicked;
}
