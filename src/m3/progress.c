/* SPDX-License-Identifier: GPL-3.0-only */
/* ProgressIndicator.kt and WavyProgressIndicator.kt */
#include <math.h>

#include "m3.h"

#define TURN (2 * VULKUI_PI)
#define MAX_POINTS 1200

static const M3Progress plain;

typedef struct Look {
        VulkUIColor color, track;
        float thickness;
} Look;

static Look look_of(const VulkUI *ui, const M3Progress *o)
{
        Look l = { o->color ? o->color : vulkui_theme(ui)->primary,
                   o->track ? o->track : vulkui_theme(ui)->secondary_container,
                   vulkui_dp_exact(ui, o->thickness > 0 ? o->thickness : 4) };

        return l;
}

/* a curve that is only used here */
static float bezier(float x1, float y1, float x2, float y2, float x)
{
        float low = 0, high = 1, t = x;
        int i;

        for (i = 0; i < 16; ++i) {
                float u = 1 - t;
                float at = 3 * u * u * t * x1 + 3 * u * t * t * x2 + t * t * t;

                if (at < x)
                        low = t;
                else
                        high = t;
                t = (low + high) / 2;
        }
        return 3 * (1 - t) * (1 - t) * t * y1 + 3 * (1 - t) * t * t * y2 +
               t * t * t;
}

/* The waves are flat near the beginning and near the end. They grow and shrink
 * in half a second. */
static float amplitude(VulkUI *ui, VulkUIID id, float value)
{
        bool on = value > 0.1f && value < 0.95f;

        return vulkui_tween(ui, id, PART_ON, on ? 1 : 0, 0.5f,
                            on ? VULKUI_STANDARD :
                                 VULKUI_EMPHASIZED_ACCELERATE);
}

/* ---- in a line ---- */

typedef struct Line {
        VulkUI *ui;
        VulkUIRect r;
        Look look;
        float wave, length, shift; /* height and length of the waves */
} Line;

/* a wave made of parabolas, at x pixels from the start */
static float wave(const Line *l, float x)
{
        float t = (x + l->shift) / l->length * 2, u = t - floorf(t);
        bool up = fmodf(floorf(t), 2) != 0;

        return 4 * u * (1 - u) * l->wave * (up ? -1 : 1);
}

static void bar(const Line *l, float from, float to, VulkUIColor color,
                bool waves)
{
        float points[2 * MAX_POINTS], cap = l->look.thickness / 2;
        float y = l->r.y + l->r.h / 2, step;
        size_t n, i;

        from = vulkui_clamp(from, cap, l->r.w - cap);
        to = vulkui_clamp(to, cap, l->r.w - cap);
        if (to - from < 0.01f)
                to = from + 0.01f;
        waves = waves && l->wave > 0.01f;
        step = waves ? fmaxf(l->length / 24, l->r.w / (MAX_POINTS - 2)) :
                       to - from;
        n = 1 + (size_t)ceilf((to - from) / step);
        for (i = 0; i < n; ++i) {
                float x = fminf(from + step * (float)i, to);

                points[2 * i] = l->r.x + x;
                points[2 * i + 1] = y + (waves ? wave(l, x) : 0);
        }
        vulkui_stroke(l->ui, points, n, l->look.thickness, true, color);
}

static void line_value(VulkUI *ui, VulkUIID id, const Line *l, float value)
{
        float cap = l->look.thickness / 2, gap, head, stop, track;

        value = vulkui_clamp(vulkui_spring(ui, id, PART_SIZE, value,
                                           VULKUI_SPRING_FLAT_SLOW),
                             0, 1);
        head = value * l->r.w;
        gap = fminf(head, vulkui_dp_exact(ui, 4) + 2 * cap);
        track = head + gap;
        if (track <= l->r.w - cap)
                bar(l, track, l->r.w, l->look.track, false);
        if (value > 0)
                bar(l, 0, head, l->look.color, true);
        stop = fminf(l->look.thickness, vulkui_dp_exact(ui, 4)) / 2;
        vulkui_draw_circle(ui, l->r.x + l->r.w - fmaxf(cap, stop),
                           l->r.y + l->r.h / 2, stop, l->look.color);
}

