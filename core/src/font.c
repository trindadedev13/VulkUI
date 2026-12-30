/* SPDX-License-Identifier: GPL-3.0-only */
/* What stb_truetype does, plus the weights of variable fonts.
 *
 * A variable font has one outline for each letter and, in the table gvar, how
 * much each point moves when the weight goes to one of its ends. This is all it
 * takes to have the medium and the bold Roboto of Android, which come in the
 * same file as the regular one. */
#include "font.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#if defined __GNUC__
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#endif
#include "stb_truetype.h"
#if defined __GNUC__
#pragma GCC diagnostic pop
#endif

#define FLATNESS 0.35f /* pixels, as in stb_truetype */
#define MAX_AXES 16
#define MAX_DEPTH 6 /* of letters made of other letters */
#define PHANTOMS 4 /* points that are not drawn: they have the width */

struct VulkUIFace {
        uint8_t *data;
        size_t size;
        stbtt_fontinfo info;
        float em; /* 1 / units of the font */

        /* variable fonts; gvar is 0 for the others */
        uint32_t gvar, avar;
        int axes, weight_axis;
        float min, normal, max;
};

/* ---- reading; what is out of the file is 0 ---- */

static uint32_t u8(const VulkUIFace *f, size_t at)
{
        return at < f->size ? f->data[at] : 0;
}

static uint32_t u16(const VulkUIFace *f, size_t at)
{
        return u8(f, at) << 8 | u8(f, at + 1);
}

static int s16(const VulkUIFace *f, size_t at)
{
        return (int16_t)u16(f, at);
}

static uint32_t u32(const VulkUIFace *f, size_t at)
{
        return u16(f, at) << 16 | u16(f, at + 2);
}

static float fixed(const VulkUIFace *f, size_t at) /* 16.16 */
{
        return (float)(int32_t)u32(f, at) / 65536;
}

static float fraction(const VulkUIFace *f, size_t at) /* 2.14 */
{
        return (float)s16(f, at) / 16384;
}

static uint32_t find_table(const VulkUIFace *f, const char *tag)
{
        uint32_t i, n = u16(f, 4);

        for (i = 0; i < n; ++i)
                if (12 + 16 * i + 16 <= f->size &&
                    memcmp(f->data + 12 + 16 * i, tag, 4) == 0)
                        return u32(f, 12 + 16 * i + 8);
        return 0;
}

/* ---- life cycle ---- */

static void find_weights(VulkUIFace *f)
{
        uint32_t fvar = find_table(f, "fvar"), axes, i;

        if (!fvar || !f->info.glyf || !find_table(f, "gvar"))
                return;
        axes = fvar + u16(f, fvar + 4);
        f->axes = (int)u16(f, fvar + 8);
        if (f->axes > MAX_AXES)
                return;
        for (i = 0; i < (uint32_t)f->axes; ++i) {
                uint32_t a = axes + i * u16(f, fvar + 10);

                if (a + 16 > f->size || memcmp(f->data + a, "wght", 4) != 0)
                        continue;
                f->min = fixed(f, a + 4);
                f->normal = fixed(f, a + 8);
                f->max = fixed(f, a + 12);
                f->weight_axis = (int)i;
                f->gvar = find_table(f, "gvar");
                f->avar = find_table(f, "avar");
        }
}

VulkUIFace *vulkui_face_open(const void *data, size_t size)
{
        VulkUIFace *f;

        /* only TrueType and OpenType, not collections */
        if (!data || size < 1024 ||
            (memcmp(data, "\0\1\0\0", 4) != 0 && memcmp(data, "OTTO", 4) != 0))
                return NULL;
        f = calloc(1, sizeof *f);
        if (!f)
                return NULL;
        f->data = malloc(size);
        if (f->data) {
                memcpy(f->data, data, size);
                f->size = size;
                if (stbtt_InitFont(&f->info, f->data, 0)) {
                        f->em = stbtt_ScaleForMappingEmToPixels(&f->info, 1);
                        find_weights(f);
                        return f;
                }
        }
        vulkui_face_close(f);
        return NULL;
}

void vulkui_face_close(VulkUIFace *f)
{
        if (f)
                free(f->data);
        free(f);
}

bool vulkui_face_is_variable(const VulkUIFace *f)
{
        return f->gvar != 0;
}

