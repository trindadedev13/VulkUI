/* SPDX-License-Identifier: GPL-3.0-only */
/* What goes over the screen: sheets, dialogs, menus, tooltips... */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "internal.h"

static VulkUILayer *find(const VulkUI *ui, VulkUIID id)
{
        int i;

        for (i = 0; i < ui->layer_count; ++i)
                if (ui->layers[i]->id == id)
                        return ui->layers[i];
        return NULL;
}

bool vulkui_layer_is_old(const VulkUI *ui, VulkUIID id)
{
        const VulkUILayer *l = find(ui, id);

        return l && l->was && !l->closing;
}

/* something in front of it, that was already there, takes everything */
static bool blocked(const VulkUI *ui, const VulkUILayer *l)
{
        if (l->level != ui->blocked_level)
                return l->level < ui->blocked_level;
        return l->order < ui->blocked_order;
}

VulkUILayer *vulkui_layer_begin(VulkUI *ui, const VulkUILayer *what)
{
        VulkUILayer *l = find(ui, what->id);
        int i;

        if (!l) {
                if (ui->layer_count == MAX_LAYERS)
                        return NULL;
                l = calloc(1, sizeof *l);
                if (!l)
                        return NULL;
                ui->layers[ui->layer_count++] = l;
                l->id = what->id;
        }
        if (l->seen) /* twice in a frame */
                return NULL;
        if (!l->was || l->closing)
                l->order = ++ui->order;
        l->entrance = what->entrance;
        l->level = what->level;
        l->modal = what->modal;
        l->covers = what->covers;
        l->scrim = what->scrim;
        l->panel = what->panel;
        l->pivot_x = what->pivot_x;
        l->pivot_y = what->pivot_y;
        l->moved = what->moved;
        l->seen = true;
        l->closing = false;

        l->parent = ui->layer;
        memcpy(l->clips, ui->clips, sizeof l->clips);
        l->clip_count = ui->clip_count;
        l->scrolling = ui->scrolling;
        l->muted = ui->muted;

        for (i = 0; ui->layers[i] != l; ++i)
                ;
        ui->layer = i;
        ui->out = &l->list;
        ui->clip_count = 0;
        ui->scrolling = 0;
        vulkui_list_clear(&l->list);
        vulkui_mark(ui); /* the first draw */
        /* the tap that opened it must not hit it too */
        vulkui_input_mute(ui, !l->was || blocked(ui, l));
        return l;
}

bool vulkui_layers_cover(const VulkUI *ui, float x, float y)
{
        int i;

        for (i = 0; i < ui->layer_count; ++i) {
                const VulkUILayer *l = ui->layers[i];

                if (l->was && l->covers && vulkui_is_inside(l->panel, x, y))
                        return true;
        }
        return false;
}

void vulkui_layer_end(VulkUI *ui)
{
        VulkUILayer *l = ui->layers[ui->layer];

        ui->layer = l->parent;
        ui->out = l->parent >= 0 ? &ui->layers[l->parent]->list : &ui->screen;
        memcpy(ui->clips, l->clips, sizeof ui->clips);
        ui->clip_count = l->clip_count;
        ui->scrolling = l->scrolling;
        vulkui_input_mute(ui, l->muted);
}

/* ---- putting them together ---- */

static float limited_spring(VulkUI *ui, const VulkUILayer *l, int part,
                            VulkUISpring kind)
{
        bool in = !l->closing;

        return vulkui_clamp(vulkui_spring_from(ui, l->id, part, in ? 0 : 1,
                                               in ? 1 : 0, kind),
                            0, 1);
}

