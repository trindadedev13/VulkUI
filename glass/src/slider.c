/* SPDX-License-Identifier: GPL-3.0-only */
#include <math.h>

#include "lg.h"

bool glass_slider(VulkUI *ui, VulkUIID id, VulkUIRect r, float *value)
{
        const GlassTheme *t = glass_theme(ui);
        float w = vulkui_dp(ui, 38), h = vulkui_dp(ui, 24), old = *value;
        float x, y, press, v, radius;
        VulkUIRect way = { r.x + w / 2, r.y, r.w - w, r.h }, track, knob, big;
        bool held = vulkui_dragged(ui, id, r, &x, &y);

        if (way.w <= 0)
                return false;
        if (held)
                *value = vulkui_clamp((ui->touch.x - way.x) / way.w, 0, 1);
        v = vulkui_spring(ui, id, PART_ON, *value, VULKUI_SPRING_FLAT_FAST);
        press = glass_held(ui, id, held && !ui->touch.released);

        track = r;
        track.h = vulkui_dp(ui, 6);
        track.y += (r.h - track.h) / 2;
        radius = track.h / 2;
        vulkui_draw_rect(ui, track, radius, t->fill);
        track.w = way.x + way.w * vulkui_clamp(v, 0, 1) - r.x;
        vulkui_draw_rect(ui, track, radius, t->accent);

        knob = (VulkUIRect){ way.x + way.w * v - w / 2, r.y + (r.h - h) / 2, w,
                             h };
        big = vulkui_middle(knob, w + vulkui_dp_exact(ui, 18) * press,
                            h + vulkui_dp_exact(ui, 14) * press);
        if (press < 1) {
                VulkUIMark mark = vulkui_mark(ui);

                vulkui_draw_shadow(ui, big, big.h / 2, vulkui_dp(ui, 3));
                vulkui_draw_rect(ui, big, big.h / 2, vulkui_rgb(0xFFFFFF));
                vulkui_change(
                        ui, mark,
                        &(VulkUIChange){ .fade = vulkui_clamp(press, 0, 1) });
        }
        glass_lens(ui, big, press);
        return *value != old;
}