int vulkui_face_glyph(const VulkUIFace *f, uint32_t code_point)
{
        return stbtt_FindGlyphIndex(&f->info, (int)code_point);
}

int vulkui_face_glyph_count(const VulkUIFace *f)
{
        return f->info.numGlyphs;
}

float vulkui_face_kern(const VulkUIFace *f, int first, int second)
{
        return (float)stbtt_GetGlyphKernAdvance(&f->info, first, second) *
               f->em;
}

void vulkui_face_metrics(const VulkUIFace *f, float *ascent, float *descent)
{
        int a, d, gap;

        stbtt_GetFontVMetrics(&f->info, &a, &d, &gap);
        *ascent = (float)a * f->em;
        *descent = (float)-d * f->em;
}

/* ---- variations ---- */

typedef struct Point {
        float x, y;
        bool on; /* on the curve */
        bool last; /* of its contour */
} Point;

/* The weight from -1 (the lightest) to 1; 0 is the one of the file. */
static float position(const VulkUIFace *f, int weight)
{
        float w = fminf(fmaxf((float)weight, f->min), f->max), x = 0;
        uint32_t at = f->avar + 8, n, i;
        int axis;

        if (weight == 0)
                return 0;
        if (w < f->normal)
                x = -(f->normal - w) / (f->normal - f->min);
        else if (w > f->normal)
                x = (w - f->normal) / (f->max - f->normal);
        if (!f->avar)
                return x;
        for (axis = 0; axis < f->weight_axis; ++axis)
                at += 2 + 4 * u16(f, at);
        n = u16(f, at);
        for (i = 1; i < n; ++i) {
                float x0 = fraction(f, at + 2 + 4 * (i - 1));
                float y0 = fraction(f, at + 4 + 4 * (i - 1));
                float x1 = fraction(f, at + 2 + 4 * i);
                float y1 = fraction(f, at + 4 + 4 * i);

                if (x >= x0 && x <= x1)
                        return x1 > x0 ? y0 + (y1 - y0) * (x - x0) / (x1 - x0) :
                                         y0;
        }
        return x;
}

/* how much of a set of changes applies at this weight */
static float strength(const VulkUIFace *f, uint32_t peak, uint32_t range,
                      float x)
{
        float s = 1;
        int i;

        for (i = 0; i < f->axes; ++i) {
                float v = i == f->weight_axis ? x : 0;
                float p = fraction(f, peak + 2 * (uint32_t)i);
                float a = fminf(0, p), b = fmaxf(0, p);

                if (p == 0 || v == p)
                        continue;
                if (range) {
                        a = fraction(f, range + 2 * (uint32_t)i);
                        b = fraction(f, range + 2 * (uint32_t)(i + f->axes));
                }
                if (v == 0 || v <= a || v >= b)
                        return 0;
                s *= v < p ? (v - a) / (p - a) : (b - v) / (b - p);
        }
        return s;
}

/* which points move; returns how many, or -1 for all of them */
static int read_points(const VulkUIFace *f, uint32_t *at, uint16_t *points,
                       int max)
{
        int n = (int)u8(f, (*at)++), i = 0, last = 0;

        if (n == 0)
                return -1;
        if (n & 0x80)
                n = (n & 0x7f) << 8 | (int)u8(f, (*at)++);
        while (i < n && *at < f->size) {
                int control = (int)u8(f, (*at)++), k = (control & 0x7f) + 1;

                for (; k > 0 && i < n; --k, ++i) {
                        if (control & 0x80) {
                                last += (int)u16(f, *at);
                                *at += 2;
                        } else {
                                last += (int)u8(f, (*at)++);
                        }
                        if (i < max)
                                points[i] = (uint16_t)last;
                }
        }
        return n < max ? n : max;
}

static void read_moves(const VulkUIFace *f, uint32_t *at, float *moves, int n)
{
        int i = 0;

        while (i < n && *at < f->size) {
                int control = (int)u8(f, (*at)++), k = (control & 0x3f) + 1;

                for (; k > 0 && i < n; --k, ++i) {
                        if (control & 0x80) {
                                moves[i] = 0;
                        } else if (control & 0x40) {
                                moves[i] = (float)s16(f, *at);
                                *at += 2;
                        } else {
                                moves[i] = (float)(int8_t)u8(f, (*at)++);
                        }
                }
        }
}

