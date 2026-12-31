/* SPDX-License-Identifier: GPL-3.0-only */
#include <math.h>

#include "lg.h"

bool glass_segments(VulkUI *ui, VulkUIID id, VulkUIRect r,
                    const char *const *labels, int n, int *selected)
{
        const GlassTheme *t = glass_theme(ui);
        float pad = vulkui_dp(ui, 2), x, y, at, press, one;
        VulkUIRect in = vulkui_inset(r, pad), pill;
        bool held = vulkui_dragged(ui, id, r, &x, &y), changed = false,
             tapped = false;
        int i;

        if (n <= 0)
                return false;
        one = in.w / (float)n;
        at = (float)*selected;
        if (held) {
                /* the pill goes with the finger, and stops where it is lifted */
                at = vulkui_clamp(x * (float)n - 0.5f, 0, (float)n - 1);
                if (ui->touch.released) {
                        i = (int)(at + 0.5f);
                        changed = i != *selected;
                        *selected = i;
                        at = (float)i;
                        held = false;
                        tapped = true;
                }
        }
        at = vulkui_spring(ui, id, PART_ON, at, VULKUI_SPRING);
        press = glass_moved(ui, id, held, tapped,
                            held ? 0 : at - (float)*selected);

        vulkui_draw_rect(ui, r, r.h / 2, t->fill);
        pill = (VulkUIRect){ in.x + at * one, in.y, one, in.h };
        vulkui_draw_rect(ui, pill, pill.h / 2,
                         vulkui_faded(glass_mode_color(ui, 0xFFFFFF, 0x636366),
                                      vulkui_clamp(1 - press, 0, 1)));
        for (i = 0; i < n; ++i)
                vulkui_label(ui, VULKUI_GLASS_SUBHEADLINE,
                             vulkui_split(in, i, n, 0), VULKUI_CENTER, t->label,
                             labels[i], fabsf(at - (float)i) < 0.5f);
        glass_lens(ui,
                   vulkui_middle(pill, pill.w + vulkui_dp_exact(ui, 12) * press,
                                 pill.h + vulkui_dp_exact(ui, 14) * press),
                   press);
        return changed;
}
