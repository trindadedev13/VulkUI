/* SPDX-License-Identifier: GPL-3.0-only AND Apache-2.0 */
/* The shapes of Material 3 Expressive, and how one turns into another.
 *
 * Port to C of what is needed from androidx.graphics.shapes and from
 * MaterialShapes of Compose Material 3 (Copyright 2022-2025 The Android Open
 * Source Project, Apache License 2.0, see LICENSE-APACHE).
 *
 * A shape is a polygon with round corners: each corner is an arc of a circle
 * between two curves that join it with the sides. To turn one into another,
 * the corners that are close to each other are matched; that gives, for each
 * angle around the center of the first one, an angle around the second. Then
 * both outlines are cut at the same places, and the pieces are interpolated. */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "internal.h"

#define EPSILON 1e-4f
#define ANGLE_EPSILON 1e-6f
#define TWO_PI (2 * VULKUI_PI)
#define MAX_MORPHS 24

typedef struct Vec {
        float x, y;
} Vec;

typedef struct Cubic {
        Vec a, b, c, d; /* the ends are a and d */
} Cubic;

typedef struct Corner {
        int first, count; /* its curves; the side is right after them */
        bool convex;
} Corner;

typedef struct Polygon {
        Cubic *cubics;
        int count;
        Corner *corners;
        int corner_count;
        Vec center;
        float fit; /* how much of the circle around it it fills */
} Polygon;

typedef struct Morph {
        VulkUIShape from, to;
        Cubic *a, *b; /* pairs */
        int count;
        uint32_t used;
} Morph;

struct VulkUIShapes {
        Polygon polygons[VULKUI_SHAPE_COUNT];
        Morph morphs[MAX_MORPHS];
        uint32_t clock;
};

/* ---- definitions ---- */

/* a corner: position, radius, and how much of the sides the curve takes */
typedef struct Round {
        float x, y, radius, smoothing;
} Round;

typedef struct Definition {
        const Round *points;
        int count, reps;
        bool mirrored;
} Definition;

#define POINTS(name, ...) static const Round name[] = { __VA_ARGS__ }

/* clang-format off */
POINTS(slanted, { .926f, .970f, .189f, .811f }, { -.021f, .967f, .187f, .057f });
POINTS(fan, { 1.004f, 1, .148f, .417f }, { 0, 1, .151f, 0 },
       { 0, -.003f, .148f, 0 }, { .978f, .020f, .803f, 0 });
POINTS(arrow, { .5f, .892f, .313f, 0 }, { -.216f, 1.05f, .207f, 0 },
       { .499f, -.16f, .215f, 1 }, { 1.225f, 1.06f, .211f, 0 });
POINTS(pill, { .961f, .039f, .426f, 0 }, { 1.001f, .428f, 0, 0 },
       { 1, .609f, 1, 0 });
POINTS(diamond, { .5f, 1.096f, .151f, .524f }, { .04f, .5f, .159f, 0 });
POINTS(clam_shell, { .171f, .841f, .159f, 0 }, { -.02f, .5f, .14f, 0 },
       { .17f, .159f, .159f, 0 });
POINTS(pentagon, { .5f, -.009f, .172f, 0 }, { 1.03f, .365f, .164f, 0 },
       { .828f, .97f, .169f, 0 });
POINTS(gem, { .499f, 1.023f, .241f, .778f }, { -.005f, .792f, .208f, 0 },
       { .073f, .258f, .228f, 0 }, { .433f, 0, .491f, 0 });
POINTS(very_sunny, { .5f, 1.08f, .085f, 0 }, { .358f, .843f, .085f, 0 });
POINTS(cookie_4, { 1.237f, 1.236f, .258f, 0 }, { .5f, .918f, .233f, 0 });
POINTS(cookie_6, { .723f, .884f, .394f, 0 }, { .5f, 1.099f, .398f, 0 });
POINTS(ghostish, { .5f, 0, 1, 0 }, { 1, 0, 1, 0 }, { 1, 1.14f, .254f, .106f },
       { .575f, .906f, .253f, 0 });
POINTS(clover_4, { .5f, .074f, 0, 0 }, { .725f, -.099f, .476f, 0 });
POINTS(clover_8, { .5f, .036f, 0, 0 }, { .758f, -.101f, .209f, 0 });
POINTS(burst, { .5f, -.006f, .006f, 0 }, { .592f, .158f, .006f, 0 });
POINTS(soft_burst, { .193f, .277f, .053f, 0 }, { .176f, .055f, .053f, 0 });
POINTS(boom, { .457f, .296f, .007f, 0 }, { .5f, -.051f, .007f, 0 });
POINTS(soft_boom, { .733f, .454f, 0, 0 }, { .839f, .437f, .532f, 0 },
       { .949f, .449f, .439f, 1 }, { .998f, .478f, .174f, 0 });
POINTS(flower, { .37f, .187f, 0, 0 }, { .416f, .049f, .381f, 0 },
       { .479f, .001f, .095f, 0 });
