/* SPDX-License-Identifier: GPL-3.0-only */
#include <math.h>

#include "lg.h"

bool glass_switch(VulkUI *ui, VulkUIID id, VulkUIRect r, bool *on)
{
        const GlassTheme *t = glass_theme(ui);
        VulkUIID drag = vulkui_sub_id(id, 1);
        VulkUIMemory *m = vulkui_remember(ui, id);
        float pad = vulkui_dp(ui, 2), way, at, press, delta, speed;
        bool old = *on, held;
        VulkUIRect track, knob, big;

        track = vulkui_middle(r, vulkui_dp(ui, 63), vulkui_dp(ui, 28));
        knob = vulkui_inset(track, pad);
        knob.w = vulkui_dp(ui, 39);
        way = track.w - 2 * pad - knob.w;

        /* a tap changes it, and a finger can also take it to the other side */
        if (m &&
            vulkui_panned(ui, drag, r, VULKUI_HORIZONTAL, &delta, &speed)) {
                if (!m->i[0])
                        m->f[0] = *on;
                m->i[0] = 1;
                m->f[0] = vulkui_clamp(m->f[0] + delta / way, 0, 1);
                vulkui_spring_put(ui, id, PART_ON, m->f[0], 0);
        } else if (m && m->i[0]) {
                m->i[0] = 0;
                *on = m->f[0] > 0.5f;
        }
        if (vulkui_clicked(ui, id, r))
                *on = !*on;
        held = vulkui_is_held(ui, id) || (m && m->i[0]);
        at = m && m->i[0] ?
                     m->f[0] :
                     vulkui_spring(ui, id, PART_ON, *on ? 1 : 0, VULKUI_SPRING);
        press = glass_held(ui, id, held);

        vulkui_draw_rect(
                ui, track, track.h / 2,
                vulkui_blend(t->fill, t->green,
                             vulkui_spring(
                                     ui, id, PART_COLOR,
                                     (m && m->i[0] ? m->f[0] > 0.5f : *on) ? 1 :
                                                                             0,
                                     VULKUI_SPRING_FLAT_SLOW)));
        knob.x += way * at;
        big = vulkui_middle(knob, knob.w + vulkui_dp_exact(ui, 18) * press,
                            knob.h + vulkui_dp_exact(ui, 14) * press);
        vulkui_draw_rect(ui, big, big.h / 2,
                         vulkui_with_alpha(vulkui_rgb(0xFFFFFF),
                                           vulkui_clamp(1 - press, 0, 1)));
        glass_lens(ui, big, press);
        return *on != old;
}
