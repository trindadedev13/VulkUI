/* SPDX-License-Identifier: GPL-3.0-only */
/* What is not a rounded rectangle becomes triangles, with a border of one pixel
 * that fades out to make the edges smooth. */
#include <math.h>

#include "internal.h"

#define CAP_STEPS 8 /* of the round end of a line */

typedef struct Vec {
        float x, y;
} Vec;

/* direction from a to b */
static Vec direction(Vec a, Vec b)
{
        float x = b.x - a.x, y = b.y - a.y, d = sqrtf(x * x + y * y);
        Vec o = { 1, 0 };

        if (d > 1e-6f) {
                o.x = x / d;
                o.y = y / d;
        }
        return o;
}

/* What has to be added to a point to move both of its sides by 1, to the left
 * of the way from a to b to c. */
static Vec side(Vec a, Vec b, Vec c)
{
        Vec d0 = direction(a, b), d1 = direction(b, c);
        Vec n = { d0.y + d1.y, -d0.x - d1.x };
        float k = 1 + d0.x * d1.x + d0.y * d1.y;

        k = 1 / fmaxf(k, 0.15f); /* sharp corners do not go too far */
        n.x *= k;
        n.y *= k;
        return n;
}

static Vec point(const float *points, size_t i)
{
        Vec o = { points[2 * i], points[2 * i + 1] };

        return o;
}

static void triangle(uint32_t **i, uint32_t a, uint32_t b, uint32_t c)
{
        *(*i)++ = a;
        *(*i)++ = b;
        *(*i)++ = c;
}

/* two triangles between a pair of points and the next pair */
static void band(uint32_t **i, uint32_t a, uint32_t b, uint32_t c, uint32_t d)
{
        triangle(i, a, b, c);
        triangle(i, c, b, d);
}

void vulkui_fill(VulkUI *ui, const float *points, size_t n, float cx, float cy,
                 VulkUIColor color)
{
        VulkUIVertex *v;
        uint32_t *index, base;
        float area = 0, out;
        size_t i;

        if (n < 3 || !vulkui_mesh(ui, 1 + 2 * n, 9 * n, &v, &index, &base))
                return;
        for (i = 0; i < n; ++i) {
                Vec a = point(points, i), b = point(points, (i + 1) % n);

                area += a.x * b.y - b.x * a.y;
        }
        out = area > 0 ? 0.5f : -0.5f; /* which side is outside */
        vulkui_mesh_vertex(v++, cx, cy, 1, color);
        for (i = 0; i < n; ++i) {
                Vec p = point(points, i);
                Vec s = side(point(points, (i + n - 1) % n), p,
                             point(points, (i + 1) % n));
                uint32_t here = base + 1 + 2 * (uint32_t)i;
                uint32_t next = base + 1 + 2 * (uint32_t)((i + 1) % n);

                vulkui_mesh_vertex(v++, p.x - s.x * out, p.y - s.y * out, 1,
                                   color);
                vulkui_mesh_vertex(v++, p.x + s.x * out, p.y + s.y * out, 0,
                                   color);
                triangle(&index, base, here, next);
                band(&index, here, here + 1, next, next + 1);
        }
}

/* half of a circle, from one side of the line to the other */
static void round_end(VulkUI *ui, Vec p, Vec away, float inner, float outer,
                      float cover, VulkUIColor color)
{
        VulkUIVertex *v;
        uint32_t *index, base;
        float start = atan2f(away.y, away.x) - VULKUI_PI / 2;
        uint32_t i;

        if (!vulkui_mesh(ui, 1 + 2 * (CAP_STEPS + 1), 9 * CAP_STEPS, &v, &index,
                         &base))
                return;
        vulkui_mesh_vertex(v++, p.x, p.y, cover, color);
        for (i = 0; i <= CAP_STEPS; ++i) {
                float a = start + VULKUI_PI * (float)i / CAP_STEPS;
                uint32_t here = base + 1 + 2 * i;

                vulkui_mesh_vertex(v++, p.x + cosf(a) * inner,
                                   p.y + sinf(a) * inner, cover, color);
                vulkui_mesh_vertex(v++, p.x + cosf(a) * outer,
                                   p.y + sinf(a) * outer, 0, color);
                if (i == CAP_STEPS)
                        break;
                triangle(&index, base, here, here + 2);
                band(&index, here, here + 1, here + 2, here + 3);
        }
}