POINTS(puffy, { .5f, .053f, 0, 0 }, { .545f, -.04f, .405f, 0 },
       { .67f, -.035f, .426f, 0 }, { .717f, .066f, .574f, 0 },
       { .722f, .128f, 0, 0 }, { .777f, .002f, .36f, 0 },
       { .914f, .149f, .66f, 0 }, { .926f, .289f, .66f, 0 },
       { .881f, .346f, 0, 0 }, { .94f, .344f, .126f, 0 },
       { 1.003f, .437f, .255f, 0 });
POINTS(puffy_diamond, { .87f, .13f, .146f, 0 }, { .818f, .357f, 0, 0 },
       { 1, .332f, .853f, 0 });
POINTS(pixel_circle, { .5f, 0, 0, 0 }, { .704f, 0, 0, 0 },
       { .704f, .065f, 0, 0 }, { .843f, .065f, 0, 0 }, { .843f, .148f, 0, 0 },
       { .926f, .148f, 0, 0 }, { .926f, .296f, 0, 0 }, { 1, .296f, 0, 0 });
POINTS(pixel_triangle, { .11f, .5f, 0, 0 }, { .113f, 0, 0, 0 },
       { .287f, 0, 0, 0 }, { .287f, .087f, 0, 0 }, { .421f, .087f, 0, 0 },
       { .421f, .17f, 0, 0 }, { .56f, .17f, 0, 0 }, { .56f, .265f, 0, 0 },
       { .674f, .265f, 0, 0 }, { .675f, .344f, 0, 0 }, { .789f, .344f, 0, 0 },
       { .789f, .439f, 0, 0 }, { .888f, .439f, 0, 0 });
POINTS(bun, { .796f, .5f, 0, 0 }, { .853f, .518f, 1, 0 },
       { .992f, .631f, 1, 0 }, { .968f, 1, 1, 0 });
POINTS(heart, { .5f, .268f, .016f, 0 }, { .792f, -.066f, .958f, 0 },
       { 1.064f, .276f, 1, 0 }, { .501f, .946f, .129f, 0 });

#define CUSTOM(points, reps, mirrored) \
        { points, sizeof points / sizeof *points, reps, mirrored }

/* the ones that are not here are made in create() */
static const Definition definitions[VULKUI_SHAPE_COUNT] = {
        [VULKUI_SLANTED] = CUSTOM(slanted, 2, false),
        [VULKUI_FAN] = CUSTOM(fan, 1, false),
        [VULKUI_ARROW] = CUSTOM(arrow, 1, false),
        [VULKUI_PILL] = CUSTOM(pill, 2, true),
        [VULKUI_DIAMOND] = CUSTOM(diamond, 2, false),
        [VULKUI_CLAM_SHELL] = CUSTOM(clam_shell, 2, false),
        [VULKUI_PENTAGON] = CUSTOM(pentagon, 1, true),
        [VULKUI_GEM] = CUSTOM(gem, 1, true),
        [VULKUI_VERY_SUNNY] = CUSTOM(very_sunny, 8, false),
        [VULKUI_COOKIE_4] = CUSTOM(cookie_4, 4, false),
        [VULKUI_COOKIE_6] = CUSTOM(cookie_6, 6, false),
        [VULKUI_GHOSTISH] = CUSTOM(ghostish, 1, true),
        [VULKUI_CLOVER_4] = CUSTOM(clover_4, 4, true),
        [VULKUI_CLOVER_8] = CUSTOM(clover_8, 8, false),
        [VULKUI_BURST] = CUSTOM(burst, 12, false),
        [VULKUI_SOFT_BURST] = CUSTOM(soft_burst, 10, false),
        [VULKUI_BOOM] = CUSTOM(boom, 15, false),
        [VULKUI_SOFT_BOOM] = CUSTOM(soft_boom, 16, true),
        [VULKUI_FLOWER] = CUSTOM(flower, 8, true),
        [VULKUI_PUFFY] = CUSTOM(puffy, 2, true),
        [VULKUI_PUFFY_DIAMOND] = CUSTOM(puffy_diamond, 4, true),
        [VULKUI_PIXEL_CIRCLE] = CUSTOM(pixel_circle, 2, true),
        [VULKUI_PIXEL_TRIANGLE] = CUSTOM(pixel_triangle, 1, true),
        [VULKUI_BUN] = CUSTOM(bun, 2, true),
        [VULKUI_HEART] = CUSTOM(heart, 1, true)
};
/* clang-format on */

/* ---- vectors and curves ---- */

static Vec vec(float x, float y)
{
        Vec o = { x, y };

        return o;
}

static Vec add(Vec a, Vec b, float k) /* a + b * k */
{
        return vec(a.x + b.x * k, a.y + b.y * k);
}

static float dot(Vec a, Vec b)
{
        return a.x * b.x + a.y * b.y;
}