/* The move of a point between two that have one: a and b are where they were. */
static float between(float x, float a, float b, float da, float db)
{
        if (a > b) {
                float t = a;

                a = b;
                b = t;
                t = da;
                da = db;
                db = t;
        }
        if (a == b)
                return da == db ? da : 0;
        if (x <= a)
                return da;
        if (x >= b)
                return db;
        return da + (db - da) * (x - a) / (b - a);
}

/* moves, along with their neighbors, the points that the font did not tell */
static void fill_moves(const Point *old, float *dx, float *dy, const bool *has,
                       int n)
{
        int first = 0, end;

        for (; first < n; first = end) {
                int known = -1, i, a;

                for (end = first; end < n && !old[end].last; ++end)
                        ;
                end = end < n ? end + 1 : n;
                for (i = first; i < end && known < 0; ++i)
                        if (has[i])
                                known = i;
                if (known < 0)
                        continue;
                /* once around the contour, from one that is known */
                a = known;
                do {
                        int b = a, size = end - first;

                        do
                                b = first + (b - first + 1) % size;
                        while (!has[b]);
                        i = first + (a - first + 1) % size;
                        for (; i != b; i = first + (i - first + 1) % size) {
                                dx[i] = between(old[i].x, old[a].x, old[b].x,
                                                dx[a], dx[b]);
                                dy[i] = between(old[i].y, old[a].y, old[b].y,
                                                dy[a], dy[b]);
                        }
                        a = b;
                } while (a != known);
        }
}

/* points: with the phantom ones at the end. simple: it has contours. */
static bool vary(const VulkUIFace *f, int glyph, float x, Point *points, int n,
                 bool simple)
{
        uint32_t offsets = f->gvar + 20, data = f->gvar + u32(f, f->gvar + 16);
        uint32_t shared_peaks = f->gvar + u32(f, f->gvar + 8);
        uint32_t g = (uint32_t)glyph, start, end, header, at, count, i;
        size_t size = (size_t)n;
        float *raw, *dx, *dy;
        uint16_t *shared, *own;
        Point *old;
        bool *has;
        int shared_count = -1;
        void *room;

        if (g >= u16(f, f->gvar + 12))
                return true;
        if (u16(f, f->gvar + 14) & 1) {
                start = u32(f, offsets + 4 * g);
                end = u32(f, offsets + 4 * g + 4);
        } else {
                start = 2 * u16(f, offsets + 2 * g);
                end = 2 * u16(f, offsets + 2 * g + 2);
        }
        if (x == 0 || end <= start)
                return true;
        room = calloc(size, 4 * sizeof *raw + sizeof *old + 2 * sizeof *own +
                                    sizeof *has);
        if (!room)
                return false;
        raw = room;
        dx = raw + 2 * size;
        dy = dx + size;
        old = (Point *)(dy + size);
        shared = (uint16_t *)(old + size);
        own = shared + size;
        has = (bool *)(own + size);
        memcpy(old, points, size * sizeof *old);

        start += data;
        count = u16(f, start);
        at = start + u16(f, start + 2);
        header = start + 4;
        if (count & 0x8000)
                shared_count = read_points(f, &at, shared, n);
        for (i = 0; i < (count & 0xfff); ++i) {
                uint32_t bytes = u16(f, header), kind = u16(f, header + 2);
                uint32_t peak =
                        shared_peaks + (kind & 0xfff) * 2 * (uint32_t)f->axes;
                uint32_t range = 0, here = at;
                const uint16_t *which = shared;
                int moved = shared_count, k;
                float s;

                header += 4;
                if (kind & 0x8000) {
                        peak = header;
                        header += 2 * (uint32_t)f->axes;
                }
                if (kind & 0x4000) {
                        range = header;
                        header += 4 * (uint32_t)f->axes;
                }
                at += bytes;
                s = strength(f, peak, range, x);
                if (s == 0)
                        continue;
                if (kind & 0x2000) {
                        moved = read_points(f, &here, own, n);
                        which = own;
                }
                k = moved < 0 ? n : moved;
                read_moves(f, &here, raw, k);
                read_moves(f, &here, raw + k, k);
                memset(has, moved < 0, size * sizeof *has);
                memset(dx, 0, size * sizeof *dx);
                memset(dy, 0, size * sizeof *dy);
                while (k-- > 0) {
                        int p = moved < 0 ? k : which[k];
                        int half = moved < 0 ? n : moved;

                        if (p >= n)
                                continue;
                        dx[p] = raw[k];
                        dy[p] = raw[half + k];
                        has[p] = true;
                }
                if (moved >= 0 && simple)
                        fill_moves(old, dx, dy, has, n - PHANTOMS);
                for (k = 0; k < n; ++k) {
                        points[k].x += dx[k] * s;
                        points[k].y += dy[k] * s;
                }
        }
        free(room);
        return true;
}

