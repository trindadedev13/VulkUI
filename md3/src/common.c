/* SPDX-License-Identifier: GPL-3.0-only */
#include <math.h>
#include <string.h>

#include "m3.h"

void m3_surface(VulkUI *ui, VulkUIID id, VulkUIRect r, const float radii[4],
                const M3Surface *s)
{
        if (s->elevation > 0 && s->container >> 24 == 255)
                vulkui_draw_corner_shadow(ui, r, radii,
                                          vulkui_dp_exact(ui, s->elevation));
        vulkui_draw_corners(ui, r, radii, s->container);
        if (!s->disabled)
                vulkui_draw_state_corners(ui, id, r, radii, s->content);
        if (s->border > 0)
                vulkui_draw_border(ui, r, radii, s->border, s->outline);
}

void m3_round_surface(VulkUI *ui, VulkUIID id, VulkUIRect r, float radius,
                      const M3Surface *s)
{
        float radii[4] = { radius, radius, radius, radius };

        m3_surface(ui, id, r, radii, s);
}

float m3_size(VulkUI *ui, VulkUIID id, int part, float target,
              VulkUISpring spring)
{
        return fmaxf(0, vulkui_spring(ui, id, part, target, spring));
}

float m3_fraction(VulkUI *ui, VulkUIID id, int part, bool on,
                  VulkUISpring spring)
{
        return vulkui_clamp(vulkui_spring(ui, id, part, on ? 1 : 0, spring), 0,
                            1);
}

float m3_elevation(VulkUI *ui, VulkUIID id, float normal, float hovered)
{
        return vulkui_tween(ui, id, PART_COLOR,
                            vulkui_is_hovered(ui, id) ? hovered : normal, 0.12f,
                            VULKUI_FAST_OUT_SLOW_IN);
}

float m3_label_width(const VulkUI *ui, const M3Label *l)
{
        float w = l->icon ? vulkui_dp(ui, l->icon_size) : 0;

        if (l->text)
                w += vulkui_text_width(ui, l->font, l->text);
        return l->text && l->icon ? w + vulkui_dp(ui, l->gap) : w;
}

void m3_label(VulkUI *ui, VulkUIRect r, const M3Label *l, VulkUIColor icon,
              VulkUIColor text)
{
        float w = fminf(m3_label_width(ui, l), r.w), x = r.x + (r.w - w) / 2;
        float size = vulkui_dp(ui, l->icon_size);
        VulkUIRect rest = { x, r.y, w, r.h };

        if (l->icon) {
                vulkui_icon_at(ui, l->icon, x + size / 2, r.y + r.h / 2, size,
                               0, icon);
                rest.x += size + vulkui_dp(ui, l->gap);
                rest.w -= size + vulkui_dp(ui, l->gap);
        }
        if (l->text)
                vulkui_label(ui, l->font, rest, VULKUI_LEFT, text, l->text,
                             false);
}

VulkUIRect m3_natural(VulkUIRect r, float width, float height)
{
        r.x = floorf(r.x + 0.5f);
        r.y = floorf(r.y + 0.5f);
        r.w = floorf((r.w > 0 ? r.w : width) + 0.5f);
        r.h = floorf((r.h > 0 ? r.h : height) + 0.5f);
        return r;
}

VulkUIRect m3_touch_area(const VulkUI *ui, VulkUIRect r)
{
        float least = vulkui_dp(ui, 48);

        return vulkui_middle(r, fmaxf(r.w, least), fmaxf(r.h, least));
}

VulkUIID m3_item(VulkUIID id, int i)
{
        return vulkui_sub_id(id, 1000 + (uint32_t)i);
}

float m3_phase(VulkUI *ui, VulkUIID id, int k, float seconds)
{
        VulkUIMemory *m = vulkui_remember(ui, id);
        float t;

        if (!m)
                return 0;
        t = m->f[k];
        if (!ui->still) {
                m->f[k] = fmodf(t + ui->dt / seconds, 1);
                vulkui_animate(ui);
        }
        return t;
}

void m3_bubble(VulkUI *ui, VulkUIID id, float x, float y, VulkUIFont font,
               float radius, float height, const char *text)
{
        const VulkUITheme *t = vulkui_theme(ui);
        float edge = vulkui_dp(ui, 8);
        VulkUILayer what = { .id = id,
                             .entrance = ENTER_GROWING,
                             .level = LEVEL_TOOLTIP,
                             .pivot_x = x,
                             .pivot_y = y };

        height = vulkui_dp(ui, height);
        what.panel.w = fmaxf(vulkui_text_width(ui, font, text) + 2 * edge,
                             radius > 0 ? 0 : height);
        what.panel.h = height;
        what.panel.x = vulkui_clamp(
                x - what.panel.w / 2, edge,
                fmaxf(edge, ui->frame.width - edge - what.panel.w));
        what.panel.y = y - height;
        if (!vulkui_layer_begin(ui, &what))
                return;
        vulkui_draw_rect(ui, what.panel,
                         radius > 0 ? vulkui_dp(ui, radius) : height / 2,
                         t->inverse_surface);
        vulkui_label(ui, font, what.panel, VULKUI_CENTER, t->inverse_on_surface,
                     text, false);
        vulkui_layer_end(ui);
}

VulkUIRect m3_next_to(const VulkUI *ui, VulkUIRect anchor, float width,
                      float height, float space)
{
        float edge = vulkui_dp(ui, 8);
        VulkUIRect r = { anchor.x + (anchor.w - width) / 2,
                         anchor.y - space - height, width, height };

        r.x = vulkui_clamp(r.x, edge,
                           fmaxf(edge, ui->frame.width - edge - width));
        if (r.y < ui->frame.inset_top)
                r.y = anchor.y + anchor.h + space;
        return r;
}

float m3_text_button_width(const VulkUI *ui, const char *label)
{
        return fmaxf(vulkui_dp(ui, 58),
                     vulkui_text_width(ui, VULKUI_LABEL_LARGE, label) +
                             2 * vulkui_dp(ui, 12));
}

bool m3_text_button(VulkUI *ui, VulkUIID id, float *x, float y,
                    const char *label, VulkUIColor color)
{
        M3Button o = { .style = M3_TEXT, .content = color };
        VulkUIRect r = { 0, 0, m3_text_button_width(ui, label),
                         m3_button_height(ui, M3_SMALL) };

        r.x = *x - r.w;
        r.y = y - r.h / 2;
        *x = r.x;
        return m3_button(ui, id, r, label, &o);
}
