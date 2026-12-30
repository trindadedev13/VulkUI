/* SPDX-License-Identifier: GPL-3.0-only */
/* Columns, rows, cards and lists that scroll. */
#include <math.h>
#include <string.h>

#include "internal.h"

VulkUIRect vulkui_inset(VulkUIRect r, float by)
{
        VulkUIRect o = { r.x + by, r.y + by, r.w - 2 * by, r.h - 2 * by };

        return o;
}

VulkUIRect vulkui_split(VulkUIRect r, int i, int n, float gap)
{
        /* Whole pixels, like the weights of a Row of Compose: the rest of the
         * division goes one by one to the first parts. */
        float all = floorf(r.w - gap * (float)(n - 1) + 0.5f);
        float w = floorf(all / (float)n + 0.5f), rest = all - w * (float)n;
        float one = rest < 0 ? -1 : 1, given = fminf((float)i, fabsf(rest));
        VulkUIRect o = { r.x + (w + gap) * (float)i + one * given, r.y, w,
                         r.h };

        if ((float)i < fabsf(rest))
                o.w += one;
        return o;
}

VulkUIRect vulkui_middle(VulkUIRect r, float width, float height)
{
        /* whole pixels, with the rounding of Compose */
        float w = floorf(width + 0.5f), h = floorf(height + 0.5f);
        VulkUIRect o = { floorf(r.x + (r.w - w) / 2 + 0.5f),
                         floorf(r.y + (r.h - h) / 2 + 0.5f), w, h };

        return o;
}

VulkUIRect vulkui_next(VulkUIColumn *c, float height)
{
        VulkUIRect r = { c->x, c->y, c->w, height };

        c->y += height + c->gap;
        return r;
}

VulkUIRect vulkui_next_in_row(VulkUIRow *row, float width)
{
        VulkUIRect r = { row->x, row->y, width, row->h };

        if (row->w > 0 && row->used > 0 && row->used + width > row->w + 0.5f) {
                row->used = 0;
                row->y += row->h + row->gap;
                r.y = row->y;
        }
        r.x += row->used;
        row->used += width + row->gap;
        return r;
}

VulkUIMemory *vulkui_remember(VulkUI *ui, VulkUIID id)
{
        VulkUIMemory *m;
        size_t i, n = ui->memory_count;

        /* they are asked for in the same order in every frame */
        for (i = 0; i < n; ++i) {
                size_t at = (ui->memory_hint + i) % n;

                if (ui->memory[at].id != id)
                        continue;
                ui->memory_hint = at;
                return &ui->memory[at];
        }
        if (!vulkui_grow((void **)&ui->memory, &ui->memory_cap, n,
                         sizeof *ui->memory))
                return NULL;
        m = &ui->memory[ui->memory_count++];
        memset(m, 0, sizeof *m);
        m->id = id;
        return m;
}

/* ---- cards ---- */

#define CARD_RADIUS 28
#define CARD_PADDING 16

VulkUIColumn vulkui_card_begin(VulkUI *ui, VulkUIID id, VulkUIColumn *parent,
                               float gap)
{
        const VulkUIMemory *m = vulkui_remember(ui, id);
        float pad = vulkui_dp(ui, CARD_PADDING);
        VulkUIRect r = { parent->x, parent->y, parent->w, m ? m->height : 0 };
        VulkUIColumn inner = { r.x + pad, r.y + pad, r.w - 2 * pad, gap };

        if (r.h > 0)
                vulkui_draw_rect(ui, r, vulkui_dp(ui, CARD_RADIUS),
                                 ui->theme.surface_container);
        else /* the next frame knows the height */
                vulkui_animate(ui);
        return inner;
}

void vulkui_card_end(VulkUI *ui, VulkUIID id, VulkUIColumn *parent,
                     const VulkUIColumn *card)
{
        VulkUIMemory *m = vulkui_remember(ui, id);
        float height =
                card->y - card->gap + vulkui_dp(ui, CARD_PADDING) - parent->y;

        if (m && m->height != height) {
                m->height = height;
                vulkui_animate(ui);
        }
        vulkui_next(parent, height);
}

/* ---- scrolling ---- */

/* dp: how much of the shadows and margins at the sides of a list is seen */
#define ACROSS 30

