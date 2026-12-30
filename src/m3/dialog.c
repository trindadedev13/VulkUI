/* SPDX-License-Identifier: GPL-3.0-only */
/* AlertDialog.kt */
#include <math.h>

#include "m3.h"

/* Android's dialogs are never wider than this, whatever the screen is */
static float widest(const VulkUI *ui)
{
        const VulkUIFrame *f = &ui->frame;
        bool phone = fminf(f->width, f->height) < vulkui_dp(ui, 600);

        return fminf(vulkui_dp(ui, phone ? 320 : 560), f->width) -
               vulkui_dp(ui, 48);
}

M3Answer m3_alert(VulkUI *ui, VulkUIID id, const M3Alert *o)
{
        const VulkUITheme *t = vulkui_theme(ui);
        float space = vulkui_dp(ui, 16), icon = vulkui_dp(ui, 24);
        float button = vulkui_dp(ui, 48), width = 0, confirm = 0, dismiss = 0;
        float gap = vulkui_dp(ui, 8), title = 0, text = 0, height, x, y;
        VulkUIAlign align = o->icon ? VULKUI_CENTER : VULKUI_LEFT;
        M3Answer answer = M3_WAITING;
        VulkUIRect r, line;
        bool stacked;

        /* as wide as what is in it */
        if (o->title)
                width = vulkui_text_width(ui, VULKUI_HEADLINE_SMALL, o->title);
        if (o->text)
                width = fmaxf(width, vulkui_text_width(ui, VULKUI_BODY_MEDIUM,
                                                       o->text));
        if (o->confirm)
                confirm = m3_text_button_width(ui, o->confirm);
        if (o->dismiss)
                dismiss = m3_text_button_width(ui, o->dismiss);
        if (o->confirm && o->dismiss)
                dismiss += gap;
        width = vulkui_clamp(fmaxf(width, confirm + dismiss),
                             vulkui_dp(ui, 280 - 48), widest(ui));
        /* the buttons go one over the other when they don't fit */
        stacked = o->confirm && o->dismiss && confirm + dismiss > width;
        if (o->title)
                title = vulkui_lines_height(ui, VULKUI_HEADLINE_SMALL, width,
                                            o->title, false, 0);
        if (o->text)
                text = vulkui_lines_height(ui, VULKUI_BODY_MEDIUM, width,
                                           o->text, false, 0);
        height = (o->icon ? icon + space : 0) +
                 (title > 0 ? title + space : 0) +
                 (text > 0 ? text + vulkui_dp(ui, 24) : 0) +
                 (stacked ? 2 * button : button);
        if (!vulkui_panel_begin(ui, id, VULKUI_DIALOG, 0, 24, width, height,
                                &r))
                return M3_DISMISSED;

        line = r;
        if (o->icon) {
                vulkui_icon_at(ui, o->icon, r.x + r.w / 2, line.y + icon / 2,
                               icon, 0, t->secondary);
                line.y += icon + space;
        }
        line.h = title;
        if (o->title) {
                vulkui_lines(ui, VULKUI_HEADLINE_SMALL, line, align,
                             t->on_surface, o->title, false, 0);
                line.y += title + space;
        }
        line.h = text;
        if (o->text)
                vulkui_lines(ui, VULKUI_BODY_MEDIUM, line, VULKUI_LEFT,
                             t->on_surface_variant, o->text, false, 0);
        x = r.x + r.w;
        y = r.y + height - button / 2;
        if (o->confirm &&
            m3_text_button(ui, vulkui_sub_id(id, 1), &x,
                           stacked ? y - button : y, o->confirm, t->primary))
                answer = M3_CONFIRMED;
        if (stacked)
                x = r.x + r.w;
        else if (o->confirm)
                x -= gap;
        if (o->dismiss && m3_text_button(ui, vulkui_sub_id(id, 2), &x, y,
                                         o->dismiss, t->primary))
                answer = M3_DISMISSED;
        vulkui_modal_end(ui);
        return answer;
}