static float length(Vec a)
{
        return sqrtf(dot(a, a));
}

static Vec unit(Vec a)
{
        float d = length(a);

        return d > 0 ? vec(a.x / d, a.y / d) : a;
}

static Vec turned(Vec a)
{
        return vec(-a.y, a.x);
}

static Vec mix(Vec a, Vec b, float t)
{
        return vec(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t);
}

static Cubic straight(Vec a, Vec b)
{
        Cubic o = { a, mix(a, b, 1 / 3.f), mix(a, b, 2 / 3.f), b };

        return o;
}

static Vec at(const Cubic *c, float t)
{
        float u = 1 - t;
        float a = u * u * u, b = 3 * t * u * u, d = 3 * t * t * u;
        Vec o = { c->a.x * a + c->b.x * b + c->c.x * d + c->d.x * t * t * t,
                  c->a.y * a + c->b.y * b + c->c.y * d + c->d.y * t * t * t };

        return o;
}

static void split(const Cubic *c, float t, Cubic *first, Cubic *second)
{
        Vec ab = mix(c->a, c->b, t), bc = mix(c->b, c->c, t);
        Vec cd = mix(c->c, c->d, t), abc = mix(ab, bc, t), bcd = mix(bc, cd, t);
        Vec middle = mix(abc, bcd, t);
        Cubic one = { c->a, ab, abc, middle }, two = { middle, bcd, cd, c->d };

        *first = one;
        *second = two;
}

static Cubic circle_arc(Vec center, Vec from, Vec to)
{
        Vec d0 = unit(add(from, center, -1)), d1 = unit(add(to, center, -1));
        Vec r0 = turned(d0), r1 = turned(d1);
        float cosine = dot(d0, d1), k;
        Cubic o;

        if (cosine > 0.999f)
                return straight(from, to);
        k = length(add(from, center, -1)) * 4 / 3 *
            (sqrtf(2 * (1 - cosine)) - sqrtf(1 - cosine * cosine)) /
            (1 - cosine);
        if (dot(r0, add(to, center, -1)) < 0)
                k = -k;
        o.a = from;
        o.b = add(from, r0, k);
        o.c = add(to, r1, -k);
        o.d = to;
        return o;
}

/* ---- round corners ---- */

typedef struct Rounded {
        Vec p0, p1, p2, d1, d2;
        float radius, smoothing;
        float round_cut, cut; /* what it would take from its sides */
} Rounded;

static Rounded rounded(Vec p0, Vec p1, Vec p2, float radius, float smoothing)
{
        Rounded o = { .p0 = p0, .p1 = p1, .p2 = p2 };
        Vec v1 = add(p0, p1, -1), v2 = add(p2, p1, -1);
        float cosine, sine;

        if (length(v1) <= 0 || length(v2) <= 0)
                return o;
        o.d1 = unit(v1);
        o.d2 = unit(v2);
        o.radius = radius;
        o.smoothing = smoothing;
        cosine = dot(o.d1, o.d2);
        sine = sqrtf(fmaxf(0, 1 - cosine * cosine));
        if (sine > 1e-3f)
                o.round_cut = radius * (cosine + 1) / sine;
        o.cut = (1 + smoothing) * o.round_cut;
        return o;
}

static float allowed_smoothing(const Rounded *r, float allowed)
{
        if (allowed > r->cut)
                return r->smoothing;
        if (allowed > r->round_cut)
                return r->smoothing * (allowed - r->round_cut) /
                       (r->cut - r->round_cut);
        return 0;
}

static Vec crossing(Vec p0, Vec d0, Vec p1, Vec d1, Vec otherwise)
{
        Vec r = turned(d1);
        float den = dot(d0, r), num = dot(add(p1, p0, -1), r);

        if (fabsf(den) < EPSILON || fabsf(den) < EPSILON * fabsf(num))
                return otherwise;
        return add(p0, d0, num / den);
}

/* from a side to the circle of the corner */
static Cubic flank(const Rounded *r, float cut, float smoothing, Vec side,
                   Vec here, Vec there, Vec center, float radius)
{
        Vec d = unit(add(side, r->p1, -1)), p, tangent;
        Cubic o;

        o.a = add(r->p1, d, cut * (1 + smoothing));
        p = mix(here, mix(here, there, 0.5f), smoothing);
        o.d = add(center, unit(add(p, center, -1)), radius);
        tangent = turned(add(o.d, center, -1));
        o.c = crossing(side, d, o.d, tangent, here);
        o.b = vec((o.a.x + 2 * o.c.x) / 3, (o.a.y + 2 * o.c.y) / 3);
        return o;
}

