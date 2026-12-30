/* SPDX-License-Identifier: GPL-3.0-only */
/* Slider.kt */
#include <math.h>
#include <string.h>

#include "m3.h"

#define HANDLE 4 /* dp */
#define GAP 6
#define INSIDE 2 /* corners of the track next to the handle */

static const M3Slider plain;

/* One of them while it is being drawn. Everything is along the track, from 0 to
 * length; what changes with the direction is only in part() and dot(). */
typedef struct Track {
        VulkUI *ui;
        VulkUIRect r; /* of the track */
        bool vertical;
        float length, corner;
        float before, after; /* handles, at the start and at the end */
        VulkUIColor active, inactive;
} Track;

static float thickness_of(const M3Slider *o)
{
        return o->thickness > 0 ? o->thickness : 16;
}

static float handle_length(const M3Slider *o)
{
        return fmaxf(44, thickness_of(o) + 12);
}

float m3_slider_height(const VulkUI *ui, const M3Slider *o)
{
        return vulkui_dp(ui, handle_length(o ? o : &plain));
}

/* the corners at the ends, in dp */
static float corner_of(float thickness)
{
        if (thickness <= 24)
                return 8;
        return thickness <= 40 ? 12 : thickness <= 56 ? 16 : 28;
}

static float handle_width(const VulkUI *ui, bool held)
{
        return vulkui_dp(ui, held ? HANDLE / 2.f : HANDLE);
}

static VulkUIRect along(const Track *t, float from, float to)
{
        VulkUIRect r = t->r;

        if (t->vertical) {
                r.y += t->length - to;
                r.h = to - from;
        } else {
                r.x += from;
                r.w = to - from;
        }
        return r;
}

static void part(const Track *t, float from, float to, float start, float end,
                 VulkUIColor color)
{
        VulkUIRect r = along(t, from, to);
        float limit = fmaxf((to - from) / 2, 0);
        float a = fminf(start, limit), b = fminf(end, limit);
        float radii[4] = { a, b, b, a };

        if (t->vertical) {
                radii[0] = radii[1] = b;
                radii[2] = radii[3] = a;
        }
        if (to > from)
                vulkui_draw_corners(t->ui, r, radii, color);
}

static void dot(const Track *t, float at, VulkUIColor color)
{
        VulkUIRect r = along(t, at, at);

        vulkui_draw_circle(t->ui, r.x + r.w / 2, r.y + r.h / 2,
                           vulkui_dp_exact(t->ui, 2), color);
}

/* where a value is; with steps the first and the last one are at the ends, and
 * the others where their dots are */
static float place(const Track *t, float value, int steps)
{
        if (steps > 0 && value > 0 && value < 1)
                return t->corner + (t->length - 2 * t->corner) * value;
        return t->length * value;
}

static float snapped(float value, int steps)
{
        float n = (float)steps + 1;

        return steps > 0 ? roundf(value * n) / n : value;
}

/* From a to b; those are where the handles are. first: there is one at a. The
 * space around the middle of a centered one has no handle in it. */
static void draw_track(const Track *t, float a, float b, const M3Slider *o,
                       bool first, bool centered)
{
        VulkUI *ui = t->ui;
        float space = vulkui_dp_exact(ui, GAP);
        float left = t->before / 2 + space, right = t->after / 2 + space;
        float in = vulkui_dp_exact(ui, INSIDE), middle = t->length / 2;
        float limit = o->steps > 0 ? t->corner : 0, start, end;
        int i;

        if (centered) {
                left = b > middle ? space : left;
                right = b < middle ? space : right;
        }

        /* the inactive parts */
        start = centered ? fminf(b, middle) : a;
        end = centered ? fmaxf(b, middle) : b;
        if ((first || centered) && start > left + limit) {
                part(t, 0, start - left, t->corner, in, t->inactive);
                dot(t, t->corner, t->active);
        }
        if (end < t->length - right - limit) {
                part(t, end + right, t->length, in, t->corner, t->inactive);
                dot(t, t->length - t->corner, t->active);
        }

        /* the active one */
        if (centered) {
                start += start < middle ? left : 0;
                end -= end > middle ? right : 0;
        } else {
                start = first ? a + left : 0;
                end = b - right;
        }
        part(t, start, end, first || centered ? in : t->corner, in, t->active);

        for (i = 0; i <= o->steps + 1 && o->steps > 0; ++i) {
                float x = vulkui_lerp(t->corner, t->length - t->corner,
                                      (float)i / (float)(o->steps + 1));

                if (i == o->steps + 1 || (i == 0 && (first || centered)))
                        continue; /* already there */
                if (fabsf(x - b) <= right || (first && fabsf(x - a) <= left) ||
                    (centered && fabsf(x - middle) <= left))
                        continue;
                dot(t, x, x >= start && x <= end ? t->inactive : t->active);
        }
}

