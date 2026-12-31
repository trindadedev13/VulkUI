/* SPDX-License-Identifier: GPL-3.0-only */
/* The button turns into the menu, and the menu into the button. */
#include <math.h>

#include "lg.h"

#define ROW 46 /* dp */
#define PAD 8
#define RADIUS 30
#define DIVIDER 17

static float width_of(const VulkUI *ui, const GlassItem *items, int n)
{
        float w = vulkui_dp(ui, 180);
        int i;

        for (i = 0; i < n; ++i)
                w = fmaxf(w, vulkui_text_width(ui, VULKUI_GLASS_BODY,
                                               items[i].label) +
                                     vulkui_dp(ui, 2 * 22 + 2 * 34));
        return fminf(w, vulkui_dp(ui, 280));
}

static float height_of(const VulkUI *ui, const GlassItem *items, int n)
{
        float h = 2 * vulkui_dp(ui, PAD);
        int i;

        for (i = 0; i < n; ++i)
                h += vulkui_dp(ui, ROW) +
                     (i > 0 && items[i].divider ? vulkui_dp(ui, DIVIDER) : 0);
        return h;
}

/* over the anchor, from the corner of it that is closest to the one of the
 * screen */
static VulkUIRect place(const VulkUI *ui, VulkUIRect a, float w, float h)
{
        const VulkUIFrame *f = &ui->frame;
        float margin = vulkui_dp(ui, 8);
        float bottom = f->height - fmaxf(f->inset_bottom, f->inset_keyboard);
        VulkUIRect r = { a.x, a.y, w, h };

        /* the rest of a long one scrolls */
        r.h = h = fminf(h, bottom - f->inset_top - 2 * margin);

        if (a.x + a.w / 2 > f->width / 2)
                r.x = a.x + a.w - w;
        if (a.y + h > bottom - margin)
                r.y = a.y + a.h - h;
        r.x = vulkui_clamp(r.x, margin, fmaxf(margin, f->width - w - margin));
        r.y = vulkui_clamp(r.y, f->inset_top + margin,
                           fmaxf(f->inset_top + margin, bottom - h - margin));
        return r;
}

static bool draw_item(VulkUI *ui, VulkUIID id, VulkUIRect r,
                      const GlassItem *item)
{
        const GlassTheme *t = glass_theme(ui);
        VulkUIColor c = item->disabled    ? t->tertiary :
                        item->destructive ? t->red :
                                            t->label;
        bool clicked = vulkui_clicked(ui, id, r) && !item->disabled;
        float side = vulkui_dp(ui, 14), icon = vulkui_dp(ui, 22);
        float held = vulkui_spring(ui, id, PART_PRESS,
                                   (vulkui_is_held(ui, id) ||
                                    vulkui_is_hovered(ui, id)) &&
                                                   !item->disabled ?
                                           1 :
                                           0,
                                   VULKUI_SPRING_FLAT);

        vulkui_draw_rect(ui, r, r.h / 2, vulkui_faded(t->fill, held));
        r.x += side;
        r.w -= 2 * side;
        if (item->on || item->icon)
                vulkui_icon_at(ui, item->on ? VULKUI_ICON_CHECK : item->icon,
                               r.x + icon / 2, r.y + r.h / 2, icon, 0, c);
        r.x += icon + vulkui_dp(ui, 12);
        r.w -= icon + vulkui_dp(ui, 12);
        vulkui_label(ui, VULKUI_GLASS_BODY, r, VULKUI_LEFT, c, item->label,
                     false);
        return clicked;
}

int glass_menu(VulkUI *ui, VulkUIID id, VulkUIRect anchor,
               const GlassItem *items, int n, bool *open)
{
        const GlassTheme *t = glass_theme(ui);
        float part =
                vulkui_spring(ui, id, PART_OPEN, *open ? 1 : 0, VULKUI_SPRING);
        float seen = vulkui_clamp(part, 0, 1), radius, y, alpha;
        float pad = vulkui_dp(ui, PAD);
        VulkUIRect all, now;
        VulkUILayer what = { .id = id,
                             .entrance = ENTER_AT_ONCE,
                             .level = LEVEL_MENU,
                             .modal = *open };
        VulkUIID list = vulkui_sub_id(id, 0x71);
        VulkUIColumn column;
        VulkUIMark mark;
        int i, clicked = -1;
        bool scrolls;

        if (!*open && seen <= 0.01f)
                return -1;
        all = place(ui, anchor, width_of(ui, items, n),
                    height_of(ui, items, n));
        now.x = vulkui_lerp(anchor.x, all.x, part);
        now.y = vulkui_lerp(anchor.y, all.y, part);
        now.w = fmaxf(vulkui_lerp(anchor.w, all.w, part), 1);
        now.h = fmaxf(vulkui_lerp(anchor.h, all.h, part), 1);
        radius = vulkui_lerp(fminf(anchor.w, anchor.h) / 2,
                             vulkui_dp(ui, RADIUS), seen);
        what.panel = now;
        if (!vulkui_layer_begin(ui, &what))
                return -1;
        if (*open && glass_outside(ui, id, all))
                *open = false;

        /* the last part of the way back is the button that shows through */
        alpha = vulkui_clamp(seen * 5, 0, 1);
        mark = vulkui_mark(ui);
        glass_surface(ui, now, radius, GLASS_REGULAR);
        vulkui_change(ui, mark, &(VulkUIChange){ .fade = 1 - alpha });
        vulkui_push_round_clip(ui, now, fminf(radius, now.h / 2));
        mark = vulkui_mark(ui);
        scrolls = height_of(ui, items, n) > all.h + 1;
        column = (VulkUIColumn){ all.x, all.y, all.w, 0 };
        if (scrolls)
                column = vulkui_scroll_begin(ui, list, all, 0);
        y = column.y + pad;
        for (i = 0; i < n; ++i) {
                VulkUIRect r = { all.x + pad, y, all.w - 2 * pad,
                                 vulkui_dp(ui, ROW) };

                if (i > 0 && items[i].divider) {
                        float space = vulkui_dp(ui, DIVIDER);
                        float thin =
                                fmaxf(1, roundf(vulkui_dp_exact(ui, 0.5f)));

                        vulkui_draw_rect(ui,
                                         (VulkUIRect){ r.x + vulkui_dp(ui, 14),
                                                       r.y + space / 2,
                                                       r.w - vulkui_dp(ui, 28),
                                                       thin },
                                         0, t->separator);
                        r.y += space;
                }
                if (draw_item(ui, vulkui_sub_id(id, (uint32_t)i + 1), r,
                              &items[i]) &&
                    *open)
                        clicked = i;
                y = r.y + r.h;
        }
        if (scrolls) {
                column.y = y + pad;
                vulkui_scroll_end(ui, list, &column);
        }
        /* they come with it */
        vulkui_change(ui, mark,
                      &(VulkUIChange){ .x = all.x,
                                       .y = all.y,
                                       .sx = now.w / all.w,
                                       .sy = now.h / all.h,
                                       .dx = now.x - all.x,
                                       .dy = now.y - all.y,
                                       .fade = 1 - seen * seen });
        vulkui_pop_clip(ui);
        if (clicked >= 0)
                *open = false;
        vulkui_layer_end(ui);
        return clicked;
}