/* returns how many curves it made: 3, or 1 without length */
static int corner_cubics(const Rounded *r, float allowed0, float allowed1,
                         Cubic *out)
{
        float allowed = fminf(allowed0, allowed1), cut, radius;
        Vec center, here, there;
        Cubic first, last;

        if (r->round_cut < EPSILON || allowed < EPSILON ||
            r->radius < EPSILON) {
                out[0] = straight(r->p1, r->p1);
                return 1;
        }
        cut = fminf(allowed, r->round_cut);
        radius = r->radius * cut / r->round_cut;
        center = add(r->p1, unit(add(r->d1, r->d2, 1)),
                     sqrtf(radius * radius + cut * cut));
        here = add(r->p1, r->d1, cut);
        there = add(r->p1, r->d2, cut);
        first = flank(r, cut, allowed_smoothing(r, allowed0), r->p0, here,
                      there, center, radius);
        last = flank(r, cut, allowed_smoothing(r, allowed1), r->p2, there, here,
                     center, radius);
        out[0] = first;
        out[1] = circle_arc(center, first.d, last.d);
        out[2].a = last.d;
        out[2].b = last.c;
        out[2].c = last.b;
        out[2].d = last.a;
        return 3;
}

/* What each side gives to the corners at its ends: all they want, if it fits. */
static void share_side(const Rounded *a, const Rounded *b, float *round_ratio,
                       float *cut_ratio)
{
        float round_cut = a->round_cut + b->round_cut, cut = a->cut + b->cut;
        float size = length(add(b->p1, a->p1, -1));

        *round_ratio = *cut_ratio = 1;
        if (round_cut > size) {
                *round_ratio = size / round_cut;
                *cut_ratio = 0;
        } else if (cut > size) {
                *cut_ratio = (size - round_cut) / (cut - round_cut);
        }
}

static bool build(Polygon *p, const Round *points, int n, Vec center)
{
        Rounded *corners = calloc((size_t)n, sizeof *corners);
        int i;

        p->center = center;
        p->cubics = calloc((size_t)n * 4, sizeof *p->cubics);
        p->corners = calloc((size_t)n, sizeof *p->corners);
        if (!corners || !p->cubics || !p->corners) {
                free(corners);
                return false;
        }
        for (i = 0; i < n; ++i) {
                const Round *before = &points[(i + n - 1) % n];
                const Round *here = &points[i], *after = &points[(i + 1) % n];

                corners[i] = rounded(vec(before->x, before->y),
                                     vec(here->x, here->y),
                                     vec(after->x, after->y), here->radius,
                                     here->smoothing);
        }
        for (i = 0; i < n; ++i) {
                const Rounded *r = &corners[i];
                Corner *c = &p->corners[i];
                Vec in = add(r->p1, r->p0, -1), out = add(r->p2, r->p1, -1);
                float allowed[2];
                int k, made;

                for (k = 0; k < 2; ++k) {
                        float a, b;

                        share_side(&corners[(i + n - 1 + k) % n],
                                   &corners[(i + k) % n], &a, &b);
                        allowed[k] =
                                r->round_cut * a + (r->cut - r->round_cut) * b;
                }
                made = corner_cubics(r, allowed[0], allowed[1],
                                     p->cubics + p->count);
                c->first = p->count;
                c->count = made;
                c->convex = in.x * out.y - in.y * out.x > 0;
                p->count += made + 1; /* and the side after it */
        }
        p->corner_count = n;
        for (i = 0; i < n; ++i) {
                const Corner *a = &p->corners[i], *b = &p->corners[(i + 1) % n];
                int side = a->first + a->count;

                p->cubics[side] =
                        straight(p->cubics[side - 1].d, p->cubics[b->first].a);
        }
        free(corners);
        return true;
}

/* turns around 0, after making it narrower */
static void transform(Polygon *p, float degrees, float sx, float sy, Vec move)
{
        float a = degrees * VULKUI_PI / 180, c = cosf(a), s = sinf(a);
        Vec *v = (Vec *)p->cubics;
        int i, n = p->count * 4;

        for (i = 0; i <= n; ++i) {
                Vec *q = i < n ? &v[i] : &p->center;
                float x = q->x * sx, y = q->y * sy;

                q->x = x * c - y * s + move.x;
                q->y = x * s + y * c + move.y;
        }
}

static void bounds(const Cubic *c, Vec *min, Vec *max)
{
        const Vec *v = &c->a;
        int i, n = length(add(c->d, c->a, -1)) < EPSILON ? 1 : 4;

        for (i = 0; i < n; ++i) {
                min->x = fminf(min->x, v[i].x);
                min->y = fminf(min->y, v[i].y);
                max->x = fmaxf(max->x, v[i].x);
                max->y = fmaxf(max->y, v[i].y);
        }
}