/* ---- outlines ---- */

typedef struct Outline {
        Point *points;
        int count, cap;
        float advance; /* units of the font */
        float shift;
} Outline;

static bool add_point(Outline *o, Point p)
{
        if (o->count == o->cap) {
                int cap = o->cap ? o->cap * 2 : 64;
                Point *more = realloc(o->points, (size_t)cap * sizeof *more);

                if (!more)
                        return false;
                o->points = more;
                o->cap = cap;
        }
        o->points[o->count++] = p;
        return true;
}

/* the ones that say where the letter starts and how wide it is */
static bool add_phantoms(const VulkUIFace *f, int glyph, uint32_t at,
                         Outline *o)
{
        int advance, side;
        Point p = { 0 };
        float x;

        stbtt_GetGlyphHMetrics(&f->info, glyph, &advance, &side);
        x = (at ? (float)s16(f, at + 2) : 0) - (float)side;
        p.x = x;
        if (!add_point(o, p))
                return false;
        p.x = x + (float)advance;
        if (!add_point(o, p))
                return false;
        p.x = 0; /* the ones for vertical writing */
        return add_point(o, p) && add_point(o, p);
}

static uint32_t glyph_offset(const VulkUIFace *f, int glyph)
{
        int at = stbtt__GetGlyfOffset(&f->info, glyph);

        return at < 0 ? 0 : (uint32_t)at;
}

static bool read_simple(const VulkUIFace *f, uint32_t at, Outline *o)
{
        int contours = s16(f, at), n, i, first = o->count, value;
        uint32_t ends = at + 10, c, repeat = 0, flag = 0, flags_at;
        uint8_t *flags;

        if (contours <= 0)
                return true;
        n = (int)u16(f, ends + 2 * (uint32_t)contours - 2) + 1;
        flags_at = ends + 2 * (uint32_t)contours;
        flags_at += 2 + u16(f, flags_at);
        flags = malloc((size_t)n);
        if (!flags)
                return false;
        for (i = 0; i < n; ++i) {
                Point p = { 0 };

                if (repeat > 0) {
                        --repeat;
                } else {
                        flag = u8(f, flags_at++);
                        if (flag & 8)
                                repeat = u8(f, flags_at++);
                }
                flags[i] = (uint8_t)flag;
                p.on = flag & 1;
                if (!add_point(o, p)) {
                        free(flags);
                        return false;
                }
        }
        for (value = 0, i = 0; i < n; ++i) {
                if (flags[i] & 2) {
                        int d = (int)u8(f, flags_at++);

                        value += flags[i] & 16 ? d : -d;
                } else if (!(flags[i] & 16)) {
                        value += s16(f, flags_at);
                        flags_at += 2;
                }
                o->points[first + i].x = (float)value;
        }
        for (value = 0, i = 0; i < n; ++i) {
                if (flags[i] & 4) {
                        int d = (int)u8(f, flags_at++);

                        value += flags[i] & 32 ? d : -d;
                } else if (!(flags[i] & 32)) {
                        value += s16(f, flags_at);
                        flags_at += 2;
                }
                o->points[first + i].y = (float)value;
        }
        free(flags);
        for (c = 0; c < (uint32_t)contours; ++c) {
                int e = (int)u16(f, ends + 2 * c);

                if (e < n)
                        o->points[first + e].last = true;
        }
        return true;
}

static bool read_glyph(const VulkUIFace *, int glyph, float x, int depth,
                       Outline *);

