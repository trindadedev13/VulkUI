/* SPDX-License-Identifier: GPL-3.0-only */
/* What is behind the glasses. A renderer cannot read what it is drawing on, so it
 * has to stop and copy it. This says when, and which part. */
#include <math.h>

#include "internal.h"

typedef struct Box {
        float x0, y0, x1, y1;
} Box;

static const Box nothing = { 1, 1, 0, 0 };

static bool is_empty(Box b)
{
        return b.x1 <= b.x0 || b.y1 <= b.y0;
}

static bool touch(Box a, Box b)
{
        return !is_empty(a) && !is_empty(b) && a.x0 < b.x1 && b.x0 < a.x1 &&
               a.y0 < b.y1 && b.y0 < a.y1;
}

static Box both(Box a, Box b)
{
        if (is_empty(a))
                return b;
        if (is_empty(b))
                return a;
        return (Box){ fminf(a.x0, b.x0), fminf(a.y0, b.y0), fmaxf(a.x1, b.x1),
                      fmaxf(a.y1, b.y1) };
}

static Box clipped(Box a, VulkUIRect r)
{
        return (Box){ fmaxf(a.x0, r.x), fmaxf(a.y0, r.y),
                      fminf(a.x1, r.x + r.w), fminf(a.y1, r.y + r.h) };
}

static Box around(const float shape[4])
{
        if (shape[2] <= 0)
                return nothing;
        return (Box){ shape[0] - shape[2], shape[1] - shape[3],
                      shape[0] + shape[2], shape[1] + shape[3] };
}

/* where a draw leaves something; of a glass, without its shadow */
static Box drawn(const VulkUIList *l, const VulkUIDraw *d)
{
        Box b = nothing;
        uint32_t i;

        if (d->count == 0)
                return b;
        if (d->glass)
                return clipped(both(around(d->lens.first),
                                    around(d->lens.second)),
                               d->clip.rect);
        b = (Box){ INFINITY, INFINITY, -INFINITY, -INFINITY };
        for (i = d->first; i < d->first + d->count; ++i) {
                const VulkUIVertex *v = &l->vertices[l->indices[i]];

                b.x0 = fminf(b.x0, v->x);
                b.y0 = fminf(b.y0, v->y);
                b.x1 = fmaxf(b.x1, v->x);
                b.y1 = fmaxf(b.y1, v->y);
        }
        return clipped(b, d->clip.rect);
}

bool vulkui_plan_backdrops(VulkUI *ui)
{
        const float step = 1 << (BACKDROP_LEVELS - 1);
        const Box screen = { 0, 0, ui->frame.width, ui->frame.height };
        VulkUIList *l = &ui->screen;
        VulkUIDraw *copy = NULL; /* the one with the last copy */
        Box seen = nothing; /* what that copy has to have */
        size_t since = 0, i, k;

        for (i = 0; i < l->draw_count; ++i) {
                VulkUIDraw *d = &l->draws[i];
                Box here, sees;
                float reach;

                if (!d->glass)
                        continue;
                d->behind = (VulkUIRect){ 0 };
                here = drawn(l, d);
                if (!touch(here, screen))
                        continue;
                /* something new is under it */
                for (k = since; copy && k < i; ++k)
                        if (touch(drawn(l, &l->draws[k]), here))
                                copy = NULL;
                if (!copy) {
                        copy = d;
                        since = i;
                        seen = nothing;
                }
                reach = d->lens.optics[0] * (1 + d->lens.optics[1]) +
                        2 * d->lens.optics[2] + 2;
                sees = (Box){ here.x0 - reach, here.y0 - reach, here.x1 + reach,
                              here.y1 + reach };
                seen = both(seen, sees);
                copy->behind.x = floorf(fmaxf(seen.x0, 0) / step) * step;
                copy->behind.y = floorf(fmaxf(seen.y0, 0) / step) * step;
                copy->behind.w = ceilf(seen.x1 / step) * step - copy->behind.x;
                copy->behind.h = ceilf(seen.y1 / step) * step - copy->behind.y;
        }
        return copy != NULL;
}