/* from 0 to 1, with the smaller side in the middle */
static void normalize(Polygon *p)
{
        Vec min = { 1e9f, 1e9f }, max = { -1e9f, -1e9f }, move;
        float side, far = 0;
        int i;

        for (i = 0; i < p->count; ++i) {
                if (i == 1 && p->corners[0].count == 3) {
                        Cubic halves[2];

                        split(&p->cubics[i], 0.5f, &halves[0], &halves[1]);
                        bounds(&halves[0], &min, &max);
                        bounds(&halves[1], &min, &max);
                } else {
                        bounds(&p->cubics[i], &min, &max);
                }
        }
        side = fmaxf(max.x - min.x, max.y - min.y);
        move.x = ((side - max.x + min.x) / 2 - min.x) / side;
        move.y = ((side - max.y + min.y) / 2 - min.y) / side;
        transform(p, 0, 1 / side, 1 / side, move);
        for (i = 0; i < p->count; ++i) {
                Vec half = at(&p->cubics[i], 0.5f);

                far = fmaxf(far, length(add(p->cubics[i].a, p->center, -1)));
                far = fmaxf(far, length(add(half, p->center, -1)));
        }
        p->fit = far > 0 ? 0.5f / far : 1;
}

/* regular ones, or stars if inner is not 0 */
static bool regular(Polygon *p, int n, float radius, float inner, float round)
{
        Round points[32];
        int i, count = inner > 0 ? 2 * n : n;

        for (i = 0; i < count; ++i) {
                float a = TWO_PI * (float)i / (float)count;
                float r = inner > 0 && i % 2 ? inner : radius;
                Round q = { cosf(a) * r, sinf(a) * r, round, 0 };

                points[i] = q;
        }
        return build(p, points, count, vec(0, 0));
}

static bool rectangle(Polygon *p, float w, float h, float bottom, float top)
{
        const Round points[4] = { { w / 2, h / 2, bottom, 0 },
                                  { -w / 2, h / 2, bottom, 0 },
                                  { -w / 2, -h / 2, top, 0 },
                                  { w / 2, -h / 2, top, 0 } };

        return build(p, points, 4, vec(0, 0));
}

/* the same corners many times around the center */
static bool repeated(Polygon *p, const Definition *d)
{
        int times = d->mirrored ? d->reps * 2 : d->reps, n = 0, t, k;
        float part = TWO_PI / (float)times, first;
        Round *points = calloc((size_t)(times * d->count), sizeof *points);
        bool ok;

        if (!points)
                return false;
        first = atan2f(d->points[0].y - 0.5f, d->points[0].x - 0.5f);
        for (t = 0; t < times; ++t) {
                bool back = d->mirrored && t % 2 == 1;

                for (k = 0; k < d->count; ++k) {
                        int i = back ? d->count - 1 - k : k;
                        Round q = d->points[i];
                        float x = q.x - 0.5f, y = q.y - 0.5f;
                        float a = atan2f(y, x), r = sqrtf(x * x + y * y);

                        if (back && i == 0)
                                continue; /* the next one begins with it */
                        a = part * (float)t + (back ? part - a + 2 * first : a);
                        q.x = 0.5f + cosf(a) * r;
                        q.y = 0.5f + sinf(a) * r;
                        points[n++] = q;
                }
        }
        ok = build(p, points, n, vec(0.5f, 0.5f));
        free(points);
        return ok;
}

static bool create(Polygon *p, VulkUIShape shape)
{
        static const Round arch[4] = { { 1, 0, 1, 0 },
                                       { 0, 1, 1, 0 },
                                       { -1, 0, 0.2f, 0 },
                                       { 0, -1, 0.2f, 0 } };
        float turn = 0, flat = 1;
        bool ok;

        switch (shape) {
        case VULKUI_CIRCLE:
                ok = regular(p, 10, 1 / cosf(VULKUI_PI / 10), 0, 1);
                break;
        case VULKUI_SQUARE:
                ok = rectangle(p, 1, 1, 0.3f, 0.3f);
                break;
        case VULKUI_ARCH:
                ok = build(p, arch, 4, vec(0, 0));
                turn = -135;
                break;
        case VULKUI_SEMI_CIRCLE:
                ok = rectangle(p, 1.6f, 1, 0.2f, 1);
                break;
        case VULKUI_OVAL:
                ok = regular(p, 8, 1 / cosf(VULKUI_PI / 8), 0, 1);
                turn = -45;
                flat = 0.64f;
                break;
        case VULKUI_TRIANGLE:
                ok = regular(p, 3, 1, 0, 0.2f);
                turn = -90;
                break;
        case VULKUI_SUNNY:
                ok = regular(p, 8, 1, 0.8f, 0.15f);
                break;
        case VULKUI_COOKIE_7:
                ok = regular(p, 7, 1, 0.75f, 0.5f);
                turn = -90;
                break;
        case VULKUI_COOKIE_9:
                ok = regular(p, 9, 1, 0.8f, 0.5f);
                turn = -90;
                break;
        case VULKUI_COOKIE_12:
                ok = regular(p, 12, 1, 0.8f, 0.5f);
                turn = -90;
                break;
        default:
                ok = repeated(p, &definitions[shape]);
                if (shape == VULKUI_PUFFY)
                        flat = 0.742f;
        }
        if (!ok)
                return false;
        transform(p, turn, 1, flat, vec(0, 0));
        normalize(p);
        return true;
}