/* where an end of one of the two lines is, 1750 ms again and again */
static float runner(float ms, float delay, float duration)
{
        return bezier(0.3f, 0, 0.8f, 0.15f,
                      vulkui_clamp((ms - delay) / duration, 0, 1));
}

static void line_running(VulkUI *ui, VulkUIID id, const Line *l)
{
        float ms = 1750 * m3_phase(ui, id, 0, 1.75f), w = l->r.w;
        float cap = l->look.thickness / 2,
              gap = vulkui_dp_exact(ui, 4) + 2 * cap;
        float head[2] = { runner(ms, 0, 1000) * w, runner(ms, 650, 850) * w };
        float tail[2] = { runner(ms, 250, 1000) * w, runner(ms, 900, 850) * w };
        float end = w;
        int i;

        for (i = 0; i < 2; ++i) {
                float space = i == 0 ? fminf(gap, head[0]) : gap;

                if (head[i] - tail[i] <= 0)
                        continue;
                if (end > head[i] + space)
                        bar(l, head[i] + space, end, l->look.track, false);
                bar(l, tail[i], head[i], l->look.color, true);
                end = tail[i] - gap;
        }
        if (end > cap)
                bar(l, 0, end, l->look.track, false);
}

void m3_linear_progress(VulkUI *ui, VulkUIID id, VulkUIRect r, float value,
                        const M3Progress *o)
{
        Line l = { .ui = ui };
        float speed = 1; /* waves per second */

        o = o ? o : &plain;
        l.look = look_of(ui, o);
        l.r = m3_natural(r, vulkui_dp(ui, 240),
                         vulkui_dp(ui, o->wavy ? 10 : 4));
        if (!o->wavy)
                l.look.thickness = floorf(l.look.thickness + 0.5f);
        l.length = vulkui_dp_exact(ui, value < 0 ? 20 : 40);
        if (o->wavy) {
                l.wave = (l.r.h - l.look.thickness) / 2;
                if (value >= 0)
                        l.wave *= amplitude(ui, id, value);
                if (l.wave > 0)
                        l.shift = l.length * m3_phase(ui, id, 1, 1 / speed);
        }
        if (value < 0)
                line_running(ui, id, &l);
        else
                line_value(ui, id, &l, value);
}

/* ---- in a circle ---- */

/* The outline of a star with round corners: how far it is from the center, 1
 * at the tips. The corners of RoundedPolygon.star() with this many sides touch
 * each other, so it is made only of arcs. */
static float star(int n, float angle)
{
        float half = VULKUI_PI / (float)n, inner = 0.75f, t, d, r, tip;
        float a, b, side, tip_half, inner_half, scale;

        t = fabsf(remainderf(angle, 2 * half)); /* from a tip */
        a = 1 - inner * cosf(half);
        b = inner * sinf(half);
        side = hypotf(a, b);
        tip_half = atan2f(b, a);
        inner_half = tip_half + half;
        /* how much of the side each corner wants */
        scale = 0.35f / tanf(tip_half) + 0.5f / tanf(inner_half);
        scale = fminf(1, side / scale);
        r = 0.35f * scale;
        d = 1 - r / sinf(tip_half);
        tip = d + r;
        /* where the first arc ends */
        a = 1 - r / tanf(tip_half) * cosf(tip_half);
        b = r / tanf(tip_half) * sinf(tip_half);
        if (t <= atan2f(b, a))
                return (d * cosf(t) +
                        sqrtf(fmaxf(0, r * r - powf(d * sinf(t), 2)))) /
                       tip;
        t = half - t;
        r = 0.5f * scale;
        d = inner + r / sinf(inner_half);
        if (d * sinf(t) >= r)
                return a / cosf(half - t) / tip;
        return (d * cosf(t) - sqrtf(r * r - powf(d * sinf(t), 2))) / tip;
}

/* Compose makes the circle and the star as large as the space with the box of
 * the control points of their curves, that is larger than they are. Half of
 * that box for a circle made of n arcs, with one in the middle of angle 0. */