static float scroll_begin(VulkUI *ui, VulkUIID id, VulkUIRect area,
                          VulkUIAxis axis)
{
        VulkUIMemory *m = vulkui_remember(ui, id);
        float across = vulkui_dp(ui, ACROSS);
        VulkUIRect clip = area;
        float limit;

        if (axis == VULKUI_VERTICAL) {
                clip.x -= across;
                clip.w += 2 * across;
        } else {
                clip.y -= across;
                clip.h += 2 * across;
        }
        vulkui_push_clip(ui, clip);
        if (!m)
                return 0;
        m->parent = ui->scrolling;
        ui->scrolling = id;
        m->start = axis == VULKUI_VERTICAL ? area.y : area.x;
        m->size = axis == VULKUI_VERTICAL ? area.h : area.w;
        limit = fmaxf(0, m->height - m->size);
        /* a finger on the margins also scrolls */
        vulkui_input_scroll(ui, m, axis == VULKUI_VERTICAL ? clip : area, axis,
                            limit);
        m->mark = vulkui_mark(ui);
        return floorf(m->offset);
}

/* what is beyond the end stretches the list, as in Android 12 and later */
static float stretch(float over)
{
        return 0.016f * over + 0.016f * (1 - expf(-over * 8.237f));
}

void vulkui_edge_stretch(VulkUI *ui, const VulkUIMemory *m, VulkUIAxis axis)
{
        VulkUIChange c = { 0 };
        float at = m->start + (m->over > 0 ? m->size : 0);
        float k = 1 + stretch(fabsf(m->over));

        if (m->over == 0)
                return;
        if (axis == VULKUI_VERTICAL) {
                c.y = at;
                c.sx = 1;
                c.sy = k;
        } else {
                c.x = at;
                c.sx = k;
                c.sy = 1;
        }
        vulkui_change(ui, m->mark, &c);
}

static void scroll_end(VulkUI *ui, VulkUIID id, float end, VulkUIAxis axis)
{
        VulkUIMemory *m = vulkui_remember(ui, id);

        if (m) {
                m->height = end + floorf(m->offset) - m->start;
                vulkui_edge_stretch(ui, m, axis);
                ui->scrolling = m->parent;
        }
        vulkui_pop_clip(ui);
}

VulkUIColumn vulkui_scroll_begin(VulkUI *ui, VulkUIID id, VulkUIRect area,
                                 float gap)
{
        VulkUIColumn c = { area.x, area.y, area.w, gap };

        c.y -= scroll_begin(ui, id, area, VULKUI_VERTICAL);
        return c;
}

void vulkui_scroll_end(VulkUI *ui, VulkUIID id, const VulkUIColumn *c)
{
        scroll_end(ui, id, c->y - c->gap, VULKUI_VERTICAL);
}

VulkUIRow vulkui_scroll_row_begin(VulkUI *ui, VulkUIID id, VulkUIRect area,
                                  float gap)
{
        VulkUIRow r = { area.x, area.y, area.h, gap, 0, 0 };

        r.x -= scroll_begin(ui, id, area, VULKUI_HORIZONTAL);
        return r;
}

void vulkui_scroll_row_end(VulkUI *ui, VulkUIID id, const VulkUIRow *r)
{
        scroll_end(ui, id, r->x + r->used - r->gap, VULKUI_HORIZONTAL);
}

void vulkui_reveal(VulkUI *ui, VulkUIRect r)
{
        VulkUIMemory *m = ui->scrolling ? vulkui_remember(ui, ui->scrolling) :
                                          NULL;
        VulkUIRect area = vulkui_clip(ui);
        float gap = vulkui_dp(ui, 16);
        float below = r.y + r.h + gap - (area.y + area.h);
        float above = area.y - (r.y - gap);

        if (!m || (below <= 0 && above <= 0))
                return;
        m->offset += below > 0 ? below : -above;
        m->velocity = m->fling = 0;
        vulkui_animate(ui);
}

void vulkui_scroll_to(VulkUI *ui, VulkUIID id, float offset)
{
        VulkUIMemory *m = vulkui_remember(ui, id);

        if (m) {
                m->offset = offset;
                m->velocity = m->fling = 0;
        }
}

float vulkui_scroll_offset(VulkUI *ui, VulkUIID id, float *limit)
{
        const VulkUIMemory *m = vulkui_remember(ui, id);

        if (limit)
                *limit = m ? m->limit : 0;
        return m ? m->offset : 0;
}
