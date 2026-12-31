/* SPDX-License-Identifier: GPL-3.0-only */
/* PullToRefresh.kt and SwipeToDismissBox.kt */
#include <math.h>

#include "m3.h"

/* ---- pull to refresh ---- */

#define THRESHOLD 80 /* dp */
#define ARC 24 /* points */

/* how far it goes, when pulled this many times the threshold */
static float resist(float pulled)
{
        float over;

        if (pulled <= 1)
                return pulled;
        over = vulkui_clamp(pulled - 1, 0, 2);
        return 1 + over - over * over / 4;
}

/* The list gives the finger when it cannot go up anymore, and gets it back if
 * it goes down. Returns the pixels that were pulled. */
static float follow(VulkUI *ui, VulkUIID id, VulkUIID list, bool *let_go)
{
        const VulkUITouch *t = &ui->touch;
        VulkUIMemory *l = vulkui_remember(ui, list), *m;
        float d = t->y - ui->last_y;

        *let_go = false;
        if (l && ui->held == list && ui->panning && t->down && l->offset <= 0 &&
            d > 0 && l->over <= 0) {
                l->over = l->over_speed = l->velocity = 0;
                ui->held = id;
        }
        m = vulkui_remember(ui, id);
        if (!m)
                return 0;
        if (ui->held != id) {
                m->f[0] = 0;
                return 0;
        }
        if (t->released) {
                *let_go = true;
                d = m->f[0];
                m->f[0] = 0;
                return d;
        }
        m->f[0] += d;
        if (m->f[0] <= 0) {
                m->f[0] = 0;
                ui->held = list;
        }
        return m->f[0];
}

static void draw_arrow(VulkUI *ui, VulkUIID id, float x, float y, float pulled,
                       float alpha)
{
        const float turn = 2 * VULKUI_PI;
        float part = fmaxf(fminf(1, pulled) - 0.4f, 0) * 5 / 3;
        float over = vulkui_clamp(fabsf(pulled) - 1, 0, 2);
        float rotation = (-0.25f + 0.4f * part + over - over * over / 4) / 2;
        /* it is turned, and also starts there, as in Compose */
        float start = rotation * turn + rotation * VULKUI_PI / 180;
        float sweep = part * 0.8f * turn, thick = vulkui_dp(ui, 2.5f);
        float radius = vulkui_dp(ui, 5.5f) + thick / 2, end = start + sweep;
        float shown = vulkui_spring(ui, id, PART_COLOR, pulled >= 1 ? 1 : 0.3f,
                                    VULKUI_SPRING_FLAT);
        float w = vulkui_dp(ui, 10) * part, h = vulkui_dp(ui, 5) * part;
        VulkUIColor color = vulkui_faded(vulkui_theme(ui)->on_surface_variant,
                                         alpha * shown);
        float p[6], arc[2 * ARC], c, s, turned;
        int i;

        if (part <= 0)
                return;
        for (i = 0; i < ARC; ++i) {
                float angle = start + sweep * (float)i / (ARC - 1);

                arc[2 * i] = x + radius * cosf(angle);
                arc[2 * i + 1] = y + radius * sinf(angle);
        }
        vulkui_stroke(ui, arc, ARC, thick, false, color);
        /* a triangle at the end, that points forward */
        turned = end - vulkui_dp(ui, 2.5f) * VULKUI_PI / 180;
        c = cosf(turned);
        s = sinf(turned);
        p[0] = radius - w / 2;
        p[1] = 0;
        p[2] = radius;
        p[3] = h;
        p[4] = radius + w / 2;
        p[5] = 0;
        for (i = 0; i < 3; ++i) {
                float px = p[2 * i], py = p[2 * i + 1];

                p[2 * i] = x + px * c - py * s;
                p[2 * i + 1] = y + px * s + py * c;
        }
        vulkui_fill(ui, p, 3, (p[0] + p[2] + p[4]) / 3,
                    (p[1] + p[3] + p[5]) / 3, color);
}

