/* SPDX-License-Identifier: GPL-3.0-only */
/* AppBar.kt */
#include <math.h>

#include "m3.h"

#define COLLAPSED 64 /* dp */

typedef struct Sizes {
        float height, bottom; /* dp; bottom: from it to the last baseline */
        VulkUIFont title, subtitle;
} Sizes;

static const M3AppBar plain;

static bool is_tall(const M3AppBar *o)
{
        return o->style == M3_BAR_MEDIUM || o->style == M3_BAR_LARGE;
}

static Sizes sizes_of(const M3AppBar *o)
{
        static const Sizes small = { COLLAPSED, 0, VULKUI_TITLE_LARGE,
                                     VULKUI_LABEL_MEDIUM };
        static const Sizes medium = { 112, 24, VULKUI_HEADLINE_SMALL,
                                      VULKUI_LABEL_LARGE };
        static const Sizes large = { 152, 28, VULKUI_HEADLINE_MEDIUM,
                                     VULKUI_TITLE_MEDIUM };
        Sizes s;

        if (!is_tall(o))
                return small;
        s = o->style == M3_BAR_MEDIUM ? medium : large;
        if (o->flexible || o->subtitle) {
                bool is_medium = o->style == M3_BAR_MEDIUM;

                s.title = is_medium ? VULKUI_HEADLINE_MEDIUM :
                                      VULKUI_DISPLAY_SMALL;
                if (is_medium)
                        s.height = o->subtitle ? 136 : 112;
                else
                        s.height = o->subtitle ? 152 : 120;
        }
        return s;
}

/* how much of it can go away */
static float range_of(const VulkUI *ui, const M3AppBar *o)
{
        if (is_tall(o))
                return vulkui_dp(ui, sizes_of(o).height - COLLAPSED);
        return o->hides ? vulkui_dp(ui, COLLAPSED) : 0;
}

VulkUIRect m3_app_bar_page(const VulkUI *ui, VulkUIRect area, const M3AppBar *o)
{
        float covered = ui->frame.inset_top + vulkui_dp(ui, COLLAPSED);

        if (o && o->hides && !is_tall(o))
                covered = ui->frame.inset_top;
        area.y += covered;
        area.h -= covered;
        return area;
}

float m3_app_bar_space(const VulkUI *ui, const M3AppBar *o)
{
        return range_of(ui, o ? o : &plain);
}

/* Nobody is moving the list, and the bar is between its two sizes: it goes to
 * the closest one. *at is what moves. */
static void settle(VulkUI *ui, VulkUIID id, bool still, float *at, float to)
{
        VulkUIMemory *m = vulkui_remember(ui, id);

        if (!m)
                return;
        if (!still || *at == to) {
                m->i[0] = 0;
                return;
        }
        if (!m->i[0]) {
                m->i[0] = 1;
                vulkui_spring_put(ui, id, PART_Y, *at, 0);
        }
        *at = vulkui_spring(ui, id, PART_Y, to, VULKUI_SPRING_FLAT);
}

/* how much of it went away, in pixels; *under: the list is behind it */
static float hidden(VulkUI *ui, VulkUIID id, const M3AppBar *o, bool *under)
{
        float range = range_of(ui, o), limit, at, now;
        const VulkUIMemory *list;
        VulkUIMemory *m;
        bool still;

        *under = false;
        if (!o->list)
                return 0;
        now = at = vulkui_scroll_offset(ui, o->list, &limit);
        list = vulkui_remember(ui, o->list);
        still = list && list->fling == 0 && ui->held != o->list &&
                !ui->real.down;
        m = vulkui_remember(ui, id);
        if (!m)
                return 0;
        if (is_tall(o)) {
                /* it is a part of the list that stays */
                still = still && (m->f[0] == at || m->i[0]) && at < range &&
                        limit >= range;
                settle(ui, id, still, &at, at < range / 2 ? 0 : range);
                if (at != now)
                        vulkui_scroll_to(ui, o->list, at);
                m = vulkui_remember(ui, id);
                if (m)
                        m->f[0] = at;
                *under = at > range;
                return fminf(at, range);
        }
        *under = at > 0;
        if (!o->hides)
                return 0;
        now = vulkui_clamp(m->f[1] + at - m->f[0], 0, range);
        still = still && (m->f[0] == at || m->i[0]);
        m->f[0] = at;
        settle(ui, id, still, &now, now < range / 2 || at < range ? 0 : range);
        m = vulkui_remember(ui, id);
        if (m)
                m->f[1] = now;
        *under = at > now;
        return now;
}

