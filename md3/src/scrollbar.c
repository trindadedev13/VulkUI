/* SPDX-License-Identifier: GPL-3.0-only */
#include <math.h>

#include "m3.h"

#define SHORTEST 32 /* dp */
#define SPACE 2 /* dp, from its sides */
#define THIN 0.5f /* of its width, while nobody is over it */

bool vulkui_scrollbar(VulkUI *ui, VulkUIID id, VulkUIRect r, VulkUIID list)
{
        VulkUIMemory *m = vulkui_remember(ui, id);
        bool vertical = r.h >= r.w, moving = false;
        float length = vertical ? r.h : r.w, size, room, limit, offset, at;
        float strong, side, space = vulkui_dp(ui, SPACE), tx, ty;
        const VulkUIMemory *of = vulkui_remember(ui, list);
        VulkUIRect thumb = r;

        offset = vulkui_scroll_offset(ui, list, &limit);
        if (!m || !of || limit <= 0 || length <= 0)
                return false;
        size = vulkui_clamp(length * of->size / (of->size + limit),
                            fminf(vulkui_dp(ui, SHORTEST), length / 2), length);
        room = length - size;
        at = room * vulkui_clamp(offset / limit, 0, 1);
        if (vulkui_dragged(ui, id, r, &tx, &ty)) {
                float t = (vertical ? ty : tx) * length;

                /* f[0] is where it was taken; out of it, it goes there first */
                if (ui->touch.pressed)
                        m->f[0] = t >= at && t < at + size ? t - at : size / 2;
                at = vulkui_clamp(t - m->f[0], 0, room);
                vulkui_scroll_to(ui, list, limit * at / room);
                vulkui_animate(ui);
                moving = true;
        }
        strong = vulkui_spring(ui, id, PART_HOVER,
                               moving || vulkui_is_hovered(ui, id),
                               VULKUI_SPRING_FLAT_FAST);
        strong = vulkui_clamp(strong, 0, 1);
        side = ((vertical ? r.w : r.h) - 2 * space) *
               (THIN + (1 - THIN) * strong);
        if (vertical)
                thumb = (VulkUIRect){ r.x + r.w - space - side, r.y + at, side,
                                      size };
        else
                thumb = (VulkUIRect){ r.x + at, r.y + r.h - space - side, size,
                                      side };
        vulkui_draw_rect(ui, thumb, side / 2,
                         vulkui_with_alpha(vulkui_theme(ui)->on_surface_variant,
                                           0.35f + 0.35f * strong));
        return moving;
}
