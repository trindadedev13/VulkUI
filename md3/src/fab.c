/* SPDX-License-Identifier: GPL-3.0-only */
/* FloatingActionButton.kt and FloatingActionButtonMenu.kt */
#include <math.h>

#include "m3.h"

static const struct {
        float size, radius, icon;
        float pad, gap; /* of the extended ones */
        VulkUIFont font;
} sizes[] = {
        [M3_FAB_SMALL] = { 40, 12, 24, 16, 8, VULKUI_LABEL_LARGE },
        [M3_FAB_REGULAR] = { 56, 16, 24, 16, 8, VULKUI_TITLE_MEDIUM },
        [M3_FAB_MEDIUM] = { 80, 20, 28, 26, 16, VULKUI_TITLE_LARGE },
        [M3_FAB_LARGE] = { 96, 28, 36, 28, 20, VULKUI_HEADLINE_SMALL },
};

static const M3Fab plain;

static M3Surface colors(const VulkUITheme *t, M3Accent accent)
{
        M3Surface s = {
                t->primary_container, t->on_primary_container, 0, 0, 6, false
        };

        switch (accent) {
        case M3_PRIMARY_CONTAINER:
                break;
        case M3_SECONDARY_CONTAINER:
                s.container = t->secondary_container;
                s.content = t->on_secondary_container;
                break;
        case M3_TERTIARY_CONTAINER:
                s.container = t->tertiary_container;
                s.content = t->on_tertiary_container;
                break;
        case M3_PRIMARY:
                s.container = t->primary;
                s.content = t->on_primary;
                break;
        case M3_SECONDARY:
                s.container = t->secondary;
                s.content = t->on_secondary;
                break;
        case M3_TERTIARY:
                s.container = t->tertiary;
                s.content = t->on_tertiary;
        }
        return s;
}

bool m3_fab(VulkUI *ui, VulkUIID id, VulkUIRect area, VulkUIIcon icon,
            const M3Fab *o)
{
        float margin, size, wide, open = 0, alpha = 0, shown, seen, radius, x;
        VulkUIRect r;
        M3Surface s;
        VulkUIMark mark;
        bool clicked, extended;

        o = o ? o : &plain;
        margin = vulkui_dp(ui, o->margin > 0 ? o->margin : 16);
        size = wide = vulkui_dp(ui, sizes[o->size].size);
        extended = o->label && !o->collapsed;
        if (o->label) {
                M3Label l = { icon, sizes[o->size].icon, sizes[o->size].gap,
                              sizes[o->size].font, o->label };

                open = vulkui_spring(ui, id, PART_OPEN, extended ? 1 : 0,
                                     VULKUI_SPRING_FAST);
                alpha = m3_fraction(ui, id, PART_FADE, extended,
                                    VULKUI_SPRING_FLAT_FAST);
                wide = vulkui_lerp(
                        size,
                        fmaxf(vulkui_dp(ui, 80),
                              m3_label_width(ui, &l) +
                                      2 * vulkui_dp(ui, sizes[o->size].pad)),
                        open);
        }
        r.w = fmaxf(wide, size * 0.5f);
        r.h = size;
        r.x = area.x + area.w - margin - r.w;
        r.y = area.y + area.h - margin - r.h;
        clicked = !o->hidden && vulkui_clicked(ui, id, r);

        shown = vulkui_spring(ui, id, PART_SIZE, o->hidden ? 0.2f : 1,
                              VULKUI_SPRING_FAST);
        seen = m3_fraction(ui, id, PART_X, !o->hidden, VULKUI_SPRING_FLAT_FAST);
        if (seen <= 0)
                return false;
        mark = vulkui_mark(ui);
        s = colors(vulkui_theme(ui), o->color);
        s.elevation = m3_elevation(ui, id, 6, 8);
        radius = vulkui_dp_exact(ui, sizes[o->size].radius);
        m3_round_surface(ui, id, r, radius, &s);

        /* the icon starts in the middle and goes to the side */
        x = vulkui_lerp(size / 2,
                        vulkui_dp(ui,
                                  sizes[o->size].pad + sizes[o->size].icon / 2),
                        vulkui_clamp(open, 0, 1));
        vulkui_icon_at(ui, icon, r.x + x, r.y + r.h / 2,
                       vulkui_dp(ui, sizes[o->size].icon), 0, s.content);
        if (alpha > 0) {
                VulkUIRect text = r;

                text.x +=
                        vulkui_dp(ui, sizes[o->size].pad + sizes[o->size].icon +
                                              sizes[o->size].gap);
                text.w = area.w;
                vulkui_push_round_clip(ui, r, radius);
                vulkui_label(ui, sizes[o->size].font, text, VULKUI_LEFT,
                             vulkui_faded(s.content, alpha), o->label, false);
                vulkui_pop_clip(ui);
        }
        if (shown != 1 || seen < 1) {
                VulkUIChange c = { .x = r.x + r.w, .y = r.y + r.h };

                c.sx = c.sy = shown;
                c.fade = 1 - seen;
                vulkui_change(ui, mark, &c);
        }
        return clicked;
}