/* the title with its subtitle, one over the other */
static void draw_title(VulkUI *ui, VulkUIRect r, const char *title,
                       const M3AppBar *o, const Sizes *s, float alpha)
{
        const VulkUITheme *t = vulkui_theme(ui);
        VulkUIAlign align = o->style == M3_BAR_CENTERED ? VULKUI_CENTER :
                                                          VULKUI_LEFT;

        if (alpha <= 0)
                return;
        r.h = vulkui_line_height(ui, s->title);
        vulkui_label(ui, s->title, r, align, vulkui_faded(t->on_surface, alpha),
                     title, false);
        if (!o->subtitle)
                return;
        r.y += r.h;
        r.h = vulkui_line_height(ui, s->subtitle);
        vulkui_label(ui, s->subtitle, r, align,
                     vulkui_faded(t->on_surface_variant, alpha), o->subtitle,
                     false);
}

static float title_height(const VulkUI *ui, const M3AppBar *o, const Sizes *s)
{
        return vulkui_line_height(ui, s->title) +
               (o->subtitle ? vulkui_line_height(ui, s->subtitle) : 0);
}

static int draw_icons(VulkUI *ui, VulkUIID id, VulkUIRect r, const M3AppBar *o)
{
        float cell = vulkui_dp(ui, 48), size = vulkui_dp(ui, 40);
        VulkUIRect at = { r.x + vulkui_dp(ui, 4), r.y, cell, r.h };
        int i, clicked = -1;

        if (o->icon) {
                M3IconButton look = { .content = vulkui_theme(ui)->on_surface };

                if (m3_icon_button(ui, vulkui_sub_id(id, 1),
                                   vulkui_middle(at, size, size), o->icon,
                                   &look))
                        clicked = M3_NAVIGATION;
        }
        at.x = r.x + r.w - vulkui_dp(ui, 4) - (float)o->n * cell;
        for (i = 0; i < o->n; ++i) {
                const M3Item *item = &o->actions[i];
                M3IconButton look = {
                        .content = vulkui_theme(ui)->on_surface_variant,
                        .disabled = item->disabled
                };
                VulkUIRect icon =
                        vulkui_middle(at, vulkui_dp(ui, 24), vulkui_dp(ui, 24));

                if (m3_icon_button(ui, m3_item(id, i),
                                   vulkui_middle(at, size, size), item->icon,
                                   &look))
                        clicked = i;
                if (item->badge)
                        m3_badge(ui, icon, item->badge);
                if (item->label)
                        m3_tooltip(ui, m3_item(id, i),
                                   vulkui_middle(at, size, size), item->label);
                at.x += cell;
        }
        return clicked;
}

int m3_app_bar(VulkUI *ui, VulkUIID id, VulkUIRect area, const char *title,
               const M3AppBar *o)
{
        static const M3AppBar one_row;
        const VulkUITheme *t = vulkui_theme(ui);
        float inset = ui->frame.inset_top, gone, part, top_alpha = 1, h;
        float row = vulkui_dp(ui, COLLAPSED), start, end;
        Sizes s, small = sizes_of(&one_row);
        VulkUIColor color;
        VulkUIRect bar = area, r;
        bool under;
        int clicked;

        o = o ? o : &plain;
        s = sizes_of(o);
        gone = hidden(ui, id, o, &under);
        h = vulkui_dp(ui, s.height) - gone;
        if (is_tall(o)) {
                static const float show[4] = { 0.8f, 0, 0.8f, 0.15f };
                static const float tint[4] = { 0.4f, 0, 1, 1 };

                part = gone / fmaxf(range_of(ui, o), 1);
                color = vulkui_mix(t->surface, t->surface_container,
                                   vulkui_bezier(tint, part));
                top_alpha = vulkui_bezier(show, part);
        } else {
                part = 0;
                color = vulkui_mix(t->surface, t->surface_container,
                                   m3_fraction(ui, id, PART_COLOR, under,
                                               VULKUI_SPRING_FLAT));
        }
        bar.h = inset + h;
        vulkui_clicked(ui, id, bar); /* nothing goes through it */
        vulkui_draw_rect(ui, bar, 0, color);

        /* the one that hides slides under the status bar */
        r = bar;
        r.y += inset;
        r.h = h;
        vulkui_push_clip(ui, r);
        r.h = row;
        if (!is_tall(o))
                r.y -= gone / 2;
        start = vulkui_dp(ui, o->icon ? 56 : 16);
        end = vulkui_dp(ui, o->n > 0 ? 8 + 48 * (float)o->n : 16);
        clicked = draw_icons(ui, id, r, o);
        r.y += (row - title_height(ui, o, &small)) / 2;
        if (o->style == M3_BAR_CENTERED) {
                float w = vulkui_text_width(ui, small.title, title) + 1, x;

                if (o->subtitle)
                        w = fmaxf(w, vulkui_text_width(ui, small.subtitle,
                                                       o->subtitle) +
                                             1);
                /* in the middle of the bar, unless something is there */
                w = fminf(w, area.w - start - end);
                x = area.x + (area.w - w) / 2;
                r.x = vulkui_clamp(x, area.x + start,
                                   area.x + area.w - end - w);
                r.w = w;
        } else {
                r.x += start;
                r.w -= start + end;
        }
        draw_title(ui, r, title, o, &small, top_alpha);
        vulkui_pop_clip(ui);

        if (is_tall(o) && h > row) {
                VulkUIFont last = o->subtitle ? s.subtitle : s.title;

                r = bar;
                r.y += inset + row;
                r.h = h - row;
                vulkui_push_clip(ui, r);
                r.x += vulkui_dp(ui, 16);
                r.w -= vulkui_dp(ui, 32);
                /* the last baseline is at a certain distance of the end */
                r.y = bar.y + bar.h - vulkui_dp(ui, s.bottom) -
                      vulkui_baseline(ui, last, 0,
                                      vulkui_line_height(ui, last)) -
                      (o->subtitle ? vulkui_line_height(ui, s.title) : 0);
                draw_title(ui, r, title, o, &s, 1 - part);
                vulkui_pop_clip(ui);
        }
        return clicked;
}

