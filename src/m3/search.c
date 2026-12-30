/* SPDX-License-Identifier: GPL-3.0-only */
/* SearchBar.kt */
#include <math.h>

#include "m3.h"

/* The pill with the icons and the text. Only the open one can be typed in. */
static bool draw_field(VulkUI *ui, VulkUIID id, VulkUIRect r, char *text,
                       size_t size, const M3Search *o, bool open)
{
        const VulkUITheme *t = vulkui_theme(ui);
        VulkUIIcon icon = o->icon ? o->icon : VULKUI_ICON_SEARCH;
        float side = vulkui_dp(ui, 48), space = vulkui_dp(ui, 4);
        VulkUIID button = vulkui_sub_id(id, 1), end = vulkui_sub_id(id, 2);
        VulkUIRect at = { r.x + space, r.y, side, r.h }, in = r;
        M3IconButton look = { .content = t->on_surface };
        VulkUIEditor editor = { .font = VULKUI_BODY_LARGE,
                                .color = t->on_surface,
                                .cursor = t->primary };
        bool clicked = false;

        if (open)
                clicked = m3_icon_button(ui, button,
                                         vulkui_middle(at, vulkui_dp(ui, 40),
                                                       vulkui_dp(ui, 40)),
                                         VULKUI_ICON_ARROW_BACK, &look);
        else
                vulkui_icon_at(ui, icon, at.x + side / 2, r.y + r.h / 2,
                               vulkui_dp(ui, 24), 0, t->on_surface);
        in.x += vulkui_dp(ui, 52);
        in.w -= vulkui_dp(ui, 52 + 16);
        if (o->trailing_icon) {
                at.x = r.x + r.w - side - space;
                look.content = 0;
                if (!o->trailing_clicked)
                        vulkui_icon_at(ui, o->trailing_icon, at.x + side / 2,
                                       r.y + r.h / 2, vulkui_dp(ui, 24), 0,
                                       t->on_surface_variant);
                else if (m3_icon_button(ui, end,
                                        vulkui_middle(at, vulkui_dp(ui, 40),
                                                      vulkui_dp(ui, 40)),
                                        o->trailing_icon, &look))
                        *o->trailing_clicked = true;
                in.w -= vulkui_dp(ui, 36);
        }
        in.h = vulkui_line_height(ui, VULKUI_BODY_LARGE);
        in.y += (r.h - in.h) / 2;
        if (text[0] == '\0' && !(ui->edit.id == id && ui->edit.text[0]) &&
            o->placeholder)
                vulkui_label(ui, VULKUI_BODY_LARGE, in, VULKUI_LEFT,
                             t->on_surface_variant, o->placeholder, false);
        editor.touch = in;
        editor.touch.y = r.y;
        editor.touch.h = r.h;
        if (open)
                vulkui_editor(ui, id, in, text, size, &editor);
        else
                vulkui_label(ui, VULKUI_BODY_LARGE, in, VULKUI_LEFT,
                             t->on_surface, text, false);
        return clicked;
}

static VulkUIRect between(VulkUIRect a, VulkUIRect b, float t)
{
        VulkUIRect r = { vulkui_lerp(a.x, b.x, t), vulkui_lerp(a.y, b.y, t),
                         fmaxf(vulkui_lerp(a.w, b.w, t), 0),
                         fmaxf(vulkui_lerp(a.h, b.h, t), 0) };

        return r;
}

bool m3_search_begin(VulkUI *ui, VulkUIID id, VulkUIRect r, char *text,
                     size_t size, bool *open, const M3Search *o,
                     VulkUIRect *results)
{
        static const M3Search plain;
        const VulkUITheme *t = vulkui_theme(ui);
        const VulkUIFrame *f = &ui->frame;
        VulkUIID layer = vulkui_sub_id(id, 4);
        VulkUIMemory *m;
        VulkUIRect screen = { 0, 0, f->width, f->height }, all, field, line;
        float radius, pad = vulkui_dp(ui, 8), part, seen, bottom;
        VulkUILayer what = { .id = layer,
                             .entrance = ENTER_FADING,
                             .level = LEVEL_MODAL,
                             .modal = true };
        VulkUISpring kind = VULKUI_SPRING;
        bool docked, closes;

        o = o ? o : &plain;
        docked = o->docked;
        r = m3_natural(r, vulkui_dp(ui, 360), vulkui_dp(ui, 56));
        radius = vulkui_dp(ui, 28);
        if (!docked && *open)
                kind = VULKUI_SPRING_SLOW;
        part = vulkui_spring(ui, id, PART_OPEN, *open ? 1 : 0, kind);
        seen = vulkui_clamp(part, 0, 1);

        /* what stays on the page */
        if (vulkui_clicked(ui, id, r) && !*open) {
                *open = true;
                vulkui_focus(ui, id);
        }
        if (seen <= 0 || docked) {
                vulkui_draw_rect(ui, r, r.h / 2, t->surface_container_high);
                if (seen <= 0) {
                        vulkui_draw_state(ui, id, r, r.h / 2, t->on_surface);
                        draw_field(ui, id, r, text, size, o, false);
                }
        }
        if (seen <= 0 && !*open)
                return false;

        bottom = fmaxf(f->inset_bottom, f->inset_keyboard);
        all = screen;
        if (docked) {
                all = r;
                all.h = vulkui_clamp(f->height * 2 / 3, vulkui_dp(ui, 240),
                                     f->height - bottom - pad - r.y);
        }
        what.panel = between(r, all, part);
        if (!vulkui_layer_begin(ui, &what))
                return false;
        closes = vulkui_clicked(ui, layer, screen) &&
                 !vulkui_touches(ui, what.panel);
        vulkui_clicked(ui, vulkui_sub_id(id, 6), what.panel);
        if (!docked)
                radius *= 1 - seen;
        vulkui_draw_rect(ui, what.panel, radius, t->surface_container_high);
        vulkui_push_round_clip(ui, what.panel, radius);
        field = what.panel;
        field.h = r.h;
        if (!docked) {
                field.y += (f->inset_top + pad) * seen;
                field.w = vulkui_lerp(r.w, what.panel.w, part);
                line = field;
                line.y += r.h + pad * seen;
        } else {
                line = field;
                line.y += r.h;
        }
        closes |= draw_field(ui, id, field, text, size, o, true);
        line.h = fmaxf(1, roundf(vulkui_dp(ui, 1)));
        vulkui_draw_rect(ui, line, 0, vulkui_faded(t->outline, seen));
        if (vulkui_layer_is_old(ui, layer) && !ui->muted && *open &&
            vulkui_back_pressed(ui))
                closes = true;
        if (closes && *open) {
                *open = false;
                vulkui_focus(ui, 0);
        }
        *results = what.panel;
        results->y = line.y + line.h;
        results->h = fmaxf(what.panel.y + what.panel.h - results->y -
                                   (docked ? 0 : bottom),
                           0);
        vulkui_push_clip(ui, *results);
        /* they appear as it opens: see below */
        m = vulkui_remember(ui, layer);
        if (m) {
                m->f[0] = seen;
                m->mark = vulkui_mark(ui);
        }
        return true;
}

void m3_search_end(VulkUI *ui)
{
        const VulkUIMemory *m = vulkui_remember(ui, ui->layers[ui->layer]->id);

        if (m && m->f[0] < 1)
                vulkui_change(ui, m->mark,
                              &(VulkUIChange){ .fade = 1 - m->f[0] });
        vulkui_pop_clip(ui);
        vulkui_pop_clip(ui);
        vulkui_layer_end(ui);
}
