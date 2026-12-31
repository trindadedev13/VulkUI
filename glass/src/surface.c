/* SPDX-License-Identifier: GPL-3.0-only */
/* The material, and how it moves under a finger. */
#include <math.h>

#include "lg.h"

static float shortest(VulkUIRect r)
{
        return fminf(r.w, r.h);
}

/* The numbers are for something as high as a button; a panel is thicker: it
 * blurs more, and shows less of what is behind. */
static VulkUIGlass material(VulkUI *ui, VulkUIRect r, GlassKind kind,
                            VulkUIColor color)
{
        bool dark = glass_theme(ui)->dark;
        float thick =
                vulkui_clamp((shortest(r) / ui->density - 72) / 160, 0, 1);
        float bevel = fminf(shortest(r) / 2, vulkui_dp_exact(ui, 18));
        VulkUIGlass g = {
                /* in the dark it is lighter than what is behind */
                .tint = vulkui_with_alpha(
                        vulkui_blend(vulkui_rgb(dark ? 0x4D4D4F : 0xFBFBFD),
                                     vulkui_rgb(dark ? 0x3A3A3C : 0xFBFBFD),
                                     thick),
                        vulkui_lerp(dark ? 0.63f : 0.6f, 0.76f, thick)),
                .blur = vulkui_dp_exact(ui, vulkui_lerp(6, 14, thick)),
                .bevel = bevel,
                .refraction = vulkui_dp_exact(ui, vulkui_lerp(22, 30, thick)),
                .dispersion = 0.01f,
                .saturation = 1.5f,
                .shine = dark ? 0.42f : 0.85f,
                .dim = dark ? 0.55f : 0,
                .shadow = vulkui_dp_exact(ui, vulkui_lerp(16, 36, thick)),
                .shadow_alpha = 0.12f
        };

        if (kind == GLASS_CLEAR) {
                g.tint = vulkui_with_alpha(vulkui_rgb(dark ? 0 : 0xFFFFFF),
                                           0.1f);
                g.blur = vulkui_dp_exact(ui, 0.6f);
                g.refraction = vulkui_dp_exact(ui, 34);
                g.dispersion = 0.14f;
                g.saturation = 1.15f;
                g.shine = 0.7f;
                g.dim = 0;
        } else if (kind == GLASS_PROMINENT) {
                g.tint = vulkui_with_alpha(color, 0.86f);
                g.shine = 0.45f;
                g.dim = 0;
        }
        return g;
}

void glass_piece(VulkUI *ui, VulkUIRect r, float radius, GlassKind kind,
                 VulkUIColor color)
{
        VulkUIGlass g = material(ui, r, kind, color);

        vulkui_draw_glass(ui, r, radius, &g);
}

void glass_surface(VulkUI *ui, VulkUIRect r, float radius, GlassKind kind)
{
        glass_piece(ui, r, radius, kind, glass_theme(ui)->accent);
}

void glass_drops(VulkUI *ui, VulkUIRect r, float radius, VulkUIRect other,
                 float other_radius, GlassKind kind)
{
        VulkUIGlass g = material(ui, r, kind, glass_theme(ui)->accent);

        g.other = other;
        g.other_radius = other_radius;
        g.melt = fminf(shortest(r), shortest(other)) * 0.7f;
        vulkui_draw_glass(ui, r, radius, &g);
}

void glass_lens(VulkUI *ui, VulkUIRect r, float amount)
{
        VulkUIGlass g;
        VulkUIMark mark;

        amount = vulkui_clamp(amount, 0, 1);
        if (amount <= 0.01f)
                return;
        g = material(ui, r, GLASS_CLEAR, 0);
        g.tint = vulkui_with_alpha(g.tint, 0.04f);
        g.blur = 0;
        g.bevel = shortest(r) * 0.34f;
        g.refraction = shortest(r) * 0.26f;
        g.dispersion = 0.1f;
        g.shadow = vulkui_dp_exact(ui, 10);
        g.shadow_alpha = 0.18f;
        mark = vulkui_mark(ui);
        vulkui_draw_glass(ui, r, shortest(r) / 2, &g);
        vulkui_change(ui, mark, &(VulkUIChange){ .fade = 1 - amount });
}

