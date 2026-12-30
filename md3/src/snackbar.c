/* SPDX-License-Identifier: GPL-3.0-only */
/* Snackbar.kt and SnackbarHost.kt */
#include <math.h>

#include "m3.h"

M3Answer m3_snackbar(VulkUI *ui, VulkUIID id, VulkUIRect area, const char *text,
                     const M3Snackbar *o)
{
        static const M3Snackbar plain;
        const VulkUITheme *t = vulkui_theme(ui);
        VulkUILayer what = { .id = id,
                             .entrance = ENTER_GROWING,
                             .level = LEVEL_SNACKBAR };
        float pad = vulkui_dp(ui, 16), edge = vulkui_dp(ui, 12), end, x, y;
        VulkUIMemory *m = vulkui_remember(ui, id);
        M3Answer answer = M3_WAITING;
        VulkUIRect in;
        float left = 4;

        o = o ? o : &plain;
        if (m) {
                if (!vulkui_layer_is_old(ui, id))
                        m->f[0] = 0;
                left = (o->seconds > 0 ? o->seconds : 4) - m->f[0];
                m->f[0] += ui->dt;
        }
        what.panel = area;
        what.panel.w = fminf(area.w - 2 * edge, vulkui_dp(ui, 600));
        what.panel.x = area.x + (area.w - what.panel.w) / 2;

        /* the buttons take the end */
        end = vulkui_dp(ui, 16);
        if (o->close)
                end = vulkui_dp(ui, 48);
        if (o->action)
                end += m3_text_button_width(ui, o->action) -
                       (o->close ? 0 : vulkui_dp(ui, 8));
        in.x = what.panel.x + pad;
        in.w = what.panel.w - pad - end;
        in.h = vulkui_lines_height(ui, VULKUI_BODY_MEDIUM, in.w, text, false,
                                   0);
        what.panel.h = fmaxf(vulkui_dp(ui, 48),
                             in.h + floorf(vulkui_dp_exact(ui, 28)));
        what.panel.y = area.y + area.h - edge - what.panel.h;
        in.y = what.panel.y + (what.panel.h - in.h) / 2;
        what.pivot_x = what.panel.x + what.panel.w / 2;
        what.pivot_y = what.panel.y + what.panel.h / 2;
        if (!vulkui_layer_begin(ui, &what))
                return M3_WAITING;

        vulkui_clicked(ui, id, what.panel);
        vulkui_draw_shadow(ui, what.panel, vulkui_dp(ui, 4), vulkui_dp(ui, 6));
        vulkui_draw_rect(ui, what.panel, vulkui_dp(ui, 4), t->inverse_surface);
        vulkui_lines(ui, VULKUI_BODY_MEDIUM, in, VULKUI_LEFT,
                     t->inverse_on_surface, text, false, 0);
        x = what.panel.x + what.panel.w;
        y = what.panel.y + what.panel.h / 2;
        if (o->close) {
                M3IconButton look = { .content = t->inverse_on_surface };
                float size = vulkui_dp(ui, 40);
                VulkUIRect r = { x - vulkui_dp(ui, 44), y - size / 2, size,
                                 size };

                if (m3_icon_button(ui, vulkui_sub_id(id, 1), r,
                                   VULKUI_ICON_CLOSE, &look))
                        answer = M3_DISMISSED;
                x -= vulkui_dp(ui, 48);
        } else {
                x -= vulkui_dp(ui, 8);
        }
        if (o->action && m3_text_button(ui, vulkui_sub_id(id, 2), &x, y,
                                        o->action, t->inverse_primary))
                answer = M3_CONFIRMED;
        vulkui_layer_end(ui);
        if (answer != M3_WAITING)
                return answer;
        if (left <= 0)
                return M3_DISMISSED;
        vulkui_animate_after(ui, left);
        return M3_WAITING;
}
