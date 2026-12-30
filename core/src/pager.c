/* SPDX-License-Identifier: GPL-3.0-only */
/* Pages side by side, as HorizontalPager in Compose: Pager.kt and
 * PagerState.kt */
#include <math.h>

#include "internal.h"

#define FAST 400 /* dp per second: goes to the next page, however close it is */

/* the memory of a pager: */
#define POSITION f[0] /* pages */
#define START i[0] /* the page where the finger went down */

/* The page where it stops. A swipe never goes further than the next one. */
static int destination(const VulkUI *ui, const VulkUIMemory *m, int n,
                       float speed)
{
        float at = m->offset / m->size, fast = vulkui_dp(ui, FAST);
        int page = (int)floorf(at + 0.5f);

        if (speed < -fast)
                page = (int)floorf(at) + 1;
        else if (speed > fast)
                page = (int)ceilf(at) - 1;
        if (page > m->START + 1)
                page = m->START + 1;
        if (page < m->START - 1)
                page = m->START - 1;
        return page < 0 ? 0 : page >= n ? n - 1 : page;
}

static void drag(VulkUI *ui, VulkUIMemory *m, float d, int n)
{
        float limit = (float)(n - 1) * m->size;

        vulkui_edge_drag(ui, m, d, limit);
        m->offset = vulkui_clamp(m->offset, 0, limit);
        vulkui_spring_put(ui, m->id, PART_DRAG, m->offset, 0);
}

VulkUIPages vulkui_pager(VulkUI *ui, VulkUIID id, VulkUIRect area, int n,
                         int *current)
{
        VulkUIPages p = {
                .i = -1, .id = id, .all = area, .n = n, .current = current
        };
        VulkUIMemory *m = vulkui_remember(ui, id);
        float width = fmaxf(area.w, 1), delta, speed;

        if (*current >= n)
                *current = n - 1;
        if (*current < 0)
                *current = 0;
        p.offset = (float)*current * width;
        vulkui_push_clip(ui, area);
        if (!m || n < 1)
                return p;
        m->start = area.x;
        m->mark = vulkui_mark(ui);
        if (m->size != width) { /* the screen turned */
                m->size = width;
                vulkui_spring_put(ui, id, PART_DRAG, p.offset, 0);
        }
        if (ui->held == id && ui->panning) {
                if (vulkui_panned(ui, id, area, VULKUI_HORIZONTAL, &delta,
                                  &speed)) {
                        drag(ui, m, -delta, n);
                        p.offset = m->offset;
                        m->POSITION = p.offset / width;
                        return p;
                }
                if (speed != 0) {
                        *current = destination(ui, m, n, speed);
                        p.offset = (float)*current * width;
                        /* the edge takes the speed */
                        vulkui_spring_put(ui, id, PART_DRAG, m->offset,
                                          m->over != 0 ? 0 : -speed);
                }
        }
        if (m->over != 0 || m->over_speed != 0)
                vulkui_edge_release(ui, m);
        p.offset = vulkui_clamp(vulkui_spring(ui, id, PART_DRAG, p.offset,
                                              VULKUI_SPRING_FLAT_SLOW),
                                0, (float)(n - 1) * width);
        m->POSITION = p.offset / width;
        return p;
}

/* After the pages, so that what goes sideways in them takes the finger first. */
static void take_finger(VulkUI *ui, const VulkUIPages *p)
{
        VulkUIMemory *m = vulkui_remember(ui, p->id);
        float delta, speed;

        if (!m || p->n < 2 || (ui->held == p->id && ui->panning) ||
            !vulkui_panned(ui, p->id, p->all, VULKUI_HORIZONTAL, &delta,
                           &speed))
                return;
        m->START = *p->current;
        m->offset = p->offset;
        m->over_speed = 0;
        drag(ui, m, -delta, p->n);
        vulkui_animate(ui); /* the next frame shows it */
}

bool vulkui_next_page(VulkUI *ui, VulkUIPages *p)
{
        const VulkUIRect *all = &p->all;
        const VulkUIMemory *m;

        if (p->i >= 0 && p->i < p->n)
                vulkui_pop_clip(ui);
        while (++p->i < p->n) {
                VulkUIRect seen = *all;
                float x = floorf((float)p->i * all->w - p->offset + 0.5f);

                if (x <= -all->w || x >= all->w)
                        continue;
                p->area = *all;
                p->area.x += x;
                seen.x += fmaxf(x, 0);
                seen.w -= fabsf(x);
                vulkui_push_clip(ui, seen);
                return true;
        }
        m = vulkui_remember(ui, p->id);
        if (m && p->n > 0)
                vulkui_edge_stretch(ui, m, VULKUI_HORIZONTAL);
        take_finger(ui, p);
        vulkui_pop_clip(ui);
        return false;
}

float vulkui_pager_position(VulkUI *ui, VulkUIID id)
{
        const VulkUIMemory *m = vulkui_remember(ui, id);

        return m ? m->POSITION : 0;
}