/* what changes while it comes in or goes out; returns whether it is gone */
static bool entrance(VulkUI *ui, const VulkUILayer *l, VulkUIChange *c,
                     float *scrim)
{
        bool in = !l->closing;
        float to = in ? 1 : 0, open, alpha = 1;

        *scrim = 0;
        if (l->entrance == ENTER_AT_ONCE)
                return !in;
        *scrim = limited_spring(ui, l, PART_FADE, VULKUI_SPRING_FLAT);
        switch (l->entrance) {
        case ENTER_FROM_BOTTOM:
        case ENTER_FROM_LEFT:
                /* passes the end a bit, but does not come back after closing */
                open = vulkui_spring_from(ui, l->id, PART_OPEN, in ? 0 : 1, to,
                                          in ? VULKUI_SPRING :
                                               VULKUI_SPRING_FLAT_SLOW);
                if (l->entrance == ENTER_FROM_BOTTOM)
                        c->dy = (1 - open) * (ui->frame.height - l->panel.y) +
                                l->moved * (in ? 1 : open);
                else
                        c->dx = (open - 1) * (l->panel.x + l->panel.w) +
                                l->moved * (in ? 1 : open);
                break;
        case ENTER_DIALOG: /* the animation of the dialogs of Android */
                open = vulkui_tween_from(ui, l->id, PART_OPEN, in ? 0 : 1, to,
                                         0.22f, VULKUI_EMPHASIZED_DECELERATE);
                alpha = vulkui_tween_from(ui, l->id, PART_X, in ? 0 : 1, to,
                                          0.15f, VULKUI_STANDARD_DECELERATE);
                c->sx = c->sy = 0.9f + 0.1f * open;
                break;
        case ENTER_GROWING:
                open = vulkui_spring_from(ui, l->id, PART_OPEN, in ? 0 : 1, to,
                                          VULKUI_SPRING_FAST);
                alpha = limited_spring(ui, l, PART_X, VULKUI_SPRING_FLAT_FAST);
                c->sx = c->sy = 0.8f + 0.2f * open;
                open = in ? open : alpha; /* nobody sees the rest */
                break;
        default:
                open = alpha =
                        limited_spring(ui, l, PART_X, VULKUI_SPRING_FLAT);
        }
        c->fade = 1 - alpha;
        return !in && *scrim <= 0 && open <= 0.001f;
}

static bool compose(VulkUI *ui, VulkUILayer *l)
{
        VulkUIRect all = { -2, -2, ui->frame.width + 4, ui->frame.height + 4 };
        VulkUIChange c = { .x = l->pivot_x, .y = l->pivot_y };
        VulkUIMark mark;
        float scrim;

        if (entrance(ui, l, &c, &scrim))
                return false;
        if (l->scrim > 0) {
                vulkui_draw_rect(ui, all, 0,
                                 vulkui_with_alpha(ui->scrim,
                                                   l->scrim * scrim));
                ui->dimmed += (1 - ui->dimmed) * l->scrim * scrim;
        }
        mark = vulkui_mark(ui);
        vulkui_list_append(ui, &l->list);
        if (c.fade > 0 || c.dx != 0 || c.dy != 0 ||
            (c.sx != 0 && (c.sx != 1 || c.sy != 1)))
                vulkui_change(ui, mark, &c);
        return true;
}

static bool before(const VulkUILayer *a, const VulkUILayer *b)
{
        return a->level != b->level ? a->level < b->level : a->order < b->order;
}

void vulkui_layers_compose(VulkUI *ui)
{
        int i, k, n = 0;

        ui->blocked_level = -1;
        ui->blocked_order = 0;
        for (i = 1; i < ui->layer_count; ++i) { /* there are only a few */
                VulkUILayer *l = ui->layers[i];

                for (k = i; k > 0 && before(l, ui->layers[k - 1]); --k)
                        ui->layers[k] = ui->layers[k - 1];
                ui->layers[k] = l;
        }
        for (i = 0; i < ui->layer_count; ++i) {
                VulkUILayer *l = ui->layers[i];

                if (!l->seen)
                        l->closing = true;
                if (l->seen && l->modal) {
                        ui->blocked_level = l->level;
                        ui->blocked_order = l->order;
                }
                l->was = l->seen;
                l->seen = false;
                if (compose(ui, l)) {
                        ui->layers[n++] = l;
                } else {
                        vulkui_list_free(&l->list);
                        free(l);
                }
        }
        ui->layer_count = n;
}

void vulkui_layers_free(VulkUI *ui)
{
        int i;

        for (i = 0; i < ui->layer_count; ++i) {
                vulkui_list_free(&ui->layers[i]->list);
                free(ui->layers[i]);
        }
        ui->layer_count = 0;
}
