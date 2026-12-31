/* SPDX-License-Identifier: GPL-3.0-only */
/* Checkbox.kt, RadioButton.kt and Switch.kt */
#include <math.h>

#include "m3.h"

static const M3Toggle plain;

static bool toggled(VulkUI *ui, VulkUIID id, VulkUIRect r, const M3Toggle *o)
{
        bool clicked = vulkui_clicked(ui, id, m3_touch_area(ui, r));

        if (o->row.w > 0)
                clicked |= vulkui_clicked(ui, id, o->row);
        return clicked && !o->disabled;
}

/* The part of the mark that is already there. It starts as a line in the middle
 * (flat is 1) or as a check. */
static void draw_check(VulkUI *ui, float x, float y, float size, float part,
                       float flat, float thickness, VulkUIColor color)
{
        float p[6] = { 0.2f,
                       vulkui_lerp(0.5f, 0.5f, flat),
                       vulkui_lerp(0.4f, 0.5f, flat),
                       vulkui_lerp(0.7f, 0.5f, flat),
                       0.8f,
                       vulkui_lerp(0.3f, 0.5f, flat) };
        float a, b, left, half = thickness / 2;
        int n = 3, i;

        for (i = 0; i < 3; ++i) {
                p[2 * i] = x + p[2 * i] * size;
                p[2 * i + 1] = y + p[2 * i + 1] * size;
        }
        a = hypotf(p[2] - p[0], p[3] - p[1]);
        b = hypotf(p[4] - p[2], p[5] - p[3]);
        left = (a + b) * part;
        if (left <= 0)
                return;
        if (left <= a) {
                n = 2;
                p[2] = vulkui_lerp(p[0], p[2], left / a);
                p[3] = vulkui_lerp(p[1], p[3], left / a);
                a = left;
        } else {
                b = fmaxf(left - a, 0.01f);
                left = hypotf(p[4] - p[2], p[5] - p[3]);
                p[4] = vulkui_lerp(p[2], p[4], b / left);
                p[5] = vulkui_lerp(p[3], p[5], b / left);
        }
        /* square ends */
        p[0] += (p[0] - p[2]) / a * half;
        p[1] += (p[1] - p[3]) / a * half;
        if (n == 2) {
                left = hypotf(p[2] - p[0], p[3] - p[1]);
                p[2] += (p[2] - p[0]) / left * half;
                p[3] += (p[3] - p[1]) / left * half;
        } else {
                p[4] += (p[4] - p[2]) / b * half;
                p[5] += (p[5] - p[3]) / b * half;
        }
        vulkui_stroke(ui, p, (size_t)n, thickness, false, color);
}

/* How much of the mark there is, and how flat it is. After it is turned off the
 * mark stays there for a moment, while the box fades. */
static float mark_of(VulkUI *ui, VulkUIID id, M3Check state, float *flat)
{
        float leaving = vulkui_tween(ui, id, PART_FADE, state == M3_OFF ? 0 : 1,
                                     0.1f, VULKUI_LINEAR);
        VulkUIMemory *m = vulkui_remember(ui, id);
        bool was_off = m && m->i[0] == 0;
        float to = state == M3_MIXED ? 1 : 0;

        if (m)
                m->i[0] = state != M3_OFF;
        if (state == M3_OFF) {
                *flat = vulkui_spring(ui, id, PART_X, 0, VULKUI_SPRING);
                if (leaving <= 0)
                        vulkui_spring_put(ui, id, PART_SIZE, 0, 0);
                return leaving > 0 ? 1 : 0;
        }
        if (was_off)
                vulkui_spring_put(ui, id, PART_X, to, 0);
        *flat = vulkui_spring(ui, id, PART_X, to, VULKUI_SPRING);
        return vulkui_clamp(vulkui_spring(ui, id, PART_SIZE, 1, VULKUI_SPRING),
                            0, 1);
}

