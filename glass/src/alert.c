/* SPDX-License-Identifier: GPL-3.0-only */
#include <math.h>

#include "lg.h"

GlassAnswer glass_alert(VulkUI *ui, VulkUIID id, const GlassAlert *o)
{
        const GlassTheme *t = glass_theme(ui);
        const VulkUIFrame *f = &ui->frame;
        float w = fminf(vulkui_dp(ui, 320), f->width - vulkui_dp(ui, 32));
        float pad = vulkui_dp(ui, 14), side = vulkui_dp(ui, 10);
        float in = w - 2 * (pad + side), button = vulkui_dp(ui, 48);
        float gap = vulkui_dp(ui, 8), title = 0, text = 0, h, bottom;
        VulkUIRect r, line;
        VulkUILayer what = { .id = id,
                             .entrance = ENTER_DIALOG,
                             .level = LEVEL_MODAL,
                             .modal = true,
                             .scrim = t->dark ? 0.45f : 0.2f };
        GlassAnswer answer = GLASS_WAITING;
        VulkUIColor main = o->destructive ? t->red : t->accent;

        if (o->title)
                title = vulkui_lines_height(ui, VULKUI_GLASS_BODY, in, o->title,
                                            true, 0);
        if (o->text)
                text = vulkui_lines_height(ui, VULKUI_GLASS_SUBHEADLINE, in,
                                           o->text, false, 0) +
                       gap;
        h = pad + side + title + text + vulkui_dp(ui, 22) + button + pad;
        bottom = f->height - fmaxf(f->inset_bottom, f->inset_keyboard);
        r = (VulkUIRect){
                floorf((f->width - w) / 2),
                floorf(f->inset_top + (bottom - f->inset_top - h) / 2), w, h
        };
        what.panel = r;
        what.pivot_x = r.x + w / 2;
        what.pivot_y = r.y + h / 2;
        if (!vulkui_layer_begin(ui, &what))
                return GLASS_WAITING;
        /* only the buttons close it, or the one to go back */
        vulkui_clicked(ui, vulkui_sub_id(id, 0),
                       (VulkUIRect){ 0, 0, f->width, f->height });
        if (vulkui_layer_is_old(ui, id) && !ui->muted &&
            vulkui_back_pressed(ui))
                answer = GLASS_DISMISSED;
        glass_surface(ui, r, vulkui_dp(ui, 34), GLASS_REGULAR);

        line = (VulkUIRect){ r.x + pad + side, r.y + pad + side, in, title };
        if (o->title)
                vulkui_lines(ui, VULKUI_GLASS_BODY, line, VULKUI_LEFT, t->label,
                             o->title, true, 0);
        line.y += title + gap;
        line.h = text;
        if (o->text)
                vulkui_lines(ui, VULKUI_GLASS_SUBHEADLINE, line, VULKUI_LEFT,
                             t->label, o->text, false, 0);

        line = (VulkUIRect){ r.x + pad, r.y + h - pad - button, w - 2 * pad,
                             button };
        if (o->dismiss) {
                if (glass_flat_button(ui, vulkui_sub_id(id, 1),
                                      vulkui_split(line, 0, 2, gap), o->dismiss,
                                      t->fill, t->label))
                        answer = GLASS_DISMISSED;
                line = vulkui_split(line, 1, 2, gap);
        }
        if (glass_flat_button(ui, vulkui_sub_id(id, 2), line,
                              o->confirm ? o->confirm : "OK", main,
                              o->destructive ? vulkui_rgb(0xFFFFFF) :
                                               t->on_accent))
                answer = GLASS_CONFIRMED;
        vulkui_layer_end(ui);
        return answer;
}