/* the smooth edge of an end that is not round */
static void flat_end(VulkUI *ui, Vec p, Vec away, float inner, float cover,
                     VulkUIColor color)
{
        VulkUIVertex *v;
        uint32_t *index, base;
        Vec s = { away.y * inner, -away.x * inner };

        if (!vulkui_mesh(ui, 4, 6, &v, &index, &base))
                return;
        vulkui_mesh_vertex(v++, p.x + s.x, p.y + s.y, cover, color);
        vulkui_mesh_vertex(v++, p.x + s.x + away.x, p.y + s.y + away.y, 0,
                           color);
        vulkui_mesh_vertex(v++, p.x - s.x, p.y - s.y, cover, color);
        vulkui_mesh_vertex(v++, p.x - s.x + away.x, p.y - s.y + away.y, 0,
                           color);
        band(&index, base, base + 1, base + 2, base + 3);
}

void vulkui_stroke(VulkUI *ui, const float *points, size_t n, float thickness,
                   bool round_ends, VulkUIColor color)
{
        float inner = fmaxf(thickness / 2 - 0.5f, 0);
        float outer = thickness / 2 + 0.5f, cover = fminf(thickness, 1);
        VulkUIVertex *v;
        uint32_t *index, base;
        Vec first, last;
        size_t i;

        if (n < 2 || !vulkui_mesh(ui, 4 * n, 18 * (n - 1), &v, &index, &base))
                return;
        for (i = 0; i < n; ++i) {
                Vec p = point(points, i);
                Vec a = i > 0 ? point(points, i - 1) : p;
                Vec b = i + 1 < n ? point(points, i + 1) : p, s;
                uint32_t here = base + 4 * (uint32_t)i;

                if (i == 0) /* straight at the ends */
                        a.x = 2 * p.x - b.x, a.y = 2 * p.y - b.y;
                if (i + 1 == n)
                        b.x = 2 * p.x - a.x, b.y = 2 * p.y - a.y;
                s = side(a, p, b);
                vulkui_mesh_vertex(v++, p.x + s.x * outer, p.y + s.y * outer, 0,
                                   color);
                vulkui_mesh_vertex(v++, p.x + s.x * inner, p.y + s.y * inner,
                                   cover, color);
                vulkui_mesh_vertex(v++, p.x - s.x * inner, p.y - s.y * inner,
                                   cover, color);
                vulkui_mesh_vertex(v++, p.x - s.x * outer, p.y - s.y * outer, 0,
                                   color);
                if (i + 1 == n)
                        break;
                band(&index, here, here + 1, here + 4, here + 5);
                band(&index, here + 1, here + 2, here + 5, here + 6);
                band(&index, here + 2, here + 3, here + 6, here + 7);
        }
        first = direction(point(points, 1), point(points, 0));
        last = direction(point(points, n - 2), point(points, n - 1));
        if (round_ends) {
                round_end(ui, point(points, 0), first, inner, outer, cover,
                          color);
                round_end(ui, point(points, n - 1), last, inner, outer, cover,
                          color);
        } else {
                flat_end(ui, point(points, 0), first, inner, cover, color);
                flat_end(ui, point(points, n - 1), last, inner, cover, color);
        }
}

void vulkui_draw_line(VulkUI *ui, const float *points, size_t n,
                      float thickness, VulkUIColor color)
{
        vulkui_stroke(ui, points, n, thickness, true, color);
}