bool m3_tristate_checkbox(VulkUI *ui, VulkUIID id, VulkUIRect r, M3Check state,
                          const M3Toggle *o)
{
        const VulkUITheme *t = vulkui_theme(ui);
        float size = vulkui_dp(ui, 20), line = floorf(vulkui_dp_exact(ui, 2));
        float radius = vulkui_dp_exact(ui, 2), on, check, flat;
        VulkUIColor box = t->primary, border = t->on_surface_variant;
        VulkUIColor mark = t->on_primary;
        VulkUIRect b;
        bool clicked;

        o = o ? o : &plain;
        r = m3_natural(r, vulkui_dp(ui, 48), vulkui_dp(ui, 48));
        clicked = toggled(ui, id, r, o);
        b = vulkui_middle(r, size, size);
        line = fmaxf(line, 1);
        if (o->error) {
                box = border = t->error;
                mark = t->on_error;
        }
        if (o->disabled) {
                box = border = vulkui_faded(t->on_surface, M3_DISABLED);
                mark = t->surface;
        } else {
                vulkui_draw_state_circle(ui, id, r.x + r.w / 2, r.y + r.h / 2,
                                         vulkui_dp(ui, 20),
                                         state ? box : t->on_surface);
        }
        on = m3_fraction(ui, id, PART_ON, state != M3_OFF,
                         state != M3_OFF ? VULKUI_SPRING_FLAT :
                                           VULKUI_SPRING_FLAT_FAST);
        if (on >= 1) {
                vulkui_draw_rect(ui, b, radius, box);
        } else {
                if (on > 0)
                        vulkui_draw_rect(ui, vulkui_inset(b, line),
                                         fmaxf(radius - line, 0),
                                         vulkui_faded(box, on));
                vulkui_draw_outline(ui, b, radius, line,
                                    vulkui_blend(border, box, on));
        }
        check = mark_of(ui, id, state, &flat);
        if (check > 0)
                draw_check(ui, b.x, b.y, size, check, flat, line,
                           vulkui_faded(mark, on));
        return clicked;
}

bool m3_checkbox(VulkUI *ui, VulkUIID id, VulkUIRect r, bool *on,
                 const M3Toggle *o)
{
        if (!m3_tristate_checkbox(ui, id, r, *on ? M3_ON : M3_OFF, o))
                return false;
        *on = !*on;
        return true;
}

bool m3_radio_button(VulkUI *ui, VulkUIID id, VulkUIRect r, bool on,
                     const M3Toggle *o)
{
        const VulkUITheme *t = vulkui_theme(ui);
        VulkUIColor color;
        VulkUIRect b;
        float x, y, dot, line = vulkui_dp_exact(ui, 2);
        bool clicked;

        o = o ? o : &plain;
        r = m3_natural(r, vulkui_dp(ui, 48), vulkui_dp(ui, 48));
        clicked = toggled(ui, id, r, o);
        b = vulkui_middle(r, vulkui_dp(ui, 20), vulkui_dp(ui, 20));
        x = b.x + b.w / 2;
        y = b.y + b.h / 2;
        if (o->disabled) {
                color = vulkui_faded(t->on_surface, M3_DISABLED);
        } else {
                color = vulkui_blend(
                        o->error ? t->error : t->on_surface_variant,
                        o->error ? t->error : t->primary,
                        m3_fraction(ui, id, PART_ON, on, VULKUI_SPRING_FLAT));
                vulkui_draw_state_circle(ui, id, x, y, vulkui_dp(ui, 20),
                                         on ? t->primary : t->on_surface);
        }
        vulkui_draw_ring(ui, x, y, vulkui_dp_exact(ui, 10), line, color);
        dot = m3_size(ui, id, PART_SIZE, on ? vulkui_dp_exact(ui, 6) : 0,
                      VULKUI_SPRING_FAST);
        if (dot > line / 2)
                vulkui_draw_circle(ui, x, y, dot - line / 2, color);
        return clicked;
}

/* ---- switch ---- */

typedef struct SwitchLook {
        VulkUIColor track, border, thumb, icon;
} SwitchLook;

static SwitchLook switch_look(const VulkUITheme *t, bool on, bool disabled)
{
        SwitchLook l;

        if (!disabled) {
                l.track = on ? t->primary : t->surface_container_highest;
                l.border = on ? 0 : t->outline;
                l.thumb = on ? t->on_primary : t->outline;
                l.icon = on ? t->on_primary_container :
                              t->surface_container_highest;
                return l;
        }
        l.track = vulkui_faded(
                on ? t->on_surface : t->surface_container_highest, 0.12f);
        l.border = on ? 0 : vulkui_faded(t->on_surface, 0.12f);
        l.thumb = on ? t->surface :
                       vulkui_mix(t->surface, t->on_surface, 0.38f);
        l.icon = vulkui_faded(on ? t->on_surface : t->surface_container_highest,
                              M3_DISABLED);
        return l;
}