bool m3_pull_to_refresh(VulkUI *ui, VulkUIID id, VulkUIRect area, VulkUIID list,
                        bool *refreshing, const M3Pull *o)
{
        static const M3Pull plain;
        const VulkUITheme *t = vulkui_theme(ui);
        float pixels, threshold = vulkui_dp(ui, THRESHOLD), pulled, busy, size;
        VulkUIID spinner = vulkui_sub_id(id, 1);
        const M3Widgets *other = m3_widgets(ui);
        bool let_go, asked = false;
        VulkUIRect r;

        o = o ? o : &plain;
        pixels = *refreshing ? 0 : follow(ui, id, list, &let_go);
        pulled = pixels / 2 / threshold; /* half as fast as the finger */
        if (pixels > 0 && !let_go) {
                pulled = resist(pulled);
                vulkui_spring_put(ui, id, PART_DRAG, pulled, 0);
        } else {
                if (pixels > 0 && pulled > 1)
                        asked = *refreshing = true;
                pulled = vulkui_spring(ui, id, PART_DRAG, *refreshing ? 1 : 0,
                                       VULKUI_SPRING_FLAT);
        }
        busy = m3_fraction(ui, id, PART_ON, *refreshing, VULKUI_SPRING_FLAT);
        if (pulled <= 0.001f)
                return asked;

        size = vulkui_dp(ui, o->expressive ? 48 : 40);
        r.w = r.h = size;
        r.x = area.x + (area.w - size) / 2;
        r.y = area.y + pulled * threshold - size;
        vulkui_push_clip(ui, area);
        if (other) {
                other->refresh(ui, r, pulled);
        } else if (o->expressive) {
                m3_loading(ui, spinner, r,
                           *refreshing ? M3_INDETERMINATE : pulled, true);
        } else {
                float x = r.x + size / 2, y = r.y + size / 2;
                float spin = vulkui_dp(ui, 16);
                M3Progress look = { .thickness = 2.5f };

                vulkui_draw_shadow(ui, r, size / 2, vulkui_dp(ui, 3));
                vulkui_draw_rect(ui, r, size / 2, t->surface_container_high);
                if (busy < 1)
                        draw_arrow(ui, id, x, y, pulled, 1 - busy);
                look.color = vulkui_faded(t->on_surface_variant, busy);
                if (busy > 0)
                        m3_circular_progress(ui, spinner,
                                             vulkui_middle(r, spin, spin),
                                             M3_INDETERMINATE, &look);
        }
        vulkui_pop_clip(ui);
        return asked;
}

/* ---- swipe to dismiss ---- */

M3Swipe m3_swipe(VulkUI *ui, VulkUIID id, VulkUIRect *row,
                 const M3SwipeOptions *o)
{
        static const M3SwipeOptions plain;
        float delta, speed, x, fast = vulkui_dp(ui, 125);
        float far = fminf(vulkui_dp(ui, 56), row->w / 2);
        VulkUIMemory *m = vulkui_remember(ui, id);
        M3Swipe answer = M3_NO_SWIPE;

        if (!m)
                return M3_NO_SWIPE;
        o = o ? o : &plain;
        /* i[0]: where it is going. f[0]: how far it is */
        if (vulkui_panned(ui, id, *row, VULKUI_HORIZONTAL, &delta, &speed)) {
                m->f[0] += delta;
                if (o->only_left)
                        m->f[0] = fminf(m->f[0], 0);
                if (o->only_right)
                        m->f[0] = fmaxf(m->f[0], 0);
                m->f[0] = vulkui_clamp(m->f[0], -row->w, row->w);
                m->i[0] = 0;
                vulkui_spring_put(ui, id, PART_DRAG, m->f[0], 0);
                row->x += m->f[0];
                return M3_NO_SWIPE;
        }
        if (speed != 0) {
                x = m->f[0];
                if (x > 0 && (speed > fast || (speed > -fast && x > far)))
                        m->i[0] = 1;
                else if (x < 0 && (speed < -fast || (speed < fast && x < -far)))
                        m->i[0] = -1;
                vulkui_spring_put(ui, id, PART_DRAG, x, speed);
        }
        x = vulkui_spring(ui, id, PART_DRAG, (float)m->i[0] * row->w,
                          m->i[0] ? VULKUI_SPRING_FLAT : VULKUI_SPRING);
        if (m->i[0] && fabsf(x) >= row->w - 1) {
                answer = m->i[0] > 0 ? M3_SWIPED_RIGHT : M3_SWIPED_LEFT;
                m->i[0] = 0;
        }
        m->f[0] = x;
        row->x += x;
        return answer;
}
