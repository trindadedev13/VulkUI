/* SPDX-License-Identifier: GPL-3.0-only */
/* The search that opens over the page, with what was found. */
#include <math.h>

#include "adaptive.h"

static bool glass_begin(VulkUI *ui, VulkUIID id, VulkUIRect r, char *text,
                        size_t size, bool *open, const char *placeholder,
                        VulkUIRect *results)
{
        const GlassTheme *t = glass_theme(ui);
        const VulkUIFrame *f = &ui->frame;
        VulkUIID field = vulkui_sub_id(id, 1), layer = vulkui_sub_id(id, 2);
        VulkUIRect all = { 0, 0, f->width, f->height }, in, close;
        float side = vulkui_dp(ui, 16), icon = vulkui_dp(ui, 22);
        float h = vulkui_dp(ui, 48), gap = vulkui_dp(ui, 10), room, bottom;
        VulkUILayer what = { .id = layer,
                             .entrance = ENTER_FADING,
                             .level = LEVEL_MODAL,
                             .modal = true,
                             .panel = all };
        bool shows = text[0] != '\0';

        /* what stays on the page: it is not where one types */
        if (vulkui_clicked(ui, id, r) && !*open) {
                *open = true;
                vulkui_focus(ui, field);
        }
        vulkui_draw_rect(ui, r, r.h / 2, t->fill);
        glass_glow(ui, id, r, r.h / 2);
        vulkui_icon_at(ui, VULKUI_ICON_SEARCH, r.x + side + icon / 2,
                       r.y + r.h / 2, icon, 0, t->label);
        in = r;
        in.x += side + icon + vulkui_dp(ui, 8);
        in.w -= 2 * side + icon + vulkui_dp(ui, 8);
        vulkui_label(ui, VULKUI_GLASS_BODY, in, VULKUI_LEFT,
                     shows ? t->label : t->secondary,
                     shows       ? text :
                     placeholder ? placeholder :
                                   "",
                     false);
        if (!*open || !vulkui_layer_begin(ui, &what))
                return false;

        vulkui_clicked(ui, vulkui_sub_id(id, 3), all);
        vulkui_draw_rect(ui, all, 0, t->background);
        /* as wide as a page */
        room = fmaxf(side, floorf((f->width - vulkui_dp(ui, 568)) / 2));
        in = (VulkUIRect){ room, f->inset_top + vulkui_dp(ui, 8),
                           f->width - 2 * room - h - gap, h };
        close = (VulkUIRect){ in.x + in.w + gap, in.y, h, h };
        glass_field(ui, field, in, text, size,
                    &(GlassField){ .placeholder = placeholder,
                                   .icon = VULKUI_ICON_SEARCH });
        if (glass_button(ui, vulkui_sub_id(id, 4), close, VULKUI_ICON_CLOSE,
                         NULL, GLASS_REGULAR) ||
            (vulkui_layer_is_old(ui, layer) && !ui->muted &&
             vulkui_back_pressed(ui))) {
                *open = false;
                vulkui_focus(ui, 0);
        }
        bottom = fmaxf(f->inset_bottom, f->inset_keyboard);
        results->x = room;
        results->w = f->width - 2 * room;
        results->y = in.y + h + vulkui_dp(ui, 12);
        results->h = fmaxf(f->height - bottom - results->y, 0);
        vulkui_push_clip(ui, *results);
        return true;
}

bool vulkui_search_begin(VulkUI *ui, VulkUIID id, VulkUIRect r, char *text,
                         size_t size, bool *open, const char *placeholder,
                         VulkUIRect *results)
{
        if (vulkui_is_glass(ui))
                return glass_begin(ui, id, r, text, size, open, placeholder,
                                   results);
        if (!m3_search_begin(ui, id, r, text, size, open,
                             &(M3Search){ .placeholder = placeholder,
                                          .icon = VULKUI_ICON_SEARCH },
                             results))
                return false;
        results->x += vulkui_dp(ui, 16);
        results->w -= vulkui_dp(ui, 32);
        return true;
}

void vulkui_search_end(VulkUI *ui)
{
        if (!vulkui_is_glass(ui)) {
                m3_search_end(ui);
                return;
        }
        vulkui_pop_clip(ui);
        vulkui_layer_end(ui);
}
