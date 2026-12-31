/* SPDX-License-Identifier: GPL-3.0-only */
#include <math.h>

#include "lg.h"

bool glass_field(VulkUI *ui, VulkUIID id, VulkUIRect r, char *text, size_t size,
                 const GlassField *o)
{
        static const GlassField plain;
        const GlassTheme *t = glass_theme(ui);
        VulkUIID clear = vulkui_sub_id(id, 1);
        float side = vulkui_dp(ui, 14), icon = vulkui_dp(ui, 22);
        VulkUIRect in = r, end;
        VulkUIEditor editor = { .font = VULKUI_GLASS_BODY,
                                .color = t->label,
                                .cursor = t->accent,
                                .touch = r };
        float radius = r.h / 2;
        bool changed, empty;

        o = o ? o : &plain;
        if (o->lines > 1)
                radius = fminf(radius, vulkui_dp(ui, 22));
        editor.password = o->password;
        editor.lines = o->lines > 1;
        editor.kind = o->input;
        if (o->flat)
                vulkui_draw_rect(ui, r, radius, t->fill);
        else
                glass_surface(ui, r, radius, GLASS_REGULAR);
        if (o->error)
                vulkui_draw_outline(ui, r, radius, vulkui_dp_exact(ui, 1.5f),
                                    t->red);
        in.x += side;
        in.w -= 2 * side;
        if (o->icon) {
                vulkui_icon_at(ui, o->icon, in.x + icon / 2, r.y + r.h / 2,
                               icon, 0, t->label);
                in.x += icon + vulkui_dp(ui, 8);
                in.w -= icon + vulkui_dp(ui, 8);
        }
        if (editor.lines) {
                in.y += side;
                in.h -= 2 * side;
                if (!(ui->edit.id == id ? ui->edit.text[0] : text[0]) &&
                    o->placeholder)
                        vulkui_label(
                                ui, VULKUI_GLASS_BODY,
                                (VulkUIRect){ in.x, in.y, in.w,
                                              vulkui_line_height(
                                                      ui, VULKUI_GLASS_BODY) },
                                VULKUI_LEFT, t->secondary, o->placeholder,
                                false);
                return vulkui_editor(ui, id, in, text, size, &editor);
        }
        empty = text[0] == '\0' && !(ui->edit.id == id && ui->edit.text[0]);
        if (!empty || o->end)
                in.w -= icon + vulkui_dp(ui, 6);
        in.h = vulkui_line_height(ui, VULKUI_GLASS_BODY);
        in.y += (r.h - in.h) / 2;
        if (empty && o->placeholder)
                vulkui_label(ui, VULKUI_GLASS_BODY, in, VULKUI_LEFT,
                             t->secondary, o->placeholder, false);
        changed = vulkui_editor(ui, id, in, text, size, &editor);
        end = (VulkUIRect){ r.x + r.w - r.h, r.y, r.h, r.h };
        if (o->end_clicked)
                *o->end_clicked = false;
        if (empty && o->end) {
                bool clicked = vulkui_clicked(ui, vulkui_sub_id(id, 2), end);

                vulkui_icon_at(ui, o->end, end.x + r.h / 2, r.y + r.h / 2,
                               vulkui_dp(ui, 24), 0, t->label);
                if (o->end_clicked)
                        *o->end_clicked = clicked;
        }
        if (empty)
                return changed;
        /* clears it */
        vulkui_icon_at(ui, VULKUI_ICON_CANCEL | VULKUI_ICON_FILLED,
                       end.x + r.h / 2, r.y + r.h / 2, vulkui_dp(ui, 20), 0,
                       t->secondary);
        if (vulkui_clicked(ui, clear, end)) {
                text[0] = '\0';
                vulkui_focus(ui, id);
                changed = true;
        }
        return changed;
}
