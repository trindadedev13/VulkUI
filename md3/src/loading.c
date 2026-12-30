/* SPDX-License-Identifier: GPL-3.0-only */
/* LoadingIndicator.kt */
#include <math.h>

#include "m3.h"

#define TURN (2 * VULKUI_PI)
#define EACH 0.65f /* seconds for each shape */

static const VulkUIShape shapes[] = {
        VULKUI_SOFT_BURST, VULKUI_COOKIE_9, VULKUI_PENTAGON, VULKUI_PILL,
        VULKUI_SUNNY,      VULKUI_COOKIE_4, VULKUI_OVAL,
};
#define SHAPES (int)(sizeof shapes / sizeof *shapes)

/* a spring from 0 to 1, some time after it started */
static float morph_at(float seconds)
{
        const float damping = 0.6f, w = sqrtf(200);
        float wd = w * sqrtf(1 - damping * damping);

        return 1 - expf(-damping * w * seconds) *
                           (cosf(wd * seconds) +
                            damping * w / wd * sinf(wd * seconds));
}

void m3_loading(VulkUI *ui, VulkUIID id, VulkUIRect r, float value,
                bool contained)
{
        const VulkUITheme *t = vulkui_theme(ui);
        VulkUIColor color = contained ? t->on_primary_container : t->primary;
        VulkUIShape from = VULKUI_CIRCLE, to = VULKUI_SOFT_BURST;
        float size, k, angle, fit = 1;
        int i;

        r = m3_natural(r, vulkui_dp(ui, 48), vulkui_dp(ui, 48));
        size = fminf(r.w, r.h);
        r = vulkui_middle(r, size, size);
        if (contained)
                vulkui_draw_rect(ui, r, size / 2, t->primary_container);
        if (value >= 0) {
                k = vulkui_clamp(value, 0, 1);
                angle = -k * VULKUI_PI;
                fit = fminf(vulkui_shape_fit(ui, from),
                            vulkui_shape_fit(ui, to));
        } else {
                /* each one also turns it 90 degrees */
                float at = m3_phase(ui, id, 0, EACH * 4 * SHAPES) * 4 * SHAPES;

                i = (int)at;
                k = morph_at((at - (float)i) * EACH);
                from = shapes[i % SHAPES];
                to = shapes[(i + 1) % SHAPES];
                angle = TURN * m3_phase(ui, id, 1, 4.666f) +
                        TURN / 4 * ((float)i + k);
                for (i = 0; i < SHAPES; ++i)
                        fit = fminf(fit, vulkui_shape_fit(ui, shapes[i]));
        }
        size *= fit * 38 / 48;
        vulkui_draw_shape(ui, vulkui_middle(r, size, size), from, to, k, angle,
                          color);
}
