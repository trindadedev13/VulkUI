/* SPDX-License-Identifier: GPL-3.0-only */
#include <math.h>

#include "lg.h"

#define MARGIN 8 /* dp: it does not touch the screen */
#define HANDLE 28
#define PAD 20

/* A finger takes it down. Returns how far, and whether it was thrown out. */
static float drag(VulkUI *ui, VulkUIID id, VulkUIRect panel, bool *out)
{
        VulkUIMemory *m = vulkui_remember(ui, id);
        float list = ui->under ? vulkui_scroll_offset(ui, ui->under, NULL) : 0;
        float delta, speed, slow = vulkui_dp(ui, 125);

        *out = false;
        if (!m)
                return 0;
        if (!vulkui_layer_is_old(ui, id))
                m->f[0] = 0;
        /* a list in it goes to its beginning first */
        if (m->f[0] <= 0 && ui->under &&
            (list > 0 || ui->touch.y < ui->press_y))
                return 0;
        if (vulkui_panned(ui, id, panel, VULKUI_VERTICAL, &delta, &speed)) {
                m->f[0] = fmaxf(0, m->f[0] + delta);
                vulkui_spring_put(ui, id, PART_DRAG, m->f[0], 0);
        } else if (m->f[0] > 0) {
                *out = ui->real.released &&
                       (speed > slow ||
                        (speed > -slow && m->f[0] > panel.h / 2));
                if (!*out)
                        m->f[0] = fmaxf(0, vulkui_spring(ui, id, PART_DRAG, 0,
                                                         VULKUI_SPRING));
        }
        return m->f[0];
}

bool glass_sheet_begin(VulkUI *ui, VulkUIID id, float height,
                       VulkUIRect *content)
{
        const GlassTheme *t = glass_theme(ui);
        const VulkUIFrame *f = &ui->frame;
        float margin = vulkui_dp(ui, MARGIN), handle = vulkui_dp(ui, HANDLE);
        float pad = vulkui_dp(ui, PAD);
        float w = fminf(f->width - 2 * margin, vulkui_dp(ui, 560));
        float covered = vulkui_spring(
                ui, id, PART_BOTTOM,
                f->inset_keyboard > f->inset_bottom ? f->inset_keyboard : 0,
                VULKUI_SPRING_FLAT);
        /* what the bar of the system covers is inside of it */
        float under = fmaxf(pad, f->inset_bottom - covered);
        float most = f->height - f->inset_top - margin * 3 - covered;
        float h = fminf(handle + height + under, most);
        VulkUIRect panel = { floorf((f->width - w) / 2),
                             f->height - covered - margin - h, w, h },
                   touched;
        VulkUILayer what = { .id = id,
                             .entrance = ENTER_FROM_BOTTOM,
                             .level = LEVEL_MODAL,
                             .modal = true,
                             .scrim = t->dark ? 0.4f : 0.16f,
                             .panel = panel };
        VulkUIMemory *m = vulkui_remember(ui, id);
        VulkUILayer *l;
        bool thrown;

        /* It was closed in the last frame, which was drawn with all that was in
         * it: that is what goes away. */
        if (m && m->i[0]) {
                m->i[0] = 0;
                if (vulkui_layer_is_old(ui, id))
                        return false;
        }
        l = vulkui_layer_begin(ui, &what);
        if (!l)
                return false;
        l->moved = drag(ui, id, panel, &thrown);
        touched = panel;
        touched.y += l->moved;
        if (glass_outside(ui, id, touched) || thrown) {
                m = vulkui_remember(ui, id);
                if (m)
                        m->i[0] = 1;
                vulkui_animate(ui);
        }
        glass_surface(ui, panel, vulkui_dp(ui, 38), GLASS_REGULAR);
        vulkui_draw_rect(ui,
                         (VulkUIRect){ panel.x + w / 2 - vulkui_dp(ui, 18),
                                       panel.y + vulkui_dp(ui, 6),
                                       vulkui_dp(ui, 36), vulkui_dp(ui, 5) },
                         vulkui_dp_exact(ui, 2.5f), t->tertiary);
        *content = (VulkUIRect){ panel.x + pad, panel.y + handle, w - 2 * pad,
                                 h - handle - under };
        return true;
}

void glass_sheet_end(VulkUI *ui)
{
        vulkui_layer_end(ui);
}
