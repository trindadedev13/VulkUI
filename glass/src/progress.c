/* SPDX-License-Identifier: GPL-3.0-only */
#include <math.h>

#include "lg.h"

void glass_progress(VulkUI *ui, VulkUIRect r, float value)
{
        const GlassTheme *t = glass_theme(ui);
        float h = vulkui_dp(ui, 6);

        r.y += (r.h - h) / 2;
        r.h = h;
        vulkui_draw_rect(ui, r, h / 2, t->fill);
        r.w = fmaxf(h, r.w * vulkui_clamp(value, 0, 1));
        if (value > 0)
                vulkui_draw_rect(ui, r, h / 2, t->accent);
}

#define PETALS 8

void glass_spinner(VulkUI *ui, VulkUIRect r)
{
        float size = fminf(r.w, r.h) / 2, x = r.x + r.w / 2, y = r.y + r.h / 2;
        int first = (int)(fmod(ui->frame.time, 0.8) / 0.8 * PETALS), i;

        for (i = 0; i < PETALS; ++i) {
                float a = (float)i * 6.2831853f / PETALS;
                float c = sinf(a) * size, s = -cosf(a) * size;
                float line[4] = { x + c * 0.45f, y + s * 0.45f, x + c * 0.85f,
                                  y + s * 0.85f };
                int age = (first - i + PETALS) % PETALS;

                vulkui_draw_line(
                        ui, line, 2, size * 0.22f,
                        vulkui_faded(glass_theme(ui)->gray,
                                     fmaxf(1 - (float)age * 0.14f, 0.2f)));
        }
        vulkui_animate_after(ui, 0.8f / PETALS);
}