/* a letter made of others, as the ones with accents */
static bool read_composite(const VulkUIFace *f, int glyph, uint32_t start,
                           float x, int depth, Outline *o)
{
        Outline places = { 0 }; /* where each part goes */
        uint32_t at = start + 10, flags;
        int part = 0;
        bool ok = true;

        do {
                Point p = { 0 };

                flags = u16(f, at);
                if (flags & 2) {
                        p.x = (float)(flags & 1 ? s16(f, at + 4) :
                                                  (int8_t)u8(f, at + 4));
                        p.y = (float)(flags & 1 ? s16(f, at + 6) :
                                                  (int8_t)u8(f, at + 5));
                }
                ok = add_point(&places, p);
                at += flags & 1 ? 8 : 6;
                at += flags & 8 ? 2 : flags & 64 ? 4 : flags & 128 ? 8 : 0;
        } while (ok && flags & 32 && at < f->size);
        ok = ok && add_phantoms(f, glyph, start, &places) &&
             vary(f, glyph, x, places.points, places.count, false);

        for (at = start + 10; ok && part < places.count - PHANTOMS; ++part) {
                float m[4] = { 1, 0, 0, 1 };
                int first = o->count, child = (int)u16(f, at + 2), i;

                flags = u16(f, at);
                at += flags & 1 ? 8 : 6;
                if (flags & 8) {
                        m[0] = m[3] = fraction(f, at);
                        at += 2;
                } else if (flags & 64) {
                        m[0] = fraction(f, at);
                        m[3] = fraction(f, at + 2);
                        at += 4;
                } else if (flags & 128) {
                        for (i = 0; i < 4; ++i)
                                m[i] = fraction(f, at + 2 * (uint32_t)i);
                        at += 8;
                }
                ok = read_glyph(f, child, x, depth + 1, o);
                for (i = first; ok && i < o->count; ++i) {
                        Point *p = &o->points[i];
                        float px = p->x, py = p->y;

                        p->x = px * m[0] + py * m[2] + places.points[part].x;
                        p->y = px * m[1] + py * m[3] + places.points[part].y;
                }
        }
        if (ok) {
                const Point *p = &places.points[places.count - PHANTOMS];

                o->shift = -p[0].x;
                o->advance = p[1].x - p[0].x;
        }
        free(places.points);
        return ok;
}

/* adds the points of a letter, at a weight */
static bool read_glyph(const VulkUIFace *f, int glyph, float x, int depth,
                       Outline *o)
{
        uint32_t at = glyph_offset(f, glyph);
        int first = o->count;

        if (depth > MAX_DEPTH)
                return false;
        if (at && s16(f, at) < 0)
                return read_composite(f, glyph, at, x, depth, o);
        if ((at && !read_simple(f, at, o)) || !add_phantoms(f, glyph, at, o) ||
            !vary(f, glyph, x, o->points + first, o->count - first, true))
                return false;
        o->count -= PHANTOMS;
        o->shift = -o->points[o->count].x;
        o->advance = o->points[o->count + 1].x - o->points[o->count].x;
        return true;
}

static void put(stbtt_vertex *v, int *n, int type, float x, float y, float cx,
                float cy)
{
        v += (*n)++;
        v->type = (unsigned char)type;
        v->x = (stbtt_vertex_type)floorf(x + 0.5f);
        v->y = (stbtt_vertex_type)floorf(y + 0.5f);
        v->cx = (stbtt_vertex_type)floorf(cx + 0.5f);
        v->cy = (stbtt_vertex_type)floorf(cy + 0.5f);
}

/* To the lines and curves of stb_truetype. Its coordinates are whole numbers,
 * so the units become smaller: k for each one. */
