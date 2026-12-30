/* SPDX-License-Identifier: GPL-3.0-only */
/* How widgets show that they are being touched: the state layers of Material 3
 * and the ripples of Android 12 and later. */
#include <math.h>
#include <string.h>

#include "m3.h"

/* alpha of the layers */
#define HOVER 0.08f
#define FOCUS 0.10f
#define PRESS 0.10f
#define DRAG 0.16f

/* seconds */
#define RIPPLE_ENTER 0.45f
#define RIPPLE_EXIT 0.375f

void m3_ripple_start(VulkUI *ui, VulkUIID id, VulkUIRect r)
{
        M3State *m = m3_state(ui);
        M3Ripple *best;
        int i;

        if (!m)
                return;
        best = &m->ripples[0];
        /* a free one, or else the oldest */
        for (i = 1; i < MAX_RIPPLES && best->id; ++i)
                if (!m->ripples[i].id || m->ripples[i].age > best->age)
                        best = &m->ripples[i];
        best->id = id;
        best->x = ui->press_x - r.x - r.w / 2;
        best->y = ui->press_y - r.y - r.h / 2;
        best->age = 0;
        best->left = -1;
        vulkui_animate(ui);
}

/* from 0 to 1 between two moments */
static float part(float from, float to, float t)
{
        return vulkui_clamp((t - from) / (to - from), 0, 1);
}

/* The wave grows from the finger to the center, and fades out after the finger
 * is lifted. Only the second half of the way depends on that. */
static void draw_ripple(VulkUI *ui, const M3Ripple *w, VulkUIRect r,
                        const float radii[4], float reach, VulkUIColor color)
{
        float p =
                vulkui_ease(VULKUI_FAST_OUT_SLOW_IN, w->age / RIPPLE_ENTER) / 2;
        float fade_in, fade, middle, grain;

        if (w->left >= 0) {
                float start = fmaxf(w->left, RIPPLE_ENTER);

                if (w->age > start)
                        p = 0.5f + part(start, start + RIPPLE_EXIT, w->age) / 2;
        }
        fade_in = part(0, 0.13f, p);
        fade = fminf(fade_in, 1 - part(0.4f, 1, p));
        /* stays while the finger is there */
        if (w->left < 0)
                fade = fade_in;
        middle = 1 - fminf(p * 2, 1);
        grain = fminf(fade_in, 1 - part(0.4f, 0.5f, p));
        vulkui_draw_ripple(ui, r, radii, w->x * middle, w->y * middle,
                           reach * 2.3f * p, grain * 1.2f,
                           vulkui_faded(color, PRESS * fade));
        if (w->left >= 0 || w->age < RIPPLE_ENTER)
                vulkui_animate(ui);
}

static void draw(VulkUI *ui, VulkUIID id, VulkUIRect r, const float radii[4],
                 VulkUIColor color)
{
        const M3State *m = m3_state(ui);
        float hover = 0, reach = sqrtf(r.w * r.w + r.h * r.h) / 2;
        int i;

        if (vulkui_is_hovered(ui, id) || ui->hover_next == id || ui->real.hover)
                hover = vulkui_tween_from(ui, id, PART_HOVER, 0,
                                          vulkui_is_hovered(ui, id) ? HOVER : 0,
                                          0.015f, VULKUI_LINEAR);
        if (hover > 0)
                vulkui_draw_corners(ui, r, radii, vulkui_faded(color, hover));
        for (i = 0; m && i < MAX_RIPPLES; ++i)
                if (m->ripples[i].id == id)
                        draw_ripple(ui, &m->ripples[i], r, radii, reach, color);
}

void vulkui_draw_state_corners(VulkUI *ui, VulkUIID id, VulkUIRect r,
                               const float radii[4], VulkUIColor color)
{
        if (id != 0)
                draw(ui, id, r, radii, color);
}

void vulkui_draw_state(VulkUI *ui, VulkUIID id, VulkUIRect r, float radius,
                       VulkUIColor color)
{
        float radii[4] = { radius, radius, radius, radius };

        vulkui_draw_state_corners(ui, id, r, radii, color);
}

void vulkui_draw_state_circle(VulkUI *ui, VulkUIID id, float x, float y,
                              float radius, VulkUIColor color)
{
        VulkUIRect r = { x - radius, y - radius, 2 * radius, 2 * radius };

        vulkui_draw_state(ui, id, r, radius, color);
}

void m3_ripples_end(VulkUI *ui)
{
        M3State *m = m3_state(ui);
        int i;

        for (i = 0; m && i < MAX_RIPPLES; ++i) {
                M3Ripple *w = &m->ripples[i];

                if (!w->id)
                        continue;
                /* the finger went to another widget, or is scrolling */
                if (w->left < 0 && ui->held != w->id) {
                        w->left = w->age;
                        vulkui_animate(ui);
                }
                w->age += ui->dt;
                if (w->left >= 0 &&
                    w->age > fmaxf(w->left, RIPPLE_ENTER) + RIPPLE_EXIT)
                        w->id = 0;
                if (ui->still)
                        w->id = 0;
        }
}