static float circle_box(int n)
{
        float half = VULKUI_PI / (float)n, k = 4 * tanf(half / 2) / 3;
        float x[2] = { -1, 1 }, y = 1;
        int i;

        for (i = 0; i < n; ++i) {
                float a = 2 * half * (float)i - half, b = a + 2 * half;
                float px = cosf(a) - k * sinf(a), py = sinf(a) + k * cosf(a);
                float qx = cosf(b) + k * sinf(b), qy = sinf(b) - k * cosf(b);

                x[0] = fminf(x[0], fminf(px, qx));
                x[1] = fmaxf(x[1], fmaxf(px, qx));
                y = fmaxf(y, fmaxf(py, qy));
        }
        return fmaxf((x[1] - x[0]) / 2, y);
}

typedef struct Ring {
        VulkUI *ui;
        float x, y, radius, thickness;
        int sides; /* waves around it */
        float wave, shift; /* from 0 to 1 */
} Ring;

/* angles in radians from the top */
static void ring(const Ring *g, float from, float sweep, VulkUIColor color,
                 bool waves)
{
        float points[2 * MAX_POINTS];
        size_t n, i;

        if (sweep <= 0)
                return;
        if (!waves || g->wave <= 0) {
                vulkui_draw_arc(g->ui, g->x, g->y, g->radius, g->thickness,
                                from - TURN / 4, sweep, color);
                return;
        }
        n = 2 + (size_t)(sweep / TURN * (float)g->sides * 24);
        n = n < MAX_POINTS ? n : MAX_POINTS;
        for (i = 0; i < n; ++i) {
                float a = from + sweep * (float)i / (float)(n - 1);
                float r = star(g->sides, a + g->shift * TURN);

                r = g->radius * vulkui_lerp(1, r, g->wave);
                points[2 * i] = g->x + sinf(a) * r;
                points[2 * i + 1] = g->y - cosf(a) * r;
        }
        vulkui_stroke(g->ui, points, n, g->thickness, true, color);
}

static float turns(float ms) /* the jumps of the indeterminate one */
{
        float n = floorf(ms / 1500);

        return n + vulkui_clamp((ms - n * 1500) / 300, 0, 1);
}

void m3_circular_progress(VulkUI *ui, VulkUIID id, VulkUIRect r, float value,
                          const M3Progress *o)
{
        Ring g = { .ui = ui };
        Look l;
        float size, gap, gap_radius, sweep, start = 0;

        o = o ? o : &plain;
        l = look_of(ui, o);
        size = vulkui_dp(ui, o->wavy ? 48 : 40);
        r = m3_natural(r, size, size);
        size = fminf(r.w, r.h);
        g.x = r.x + r.w / 2;
        g.y = r.y + r.h / 2;
        g.radius = (size - l.thickness) / 2;
        gap_radius = g.radius;
        g.thickness = l.thickness;
        if (!o->wavy) /* as far as they are in the outer circle */
                gap_radius = size / 2;
        if (o->wavy) {
                g.sides =
                        (int)roundf(TURN * g.radius / vulkui_dp_exact(ui, 15));
                g.sides = g.sides < 5 ? 5 : g.sides;
                g.wave = value < 0 ? 1 : amplitude(ui, id, value);
                if (g.wave > 0)
                        g.shift = m3_phase(ui, id, 1, (float)g.sides);
                g.radius /= circle_box(g.sides);
                gap_radius = g.radius;
        }
        if (value < 0) {
                float ms = 6000 * m3_phase(ui, id, 0, 6);

                start = TURN * (3 * ms / 6000 + turns(ms) / 4);
                value = ms < 3000 ? vulkui_lerp(0.1f, 0.87f, ms / 3000) :
                                    vulkui_lerp(0.87f, 0.1f,
                                                bezier(0.2f, 0, 0, 1,
                                                       (ms - 3000) / 3000));
        } else {
                value = vulkui_clamp(vulkui_spring(ui, id, PART_SIZE, value,
                                                   VULKUI_SPRING_FLAT_SLOW),
                                     0, 1);
        }
        sweep = value * TURN;
        gap = fminf(sweep, (vulkui_dp_exact(ui, 4) + l.thickness) / gap_radius);
        ring(&g, start + sweep + gap, TURN - sweep - 2 * gap, l.track, false);
        ring(&g, start, sweep, l.color, true);
}