/* ---- matching two of them ---- */

/* A part of the outline. Everything goes from 0 to 1 around it. */
typedef struct Measured {
        Cubic cubic;
        float start, end, size; /* size: the angle it takes */
} Measured;

typedef struct Outline {
        Measured *parts;
        int count;
        Vec center;
} Outline;

/* where a corner is in both outlines */
typedef struct Match {
        float from, to;
} Match;

static float wrap(float x, float mod)
{
        return fmodf(fmodf(x, mod) + mod, mod);
}

static float angle(Vec p, Vec center)
{
        return fmodf(atan2f(p.y - center.y, p.x - center.x) + TWO_PI, TWO_PI);
}

static float measure(const Cubic *c, Vec center)
{
        float a = wrap(angle(c->d, center) - angle(c->a, center), TWO_PI);

        return a > TWO_PI - EPSILON ? 0 : a;
}

/* cuts a part at a position of the outline */
static void cut(const Outline *o, const Measured *m, float where,
                Measured *first, Measured *second)
{
        float start = angle(m->cubic.a, o->center), a = 0, b = 1, size;
        Measured in = *m;

        where = vulkui_clamp(where, m->start, m->end);
        size = m->size * (where - m->start) / (m->end - m->start);
        while (b - a > 1e-5f) {
                float t1 = (2 * a + b) / 3, t2 = (2 * b + a) / 3;
                float d1 = wrap(angle(at(&in.cubic, t1), o->center) - start,
                                TWO_PI);
                float d2 = wrap(angle(at(&in.cubic, t2), o->center) - start,
                                TWO_PI);

                if (fabsf(d1 - size) < fabsf(d2 - size))
                        b = t2;
                else
                        a = t1;
        }
        split(&in.cubic, (a + b) / 2, &first->cubic, &second->cubic);
        first->start = in.start;
        first->end = second->start = where;
        second->end = in.end;
        first->size = measure(&first->cubic, o->center);
        second->size = measure(&second->cubic, o->center);
}

/* middles: where each corner is */
static bool measure_all(const Polygon *p, Outline *o, float *middles)
{
        float total = 0, *ends = calloc((size_t)p->count + 1, sizeof *ends);
        float start = 0;
        int i;

        /* two more, for when one is cut */
        o->parts = calloc((size_t)p->count + 2, sizeof *o->parts);
        o->center = p->center;
        if (!ends || !o->parts) {
                free(ends);
                return false;
        }
        for (i = 0; i < p->count; ++i)
                ends[i + 1] = total += measure(&p->cubics[i], p->center);
        for (i = 0; i <= p->count; ++i)
                ends[i] /= total;
        for (i = 0; i < p->corner_count; ++i) {
                int c = p->corners[i].first + p->corners[i].count / 2;

                middles[i] = (ends[c] + ends[c + 1]) / 2;
        }
        for (i = 0; i < p->count; ++i) {
                Measured *m = &o->parts[o->count];

                if (ends[i + 1] - ends[i] <= EPSILON)
                        continue;
                m->cubic = p->cubics[i];
                m->start = start;
                m->end = start = ends[i + 1];
                m->size = measure(&m->cubic, p->center);
                ++o->count;
        }
        if (o->count > 0)
                o->parts[o->count - 1].end = 1;
        free(ends);
        return o->count > 0;
}

/* makes the outline start at another position */
static bool shift(Outline *o, float where)
{
        Measured *parts = calloc((size_t)o->count + 2, sizeof *parts), last;
        int i, target = 0, n = o->count;

        if (!parts)
                return false;
        if (where < EPSILON) {
                free(parts);
                return true;
        }
        while (target < n - 1 && where > o->parts[target].end)
                ++target;
        cut(o, &o->parts[target], where, &last, &parts[0]);
        for (i = 1; i < n; ++i)
                parts[i] = o->parts[(target + i) % n];
        parts[n] = last;
        for (i = 0; i <= n; ++i) {
                parts[i].end = i == n ? 1 : wrap(parts[i].end - where, 1);
                parts[i].start = i == 0 ? 0 : parts[i - 1].end;
        }
        free(o->parts);
        o->parts = parts;
        o->count = n + 1;
        return true;
}

static float corner_distance(const Polygon *a, int i, const Polygon *b, int j)
{
        const Corner *c = &a->corners[i], *d = &b->corners[j];
        Vec from = mix(a->cubics[c->first].a,
                       a->cubics[c->first + c->count - 1].d, 0.5f);
        Vec to = mix(b->cubics[d->first].a,
                     b->cubics[d->first + d->count - 1].d, 0.5f);
        Vec v = add(from, to, -1);

        return c->convex == d->convex ? dot(v, v) : 1e30f;
}