static stbtt_vertex *to_vertices(const Outline *o, float k, int *count)
{
        stbtt_vertex *v = malloc(((size_t)o->count * 2 + 2) * sizeof *v);
        int first = 0, end, n = 0;

        *count = 0;
        if (!v)
                return NULL;
        for (; first < o->count; first = end) {
                int size, i, start = 0;
                Point begin, control = { 0 };
                bool curve = false;
                const Point *p = o->points + first;

                for (end = first; end < o->count && !o->points[end].last; ++end)
                        ;
                end = end < o->count ? end + 1 : o->count;
                size = end - first;
                if (size < 2)
                        continue;
                while (start < size && !p[start].on)
                        ++start;
                if (start < size) {
                        begin = p[start];
                } else { /* only control points: start between two */
                        start = size - 1;
                        begin = p[start];
                        begin.x = (begin.x + p[0].x) / 2;
                        begin.y = (begin.y + p[0].y) / 2;
                }
                put(v, &n, STBTT_vmove, begin.x * k, begin.y * k, 0, 0);
                for (i = 1; i <= size; ++i) {
                        Point q = p[(start + i) % size];

                        if (i == size && q.on)
                                q = begin;
                        if (!q.on && curve) {
                                put(v, &n, STBTT_vcurve,
                                    (control.x + q.x) / 2 * k,
                                    (control.y + q.y) / 2 * k, control.x * k,
                                    control.y * k);
                        } else if (q.on && curve) {
                                put(v, &n, STBTT_vcurve, q.x * k, q.y * k,
                                    control.x * k, control.y * k);
                        } else if (q.on) {
                                put(v, &n, STBTT_vline, q.x * k, q.y * k, 0, 0);
                        }
                        curve = !q.on;
                        if (curve)
                                control = q;
                }
                if (curve)
                        put(v, &n, STBTT_vcurve, begin.x * k, begin.y * k,
                            control.x * k, control.y * k);
        }
        *count = n;
        return v;
}

/* false without memory, or if the file is broken */
static bool outline(const VulkUIFace *f, int glyph, int weight, Outline *o)
{
        int i;

        memset(o, 0, sizeof *o);
        if (!read_glyph(f, glyph, position(f, weight), 0, o)) {
                free(o->points);
                return false;
        }
        for (i = 0; i < o->count; ++i)
                o->points[i].x += o->shift;
        return true;
}

float vulkui_face_advance(const VulkUIFace *f, int glyph, int weight)
{
        int advance, side;
        Outline o;

        if (f->gvar && weight > 0 && outline(f, glyph, weight, &o)) {
                free(o.points);
                return o.advance * f->em;
        }
        stbtt_GetGlyphHMetrics(&f->info, glyph, &advance, &side);
        return (float)advance * f->em;
}

/* ---- pictures ---- */

static bool rasterize(stbtt_vertex *v, int n, float scale, float shift,
                      VulkUIBitmap *b)
{
        float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
        stbtt__bitmap target = { 0 };
        int i;

        for (i = 0; i < n; ++i) {
                bool curve = v[i].type == STBTT_vcurve ||
                             v[i].type == STBTT_vcubic;
                bool cubic = v[i].type == STBTT_vcubic;
                float xs[3] = { v[i].x, curve ? v[i].cx : v[i].x,
                                cubic ? v[i].cx1 : v[i].x };
                float ys[3] = { v[i].y, curve ? v[i].cy : v[i].y,
                                cubic ? v[i].cy1 : v[i].y };
                int k;

                for (k = 0; k < 3; ++k) {
                        x0 = fminf(x0, xs[k]);
                        x1 = fmaxf(x1, xs[k]);
                        y0 = fminf(y0, ys[k]);
                        y1 = fmaxf(y1, ys[k]);
                }
        }
        if (n == 0 || x1 <= x0 || y1 <= y0)
                return true;
        b->x = (int)floorf(x0 * scale + shift);
        b->y = (int)floorf(-y1 * scale);
        b->width = (int)ceilf(x1 * scale + shift) - b->x;
        b->height = (int)ceilf(-y0 * scale) - b->y;
        b->pixels = calloc((size_t)b->width, (size_t)b->height);
        if (!b->pixels)
                return false;
        target.w = target.stride = b->width;
        target.h = b->height;
        target.pixels = b->pixels;
        stbtt_Rasterize(&target, FLATNESS, v, n, scale, scale, shift, 0, b->x,
                        b->y, 1, NULL);
        return true;
}

bool vulkui_face_draw(const VulkUIFace *f, int glyph, int weight, float size,
                      float shift, VulkUIBitmap *b)
{
        stbtt_vertex *v = NULL;
        float scale = size * f->em;
        int n = 0;
        bool ok;

        memset(b, 0, sizeof *b);
        if (f->gvar && weight > 0) {
                Outline o;
                float k = 4; /* quarters of a unit */

                if (!outline(f, glyph, weight, &o))
                        return false;
                v = to_vertices(&o, k, &n);
                free(o.points);
                scale /= k;
                if (!v)
                        return false;
        } else {
                n = stbtt_GetGlyphShape(&f->info, glyph, &v);
        }
        ok = rasterize(v, n, scale, shift, b);
        free(v);
        return ok;
}
