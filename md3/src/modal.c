/* SPDX-License-Identifier: GPL-3.0-only */
/* Sheets and dialogs. */
#include <math.h>

#include "m3.h"

#define MODAL_RADIUS 28
#define SCRIM 0.32f
#define DIM 0.6f /* what Android does behind a dialog */
#define HANDLE 48 /* dp: the space of the handle of a sheet */

/* where the contents and the panel go */
static VulkUIRect layout(VulkUI *ui, VulkUIID id, VulkUIModal kind,
                         float margin, float pad, float max_width, float height,
                         VulkUIRect *content)
{
        const VulkUIFrame *f = &ui->frame;
        bool sheet = kind == VULKUI_SHEET;
        float wide = f->width - margin * 2;
        /* a dialog is never wider than 560 dp, nor a sheet than 640 */
        float w = fminf(wide, fminf(max_width + 2 * pad,
                                    vulkui_dp(ui, sheet ? 640 : 560)));
        float covered = vulkui_spring(ui, id, PART_BOTTOM,
                                      fmaxf(f->inset_bottom, f->inset_keyboard),
                                      VULKUI_SPRING_FLAT);
        float top = f->inset_top, bottom = f->height - covered;
        VulkUIRect panel = { floorf((f->width - w) / 2 + 0.5f), 0, w, 0 };

        content->x = panel.x + pad;
        content->w = w - 2 * pad;
        content->h = height;
        if (sheet) {
                float handle = vulkui_dp(ui, HANDLE);

                /* what does not fit is what goes behind the keyboard */
                content->y = fmaxf(bottom - height - vulkui_dp(ui, 12),
                                   top + handle);
                panel.y = content->y - handle;
                /* goes on behind the navigation bar */
                panel.h = f->height - panel.y + vulkui_dp(ui, 60);
        } else {
                content->y =
                        fmaxf(floorf(top + (bottom - top - height) / 2 + 0.5f),
                              top + pad);
                panel.y = content->y - pad;
                panel.h = height + 2 * pad;
        }
        return panel;
}

/* A finger moves the sheet down. Returns how much, and whether it was thrown
 * out. */
static float drag_sheet(VulkUI *ui, VulkUIID id, VulkUIRect panel, bool *out)
{
        float list = ui->under ? vulkui_scroll_offset(ui, ui->under, NULL) : 0;
        VulkUIMemory *m = vulkui_remember(ui, id);
        float shown = ui->frame.height - panel.y, slow = vulkui_dp(ui, 125);
        float delta = 0, speed = 0;

        *out = false;
        if (!m)
                return 0;
        if (!vulkui_layer_is_old(ui, id))
                m->f[0] = 0;
        /* a list in the sheet goes to its beginning first */
        if (m->f[0] <= 0 && ui->under &&
            (list > 0 || ui->touch.y < ui->press_y))
                return 0;
        if (vulkui_panned(ui, id, panel, VULKUI_VERTICAL, &delta, &speed)) {
                m->f[0] = fmaxf(0, m->f[0] + delta);
                vulkui_spring_put(ui, id, PART_DRAG, m->f[0], 0);
        } else if (m->f[0] > 0) {
                /* the thresholds of the bottom sheets of Compose */
                *out = ui->real.released &&
                       (speed > slow || (speed > -slow && m->f[0] > shown / 2));
                if (!*out)
                        m->f[0] = fmaxf(0, vulkui_spring(ui, id, PART_DRAG, 0,
                                                         VULKUI_SPRING));
        }
        return m->f[0];
}

bool vulkui_modal_begin(VulkUI *ui, VulkUIID id, VulkUIModal kind,
                        float max_width, float height, VulkUIRect *content)
{
        const M3Widgets *other = m3_widgets(ui);
        bool sheet = kind == VULKUI_SHEET;

        if (other)
                return other->modal_begin(ui, id, kind, max_width, height,
                                          content);
        return vulkui_panel_begin(ui, id, kind, sheet ? 0 : 24, sheet ? 16 : 24,
                                  max_width, height, content);
}

bool vulkui_panel_begin(VulkUI *ui, VulkUIID id, VulkUIModal kind, float margin,
                        float pad, float max_width, float height,
                        VulkUIRect *content)
{
        bool sheet = kind == VULKUI_SHEET, thrown = false, outside;
        VulkUIRect panel = layout(ui, id, kind, vulkui_dp(ui, margin),
                                  vulkui_dp(ui, pad), max_width, height,
                                  content);
        VulkUILayer what = {
                .id = id,
                .entrance = sheet ? ENTER_FROM_BOTTOM : ENTER_DIALOG,
                .level = LEVEL_MODAL,
                .modal = true,
                .scrim = sheet ? SCRIM : DIM,
                .panel = panel,
                .pivot_x = panel.x + panel.w / 2,
                .pivot_y = panel.y + panel.h / 2,
        };
        VulkUIRect all = { 0, 0, ui->frame.width, ui->frame.height }, touched;
        VulkUILayer *l = vulkui_layer_begin(ui, &what);
        float r = vulkui_dp(ui, MODAL_RADIUS);
        float radii[4] = { r, r, sheet ? 0 : r, sheet ? 0 : r };

        if (!l)
                return false;
        if (sheet)
                l->moved = drag_sheet(ui, id, panel, &thrown);
        vulkui_draw_corners(ui, panel, radii,
                            sheet ? vulkui_theme(ui)->surface_container_low :
                                    vulkui_theme(ui)->surface_container_high);
        if (sheet) {
                VulkUIRect handle = { panel.x + panel.w / 2 - vulkui_dp(ui, 16),
                                      panel.y + vulkui_dp(ui, 22),
                                      vulkui_dp(ui, 32), vulkui_dp(ui, 4) };

                vulkui_draw_rect(ui, handle, handle.h / 2,
                                 vulkui_theme(ui)->on_surface_variant);
        }
        touched = panel;
        touched.y += l->moved;
        outside = vulkui_clicked(ui, id, all) && !vulkui_touches(ui, touched);
        if (outside || thrown ||
            (vulkui_layer_is_old(ui, id) && !ui->muted &&
             vulkui_back_pressed(ui))) {
                vulkui_modal_end(ui);
                return false;
        }
        /* the panel takes its own touches */
        vulkui_clicked(ui, vulkui_sub_id(id, 0), panel);
        return true;
}

void vulkui_modal_end(VulkUI *ui)
{
        vulkui_layer_end(ui);
}