static void draw_handle(const Track *t, float at, const M3Slider *o, bool held)
{
        VulkUI *ui = t->ui;
        float thin = handle_width(ui, held);
        float length = vulkui_dp(ui, handle_length(o));
        VulkUIRect r = along(t, floorf(at + 0.5f), floorf(at + 0.5f));

        if (t->vertical) {
                r.x += floorf((r.w - length) / 2);
                r.y -= floorf(thin / 2);
                r.w = length;
                r.h = thin;
        } else {
                r.x -= floorf(thin / 2);
                r.y += floorf((r.h - length) / 2);
                r.w = thin;
                r.h = length;
        }
        vulkui_draw_rect(ui, r, thin / 2,
                         o->disabled ?
                                 vulkui_faded(vulkui_theme(ui)->on_surface,
                                              M3_DISABLED) :
                                 vulkui_theme(ui)->primary);
        if (held && o->label && !t->vertical)
                m3_bubble(ui, vulkui_sub_id(ui->held, 9), r.x + r.w / 2,
                          r.y - vulkui_dp(ui, 4), VULKUI_LABEL_LARGE, 0, 44,
                          o->label);
}

/* The space that the handles leave: they get thinner while they are held. */
static Track track_of(VulkUI *ui, VulkUIRect r, const M3Slider *o, bool first,
                      bool last)
{
        const VulkUITheme *c = vulkui_theme(ui);
        float before = handle_width(ui, first), after = handle_width(ui, last);
        float less = floorf((before + after) / 2);
        float thickness = vulkui_dp(ui, thickness_of(o));
        Track t = { .before = before,
                    .after = after,
                    .ui = ui,
                    .vertical = o->vertical,
                    .corner = vulkui_dp_exact(ui, corner_of(thickness_of(o))),
                    .active = c->primary,
                    .inactive = c->secondary_container };

        t.r = r;
        if (o->vertical) {
                t.r.x += floorf((r.w - thickness) / 2);
                t.r.y += floorf(before / 2);
                t.r.w = thickness;
                t.r.h -= less;
        } else {
                t.r.x += floorf(before / 2);
                t.r.y += floorf((r.h - thickness) / 2);
                t.r.w -= less;
                t.r.h = thickness;
        }
        t.length = o->vertical ? t.r.h : t.r.w;
        if (o->disabled) {
                t.active = vulkui_faded(c->on_surface, M3_DISABLED);
                t.inactive = vulkui_faded(c->on_surface, 0.12f);
        }
        return t;
}

bool m3_slider(VulkUI *ui, VulkUIID id, VulkUIRect r, float *value,
               const M3Slider *o)
{
        float tx, ty, at;
        bool changed = false, held;
        Track t;

        o = o ? o : &plain;
        r = m3_natural(r, m3_slider_height(ui, o), m3_slider_height(ui, o));
        t = track_of(ui, r, o, false, false);
        if (!o->disabled &&
            vulkui_dragged(ui, id,
                           o->vertical ?
                                   (VulkUIRect){ r.x, t.r.y, r.w, t.r.h } :
                                   (VulkUIRect){ t.r.x, r.y, t.r.w, r.h },
                           &tx, &ty)) {
                float to = snapped(o->vertical ? 1 - ty : tx, o->steps);

                changed = to != *value;
                *value = to;
        }
        held = vulkui_is_held(ui, id) && !o->disabled;
        t = track_of(ui, r, o, held, held);
        at = place(&t, vulkui_clamp(*value, 0, 1), o->steps);
        draw_track(&t, 0, at, o, false, o->centered);
        draw_handle(&t, at, o, held);
        return changed;
}

bool m3_range_slider(VulkUI *ui, VulkUIID id, VulkUIRect r, float *start,
                     float *end, const M3Slider *o)
{
        VulkUIMemory *m;
        float tx, ty, a, b;
        bool changed = false, second = false, held;
        M3Slider look = o ? *o : plain;
        Track t;

        look.vertical = look.centered = false;
        r = m3_natural(r, 0, m3_slider_height(ui, &look));
        t = track_of(ui, r, &look, false, false);
        if (!look.disabled &&
            vulkui_dragged(ui, id, (VulkUIRect){ t.r.x, r.y, t.r.w, r.h }, &tx,
                           &ty)) {
                float to = snapped(tx, look.steps);

                /* the closest one follows the finger */
                m = vulkui_remember(ui, id);
                if (m && ui->touch.pressed)
                        m->i[0] = fabsf(tx - *end) < fabsf(tx - *start) ||
                                  (*start == *end && tx > *end);
                second = m && m->i[0];
                to = second ? fmaxf(to, *start) : fminf(to, *end);
                changed = to != (second ? *end : *start);
                *(second ? end : start) = to;
        }
        held = vulkui_is_held(ui, id) && !look.disabled;
        t = track_of(ui, r, &look, held && !second, held && second);
        a = place(&t, vulkui_clamp(*start, 0, 1), look.steps);
        b = place(&t, vulkui_clamp(*end, 0, 1), look.steps);
        draw_track(&t, a, b, &look, true, false);
        draw_handle(&t, a, &look, held && !second);
        draw_handle(&t, b, &look, held && second);
        return changed;
}