/* ---- at the bottom ---- */

float m3_bottom_app_bar_height(const VulkUI *ui, const M3BottomBar *o)
{
        return vulkui_dp(ui, o && o->flexible ? 64 : 80) +
               ui->frame.inset_bottom;
}

int m3_bottom_app_bar(VulkUI *ui, VulkUIID id, VulkUIRect area,
                      const M3Item *items, int n, const M3BottomBar *o)
{
        static const M3BottomBar usual;
        float size = vulkui_dp(ui, 40), cell = vulkui_dp(ui, 48), space = 0;
        VulkUIRect bar = area, r;
        int i, clicked = -1;

        o = o ? o : &usual;
        bar.h = m3_bottom_app_bar_height(ui, o);
        bar.y = area.y + area.h - bar.h;
        vulkui_clicked(ui, id, bar);
        vulkui_draw_rect(ui, bar, 0, vulkui_theme(ui)->surface_container);
        r = bar;
        r.h -= ui->frame.inset_bottom;
        if (o->flexible) {
                float room = bar.w - vulkui_dp(ui, 32);

                r.x += vulkui_dp(ui, 16);
                if (o->fab)
                        room -= vulkui_dp(ui, 56);
                if (n + (o->fab != 0) > 1)
                        space = (room - (float)n * cell) /
                                (float)(n - 1 + (o->fab != 0));
        } else {
                r.x += vulkui_dp(ui, 4);
                r.y += vulkui_dp(ui, 4);
                r.h -= vulkui_dp(ui, 4);
        }
        r.w = cell;
        for (i = 0; i < n; ++i) {
                M3IconButton look = { .disabled = items[i].disabled,
                                      .toggle = items[i].on,
                                      .on = items[i].on };

                if (m3_icon_button(ui, m3_item(id, i),
                                   vulkui_middle(r, size, size), items[i].icon,
                                   &look))
                        clicked = i;
                r.x += cell + space;
        }
        if (o->fab) {
                float fab = vulkui_dp(ui, 56), corner = vulkui_dp(ui, 16);
                M3Surface look = {
                        .container = vulkui_theme(ui)->secondary_container,
                        .content = vulkui_theme(ui)->on_secondary_container
                };
                VulkUIID button = vulkui_sub_id(id, 2);

                r.w = r.h = fab;
                r.x = bar.x + bar.w - vulkui_dp(ui, 16) - fab;
                r.y = bar.y + vulkui_dp(ui, o->flexible ? 4 : 12);
                if (vulkui_clicked(ui, button, r))
                        clicked = n;
                m3_round_surface(ui, button, r, corner, &look);
                vulkui_icon_at(ui, o->fab, r.x + fab / 2, r.y + fab / 2,
                               vulkui_dp(ui, 24), 0, look.content);
        }
        return clicked;
}