/* for each corner of a, which has fewer, the closest one of b, in order */
static void pick(const Polygon *a, const Polygon *b, int *picked)
{
        int m = a->corner_count, n = b->corner_count, first = 0, last, i, j;

        for (j = 1; j < n; ++j)
                if (corner_distance(a, 0, b, j) <
                    corner_distance(a, 0, b, first))
                        first = j;
        picked[0] = last = first;
        for (i = 1; i < m; ++i) {
                int end = first - (m - i), best;

                if (end <= last)
                        end += n;
                best = last + 1;
                for (j = last + 2; j <= end; ++j)
                        if (corner_distance(a, i, b, j % n) <
                            corner_distance(a, i, b, best % n))
                                best = j;
                picked[i] = best % n;
                last = best;
        }
}

/* from a position of an outline to the other one; back: the other way */
static float map(const Match *m, int n, float x, bool back)
{
        int i;

        for (i = 0; i < n; ++i) {
                const Match *a = &m[i], *b = &m[(i + 1) % n];
                float x0 = back ? a->to : a->from, y0 = back ? a->from : a->to;
                float x1 = back ? b->to : b->from, y1 = back ? b->from : b->to;
                bool in = x1 >= x0 ? x >= x0 && x <= x1 : x >= x0 || x <= x1;
                float dx = wrap(x1 - x0, 1), dy = wrap(y1 - y0, 1);

                if (in)
                        return wrap(y0 + dy * (dx < 0.001f ?
                                                       0.5f :
                                                       wrap(x - x0, 1) / dx),
                                    1);
        }
        return x;
}

/* cuts both outlines at the same places */
static bool pair(Morph *out, Outline *o1, Outline *o2, const Match *m, int n,
                 float offset)
{
        size_t max = (size_t)(o1->count + o2->count + 4);
        Measured p1 = o1->parts[0], p2 = o2->parts[0], rest, first;
        int i1 = 1, i2 = 1;

        out->a = calloc(max, sizeof *out->a);
        out->b = calloc(max, sizeof *out->b);
        if (!out->a || !out->b)
                return false;
        while ((size_t)out->count < max) {
                float end1 = i1 == o1->count ? 1 : p1.end;
                float end2 = i2 == o2->count ?
                                     1 :
                                     map(m, n, wrap(p2.end + offset, 1), true);
                float end = fminf(end1, end2);
                bool done1 = false, done2 = false;

                if (end1 > end + ANGLE_EPSILON) {
                        cut(o1, &p1, end, &first, &rest);
                        out->a[out->count] = first.cubic;
                        p1 = rest;
                } else {
                        out->a[out->count] = p1.cubic;
                        done1 = i1 == o1->count;
                        if (!done1)
                                p1 = o1->parts[i1++];
                }
                if (end2 > end + ANGLE_EPSILON) {
                        cut(o2, &p2, wrap(map(m, n, end, false) - offset, 1),
                            &first, &rest);
                        out->b[out->count] = first.cubic;
                        p2 = rest;
                } else {
                        out->b[out->count] = p2.cubic;
                        done2 = i2 == o2->count;
                        if (!done2)
                                p2 = o2->parts[i2++];
                }
                ++out->count;
                if (done1 || done2)
                        break;
        }
        return true;
}

static bool match(Morph *out, const Polygon *a, const Polygon *b)
{
        bool swapped = a->corner_count > b->corner_count, ok = false;
        const Polygon *few = swapped ? b : a, *many = swapped ? a : b;
        size_t n = (size_t)few->corner_count;
        Match *m = calloc(n, sizeof *m);
        int *picked = calloc(n, sizeof *picked), i;
        float *in_few = calloc(n, sizeof *in_few);
        float *in_many = calloc((size_t)many->corner_count, sizeof *in_many);
        Outline o1 = { 0 }, o2 = { 0 };

        if (m && picked && in_few && in_many &&
            measure_all(a, &o1, swapped ? in_many : in_few) &&
            measure_all(b, &o2, swapped ? in_few : in_many)) {
                float offset;

                pick(few, many, picked);
                for (i = 0; i < (int)n; ++i) {
                        m[i].from = swapped ? in_many[picked[i]] : in_few[i];
                        m[i].to = swapped ? in_few[i] : in_many[picked[i]];
                }
                offset = map(m, (int)n, 0, false);
                ok = shift(&o2, offset) &&
                     pair(out, &o1, &o2, m, (int)n, offset);
        }
        free(m);
        free(picked);
        free(in_few);
        free(in_many);
        free(o1.parts);
        free(o2.parts);
        return ok;
}

/* ---- drawing ---- */

static VulkUIShapes *shapes(VulkUI *ui)
{
        if (!ui->shapes)
                ui->shapes = calloc(1, sizeof *ui->shapes);
        return ui->shapes;
}

static const Polygon *polygon(VulkUI *ui, VulkUIShape shape)
{
        VulkUIShapes *s = shapes(ui);
        Polygon *p = s && (unsigned)shape < VULKUI_SHAPE_COUNT ?
                             &s->polygons[shape] :
                             NULL;

        if (!p || (p->count == 0 && !create(p, shape)))
                return NULL;
        return p;
}