bool m3_switch(VulkUI *ui, VulkUIID id, VulkUIRect r, bool *on,
               const M3Toggle *o)
{
        SwitchLook l;
        VulkUIIcon icon;
        VulkUIRect track;
        float size, x, y;
        bool changed, held;

        o = o ? o : &plain;
        r = m3_natural(r, vulkui_dp(ui, 52), vulkui_dp(ui, 48));
        changed = toggled(ui, id, r, o);
        if (changed)
                *on = !*on;
        held = vulkui_is_held(ui, id) && !o->disabled && !changed;
        track = vulkui_middle(r, vulkui_dp(ui, 52), vulkui_dp(ui, 32));
        l = switch_look(vulkui_theme(ui), *on, o->disabled);
        icon = *on ? o->icon : o->off_icon;

        /* where the thumb goes, and how big it is there */
        size = held ? 28 : *on || o->icon || o->off_icon ? 24 : 16;
        x = held ? (*on ? 22 : 2) : *on ? 24 : (32 - size) / 2;
        size = vulkui_dp_exact(ui, size);
        x = vulkui_dp_exact(ui, x);
        if (held) { /* at once */
                vulkui_spring_put(ui, id, PART_SIZE, size, 0);
                vulkui_spring_put(ui, id, PART_X, x, 0);
        }
        /* whole pixels, always rounded down */
        size = floorf(m3_size(ui, id, PART_SIZE, size, VULKUI_SPRING_FAST));
        x = track.x +
            floorf(vulkui_spring(ui, id, PART_X, x, VULKUI_SPRING_FAST)) +
            size / 2;
        y = track.y + floorf((track.h - size) / 2 + 0.5f) + size / 2;

        vulkui_draw_rect(ui, track, track.h / 2, l.track);
        if (l.border)
                vulkui_draw_outline(ui, track, track.h / 2,
                                    vulkui_border(ui, 2), l.border);
        vulkui_draw_circle(ui, x, y, size / 2, l.thumb);
        if (!o->disabled)
                vulkui_draw_state_circle(ui, id, x, y, vulkui_dp(ui, 20),
                                         *on ? vulkui_theme(ui)->primary :
                                               vulkui_theme(ui)->on_surface);
        if (icon)
                vulkui_icon_at(ui, icon, x, y, vulkui_dp(ui, 16), 0, l.icon);
        return changed;
}

/* ---- option ---- */

#define OPTION_PADDING 14 /* dp */
#define OPTION_MARK 22 /* the circle */
#define OPTION_TITLE 22
#define OPTION_RADIUS 16

static float option_text_width(const VulkUI *ui, float width)
{
        return width - vulkui_dp(ui, 3 * OPTION_PADDING + OPTION_MARK);
}

float m3_option_height(const VulkUI *ui, float width, const char *description)
{
        float h = vulkui_dp(ui, 2 * OPTION_PADDING + OPTION_TITLE);

        if (description)
                h += vulkui_paragraph_height(ui, VULKUI_FONT_LABEL,
                                             option_text_width(ui, width),
                                             description);
        return h;
}

bool m3_option(VulkUI *ui, VulkUIID id, VulkUIRect r, const char *title,
               const char *description, bool selected, bool disabled)
{
        const VulkUITheme *t = vulkui_theme(ui);
        bool clicked, muted = ui->muted;
        float pad = vulkui_dp(ui, OPTION_PADDING);
        float mark = vulkui_dp(ui, OPTION_MARK), w = option_text_width(ui, r.w);
        float tx = r.x + 2 * pad + mark;
        M3Surface s = { .container = selected ? t->secondary_container :
                                                t->surface_container_highest,
                        .content = selected ? t->on_secondary_container :
                                              t->on_surface,
                        .outline = t->primary,
                        .border = selected ? vulkui_dp(ui, 2) : 0,
                        .disabled = disabled };
        VulkUIRect circle = { r.x + pad, r.y + pad, mark, mark };
        VulkUIColor text = s.content, about = t->on_surface_variant;

        clicked = vulkui_clicked(ui, id, r) && !disabled;
        if (disabled) {
                text = vulkui_faded(t->on_surface, M3_DISABLED);
                about = vulkui_faded(about, M3_DISABLED);
        }
        m3_round_surface(ui, id, r, vulkui_dp(ui, OPTION_RADIUS), &s);
        vulkui_input_mute(ui, true); /* only the card sees the finger */
        m3_radio_button(ui, vulkui_sub_id(id, 1), circle, selected,
                        &(M3Toggle){ .disabled = disabled });
        vulkui_input_mute(ui, muted);
        vulkui_text_fit(ui, VULKUI_FONT_BUTTON, tx,
                        r.y + pad + vulkui_dp(ui, 17), w, text, title, true);
        if (description)
                vulkui_paragraph(ui, VULKUI_FONT_LABEL, tx,
                                 r.y + pad + vulkui_dp(ui, OPTION_TITLE), w,
                                 about, description);
        return clicked;
}
