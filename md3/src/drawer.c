/* SPDX-License-Identifier: GPL-3.0-only */
/* NavigationDrawer.kt */
#include <math.h>

#include "m3.h"

#define SCRIM 0.32f

/* a finger takes it back to the left; returns how much */
static float drag(VulkUI *ui, VulkUIID id, VulkUIRect panel, bool *out)
{
        VulkUIMemory *m = vulkui_remember(ui, id);
        float delta, speed, fast = vulkui_dp(ui, 400);

        *out = false;
        if (!m)
                return 0;
        if (!vulkui_layer_is_old(ui, id))
                m->f[0] = 0;
        panel.w = ui->frame.width; /* anywhere */
        if (vulkui_panned(ui, id, panel, VULKUI_HORIZONTAL, &delta, &speed)) {
                m->f[0] = fminf(0, m->f[0] + delta);
                vulkui_spring_put(ui, id, PART_DRAG, m->f[0], 0);
        } else if (m->f[0] < 0) {
                *out = ui->real.released &&
                       (speed < -fast ||
                        (speed < fast && m->f[0] < -panel.w / 2));
                if (!*out)
                        m->f[0] = fminf(0, vulkui_spring(ui, id, PART_DRAG, 0,
                                                         VULKUI_SPRING));
        }
        return m->f[0];
}

bool m3_drawer_begin(VulkUI *ui, VulkUIID id, bool *open, VulkUIColumn *content)
{
        VulkUIRect all = { 0, 0, ui->frame.width, ui->frame.height }, touched;
        float r = vulkui_dp(ui, 16), radii[4] = { 0, r, r, 0 };
        VulkUILayer what = { .id = id,
                             .entrance = ENTER_FROM_LEFT,
                             .level = LEVEL_MODAL,
                             .modal = true,
                             .scrim = SCRIM };
        const M3Widgets *other = m3_widgets(ui);
        bool thrown;
        VulkUILayer *l;

        if (!*open)
                return false;
        what.panel.w =
                fminf(vulkui_dp(ui, 360), ui->frame.width - vulkui_dp(ui, 56));
        what.panel.h = ui->frame.height;
        l = vulkui_layer_begin(ui, &what);
        if (!l)
                return false;
        l->moved = drag(ui, id, what.panel, &thrown);
        touched = what.panel;
        touched.x += l->moved;
        if ((vulkui_clicked(ui, id, all) && !vulkui_touches(ui, touched)) ||
            thrown ||
            (vulkui_layer_is_old(ui, id) && !ui->muted &&
             vulkui_back_pressed(ui)))
                *open = false;
        vulkui_clicked(ui, vulkui_sub_id(id, 0), what.panel);
        if (other)
                other->drawer_panel(ui, what.panel);
        /* goes on to the left: the spring may take it a bit too far */
        what.panel.x -= what.panel.w;
        what.panel.w *= 2;
        if (!other)
                vulkui_draw_corners(ui, what.panel, radii,
                                    vulkui_theme(ui)->surface_container_low);
        content->x = vulkui_dp(ui, 12);
        content->y = ui->frame.inset_top + vulkui_dp(ui, 12);
        content->w = what.panel.w / 2 - vulkui_dp(ui, 24);
        content->gap = 0;
        return true;
}

void m3_drawer_end(VulkUI *ui)
{
        vulkui_layer_end(ui);
}

void m3_drawer_title(VulkUI *ui, VulkUIRect r, const char *text)
{
        r.x += vulkui_dp(ui, 16);
        r.w -= vulkui_dp(ui, 32);
        vulkui_label(ui, VULKUI_TITLE_SMALL, r, VULKUI_LEFT,
                     vulkui_theme(ui)->on_surface_variant, text, false);
}

bool m3_drawer_item(VulkUI *ui, VulkUIID id, VulkUIRect r, const M3Item *item)
{
        const VulkUITheme *t = vulkui_theme(ui);
        float icon = vulkui_dp(ui, 24);
        VulkUIColor color;
        VulkUIRect at;
        bool clicked;

        r = m3_natural(r, 0, vulkui_dp(ui, 56));
        clicked = vulkui_clicked(ui, id, r) && !item->disabled;
        color = item->on ? t->on_secondary_container : t->on_surface_variant;
        if (item->on)
                vulkui_draw_rect(ui, r, r.h / 2, t->secondary_container);
        if (item->disabled)
                color = vulkui_faded(t->on_surface, M3_DISABLED);
        else
                vulkui_draw_state(ui, id, r, r.h / 2, color);
        at = r;
        at.x += vulkui_dp(ui, 16);
        at.w -= vulkui_dp(ui, 40);
        if (item->icon) {
                vulkui_icon_at(ui,
                               item->on ? item->icon | VULKUI_ICON_FILLED :
                                          item->icon,
                               at.x + icon / 2, r.y + r.h / 2, icon, 0, color);
                at.x += icon + vulkui_dp(ui, 12);
                at.w -= icon + vulkui_dp(ui, 12);
        }
        if (item->badge || item->trailing) {
                const char *text = item->badge ? item->badge : item->trailing;

                vulkui_label(ui, VULKUI_LABEL_LARGE, at, VULKUI_RIGHT, color,
                             text, false);
                at.w -= vulkui_text_width(ui, VULKUI_LABEL_LARGE, text) +
                        vulkui_dp(ui, 12);
        }
        vulkui_label(ui, VULKUI_LABEL_LARGE, at, VULKUI_LEFT, color,
                     item->label, false);
        return clicked;
}