float vulkui_shape_fit(VulkUI *ui, VulkUIShape shape)
{
        const Polygon *p = polygon(ui, shape);

        return p ? p->fit : 1;
}

static const Morph *morph(VulkUI *ui, VulkUIShape from, VulkUIShape to)
{
        const Polygon *a = polygon(ui, from), *b = polygon(ui, to);
        VulkUIShapes *s = shapes(ui);
        Morph *m = NULL;
        int i;

        if (!a || !b)
                return NULL;
        for (i = 0; i < MAX_MORPHS; ++i) {
                Morph *o = &s->morphs[i];

                if (o->count > 0 && o->from == from && o->to == to) {
                        o->used = ++s->clock;
                        return o;
                }
                if (!m || o->used < m->used)
                        m = o; /* the one that has been left for longer */
        }
        free(m->a);
        free(m->b);
        memset(m, 0, sizeof *m);
        if (!match(m, a, b)) {
                m->count = 0;
                return NULL;
        }
        m->from = from;
        m->to = to;
        m->used = ++s->clock;
        return m;
}

void vulkui_shapes_free(VulkUI *ui)
{
        int i;

        for (i = 0; ui->shapes && i < VULKUI_SHAPE_COUNT; ++i) {
                free(ui->shapes->polygons[i].cubics);
                free(ui->shapes->polygons[i].corners);
        }
        for (i = 0; ui->shapes && i < MAX_MORPHS; ++i) {
                free(ui->shapes->morphs[i].a);
                free(ui->shapes->morphs[i].b);
        }
        free(ui->shapes);
        ui->shapes = NULL;
}

#define MAX_POINTS 2048
#define MAX_STEPS 14

/* turns the curves into points, in pixels; returns how many */
static size_t flatten(const Cubic *c, float size, float *points, size_t n)
{
        float long_way = length(add(c->b, c->a, -1)) +
                         length(add(c->c, c->b, -1)) +
                         length(add(c->d, c->c, -1));
        int steps = (int)ceilf(sqrtf(long_way * size) * 0.7f), i;

        /* a straight one */
        if (length(add(c->b, mix(c->a, c->d, 1 / 3.f), -1)) * size < 0.05f &&
            length(add(c->c, mix(c->a, c->d, 2 / 3.f), -1)) * size < 0.05f)
                steps = 1;
        steps = steps < 1 ? 1 : steps > MAX_STEPS ? MAX_STEPS : steps;
        for (i = 0; i < steps && n < MAX_POINTS; ++i) {
                Vec p = at(c, (float)i / (float)steps);
                float x = p.x * size, y = p.y * size;

                /* two in the same place have no direction */
                if (n > 0 && fabsf(points[2 * n - 2] - x) < 0.02f &&
                    fabsf(points[2 * n - 1] - y) < 0.02f)
                        continue;
                points[2 * n] = x;
                points[2 * n + 1] = y;
                ++n;
        }
        return n;
}

void vulkui_draw_shape(VulkUI *ui, VulkUIRect r, VulkUIShape from,
                       VulkUIShape to, float t, float angle_, VulkUIColor color)
{
        float points[2 * MAX_POINTS], size = fminf(r.w, r.h);
        const Polygon *a = polygon(ui, from), *b = polygon(ui, to);
        const Morph *m = from != to ? morph(ui, from, to) : NULL;
        float c = cosf(angle_), s = sinf(angle_);
        Vec center;
        size_t n = 0, i;
        int k;

        if (!a || !b)
                return;
        center = m ? mix(a->center, b->center, t) : a->center;
        for (k = 0; k < (m ? m->count : a->count); ++k) {
                Cubic q = m ? m->a[k] : a->cubics[k];

                if (m) {
                        q.a = mix(q.a, m->b[k].a, t);
                        q.b = mix(q.b, m->b[k].b, t);
                        q.c = mix(q.c, m->b[k].c, t);
                        q.d = mix(q.d, m->b[k].d, t);
                }
                n = flatten(&q, size, points, n);
        }
        /* the last one may be the first again */
        if (n > 1 && fabsf(points[0] - points[2 * n - 2]) < 0.02f &&
            fabsf(points[1] - points[2 * n - 1]) < 0.02f)
                --n;
        for (i = 0; i < n; ++i) {
                float x = points[2 * i] - size / 2;
                float y = points[2 * i + 1] - size / 2;

                points[2 * i] = r.x + r.w / 2 + x * c - y * s;
                points[2 * i + 1] = r.y + r.h / 2 + x * s + y * c;
        }
        center.x = (center.x - 0.5f) * size;
        center.y = (center.y - 0.5f) * size;
        vulkui_fill(ui, points, n, r.x + r.w / 2 + center.x * c - center.y * s,
                    r.y + r.h / 2 + center.x * s + center.y * c, color);
}