void glass_edge(VulkUI *ui, VulkUIRect r, bool at_top)
{
        VulkUIColor c = vulkui_with_alpha(glass_theme(ui)->background, 0.96f);
        /* most of the way it is strong, and then it goes away */
        float middle = r.y + r.h * (at_top ? 0.6f : 0.4f);
        float ys[4] = { r.y, middle, middle, r.y + r.h };
        float covers[2][4] = { { 0, 0.9f, 0.9f, 1 }, { 1, 0.9f, 0.9f, 0 } };
        VulkUIVertex *v;
        uint32_t *in, base, k, i;

        if (r.w <= 0 || r.h <= 0 || !vulkui_mesh(ui, 8, 12, &v, &in, &base))
                return;
        for (i = 0; i < 4; ++i) {
                vulkui_mesh_vertex(v++, r.x, ys[i], covers[at_top][i], c);
                vulkui_mesh_vertex(v++, r.x + r.w, ys[i], covers[at_top][i], c);
        }
        for (k = 0; k < 2; ++k) {
                static const uint32_t corners[6] = { 0, 1, 2, 2, 1, 3 };

                for (i = 0; i < 6; ++i)
                        *in++ = base + k * 4 + corners[i];
        }
}

/* ---- under a finger ---- */

float glass_held(VulkUI *ui, VulkUIID id, bool held)
{
        return vulkui_spring(ui, id, PART_PRESS, held ? 1 : 0, VULKUI_SPRING);
}

float glass_moved(VulkUI *ui, VulkUIID id, bool held, bool tapped, float left)
{
        VulkUIMemory *m = vulkui_remember(ui, vulkui_sub_id(id, 2));
        float press;

        if (!m)
                return glass_held(ui, id, held);
        if (tapped)
                m->i[0] = 1;
        press = glass_held(ui, id, held || m->i[0]);
        if (m->i[0] && press > 0.95f && fabsf(left) < 0.05f)
                m->i[0] = 0;
        if (m->i[0])
                vulkui_animate(ui);
        return press;
}

void glass_give(VulkUI *ui, VulkUIID id, VulkUIMark mark, VulkUIRect r)
{
        bool held = vulkui_is_held(ui, id);
        float grow = vulkui_dp_exact(ui, 7), reach = vulkui_dp_exact(ui, 10);
        float press = vulkui_spring(ui, id, PART_PRESS, held ? 1 : 0,
                                    VULKUI_SPRING_FAST);
        float dx = held ? ui->touch.x - ui->press_x : 0;
        float dy = held ? ui->touch.y - ui->press_y : 0;
        float far = sqrtf(dx * dx + dy * dy), along, across, big;

        /* the farther the finger goes, the less it follows */
        if (far > 0) {
                float k = reach * (1 - expf(-far / (reach * 6))) / far;

                dx *= k;
                dy *= k;
        }
        dx = vulkui_spring(ui, id, PART_X, dx, VULKUI_SPRING_FAST);
        dy = vulkui_spring(ui, id, PART_Y, dy, VULKUI_SPRING_FAST);
        if (press == 0 && dx == 0 && dy == 0)
                return;
        big = 1 + press * grow / fmaxf(fmaxf(r.w, r.h), 1);
        along = fabsf(dx) / fmaxf(r.w, 1);
        across = fabsf(dy) / fmaxf(r.h, 1);
        vulkui_change(ui, mark,
                      &(VulkUIChange){ .x = r.x + r.w / 2,
                                       .y = r.y + r.h / 2,
                                       .sx = big + along - across / 2,
                                       .sy = big + across - along / 2,
                                       .dx = dx,
                                       .dy = dy });
}

void glass_glow(VulkUI *ui, VulkUIID id, VulkUIRect r, float radius)
{
        float a = vulkui_spring(ui, id, PART_HOVER,
                                vulkui_is_held(ui, id)    ? 1 :
                                vulkui_is_hovered(ui, id) ? 0.4f :
                                                            0,
                                VULKUI_SPRING_FLAT);
        float radii[4] = { radius, radius, radius, radius };
        VulkUIMemory *m;

        if (a <= 0.005f)
                return;
        m = vulkui_remember(ui, vulkui_sub_id(id, 0x61));
        if (!m)
                return;
        /* it stays where the finger was */
        if (vulkui_is_held(ui, id) || vulkui_is_hovered(ui, id)) {
                m->f[0] = ui->touch.x;
                m->f[1] = ui->touch.y;
        }
        vulkui_draw_ripple(
                ui, r, radii, m->f[0], m->f[1], fmaxf(r.h, vulkui_dp(ui, 56)),
                0,
                vulkui_with_alpha(vulkui_rgb(0xFFFFFF),
                                  (glass_theme(ui)->dark ? 0.14f : 0.4f) * a));
}

bool glass_outside(VulkUI *ui, VulkUIID id, VulkUIRect panel)
{
        VulkUIRect all = { 0, 0, ui->frame.width, ui->frame.height };
        bool out = vulkui_clicked(ui, id, all) && !vulkui_touches(ui, panel);

        vulkui_clicked(ui, vulkui_sub_id(id, 0), panel);
        return out || (vulkui_layer_is_old(ui, id) && !ui->muted &&
                       vulkui_back_pressed(ui));
}