/* ---- the menu ---- */

static bool menu_item(VulkUI *ui, VulkUIID id, float right, float y,
                      const M3Item *item, bool shown)
{
        const VulkUITheme *t = vulkui_theme(ui);
        M3Label l = { item->icon, 24, 8, VULKUI_TITLE_MEDIUM, item->label };
        M3Surface s = { .container = t->primary_container,
                        .content = t->on_primary_container,
                        .elevation = 6 };
        float open = vulkui_spring_from(ui, id, PART_OPEN, 0, shown ? 1 : 0,
                                        VULKUI_SPRING_FAST);
        float seen = vulkui_clamp(vulkui_spring_from(ui, id, PART_FADE, 0,
                                                     shown ? 1 : 0,
                                                     VULKUI_SPRING_FLAT_FAST),
                                  0, 1);
        float w = m3_label_width(ui, &l) + vulkui_dp(ui, 48);
        VulkUIRect r = { 0, y, w * fmaxf(open, 0), vulkui_dp(ui, 56) }, text;
        VulkUIMark mark;
        VulkUIChange c = { .fade = 1 - seen };
        bool clicked;

        if (seen <= 0 || r.w <= 0)
                return false;
        r.x = right - r.w;
        clicked = shown && vulkui_clicked(ui, id, r);
        mark = vulkui_mark(ui);
        m3_round_surface(ui, id, r, r.h / 2, &s);
        text = r;
        text.x = right - w;
        text.w = w;
        vulkui_push_round_clip(ui, r, r.h / 2);
        m3_label(ui, text, &l, s.content, s.content);
        vulkui_pop_clip(ui);
        if (seen < 1)
                vulkui_change(ui, mark, &c);
        return clicked;
}

int m3_fab_menu(VulkUI *ui, VulkUIID id, VulkUIRect area, VulkUIIcon icon,
                const M3Item *items, int n, bool *open)
{
        const VulkUITheme *t = vulkui_theme(ui);
        VulkUIID item = m3_item(id, 0);
        float margin = vulkui_dp(ui, 16), size = vulkui_dp(ui, 56), at, y;
        float right = area.x + area.w - margin, k;
        VulkUIRect r = { right - size, area.y + area.h - margin - size, size,
                         size };
        M3Surface s = { .elevation = 6 };
        int i, clicked = -1;

        if (vulkui_clicked(ui, id, r))
                *open = !*open;
        if (*open && vulkui_back_pressed(ui))
                *open = false;

        /* they appear one after the other, from the bottom */
        at = vulkui_spring(ui, id, PART_ON, *open ? (float)n : 0,
                           VULKUI_SPRING_FLAT_SLOW);
        y = r.y - vulkui_dp(ui, 16);
        for (i = n - 1; i >= 0; --i) {
                item = m3_item(id, i);
                y -= vulkui_dp(ui, 56);
                if (menu_item(ui, item, right, y, &items[i],
                              at > (float)(n - 1 - i) + 0.5f))
                        clicked = i;
                y -= vulkui_dp(ui, 4);
        }
        if (clicked >= 0)
                *open = false;

        /* the button becomes a circle with an X */
        k = vulkui_spring(ui, id, PART_OPEN, *open ? 1 : 0, VULKUI_SPRING_FAST);
        s.container = vulkui_mix(t->primary_container, t->primary,
                                 vulkui_clamp(k, 0, 1));
        s.content = k > 0.5f ? t->on_primary : t->on_primary_container;
        m3_round_surface(
                ui, id, r,
                vulkui_clamp(vulkui_lerp(vulkui_dp(ui, 16), size / 2, k), 0,
                             size / 2),
                &s);
        vulkui_icon_at(ui, k > 0.5f ? VULKUI_ICON_CLOSE : icon, r.x + size / 2,
                       r.y + size / 2, vulkui_dp(ui, vulkui_lerp(24, 20, k)), 0,
                       s.content);
        return clicked;
}
