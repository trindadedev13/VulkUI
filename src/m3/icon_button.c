/* SPDX-License-Identifier: GPL-3.0-only */
/* IconButton.kt */
#include <math.h>

#include "m3.h"

static const struct {
        float height, icon, border;
        float square, pressed; /* corners */
        float space[3]; /* at each side of the icon: uniform, narrow, wide */
} sizes[] = {
        [M3_XSMALL] = { 32, 20, 1, 12, 8, { 6, 4, 10 } },
        [M3_SMALL] = { 40, 24, 1, 12, 8, { 8, 4, 14 } },
        [M3_MEDIUM] = { 56, 24, 1, 16, 12, { 16, 12, 24 } },
        [M3_LARGE] = { 96, 32, 2, 28, 16, { 32, 16, 48 } },
        [M3_XLARGE] = { 136, 40, 3, 28, 16, { 48, 32, 72 } },
};

static const M3IconButton plain;

float m3_icon_button_width(const VulkUI *ui, const M3IconButton *o)
{
        o = o ? o : &plain;
        return vulkui_dp(ui, sizes[o->size].icon +
                                     2 * sizes[o->size].space[o->width]);
}

static M3Surface colors(const VulkUI *ui, const M3IconButton *o)
{
        const VulkUITheme *t = vulkui_theme(ui);
        M3Surface s = { .disabled = o->disabled };
        bool off = o->toggle && !o->on, on = o->toggle && o->on;

        switch (o->style) {
        case M3_ICON_STANDARD:
                s.content = on  ? t->primary :
                            off ? t->on_surface_variant :
                                  t->on_surface;
                break;
        case M3_ICON_FILLED:
                s.container = off ? t->surface_container : t->primary;
                s.content = off ? t->on_surface_variant : t->on_primary;
                break;
        case M3_ICON_TONAL:
                s.container = on ? t->secondary : t->secondary_container;
                s.content = on ? t->on_secondary : t->on_secondary_container;
                break;
        case M3_ICON_OUTLINED:
                s.container = on ? t->inverse_surface : 0;
                s.content = on  ? t->inverse_on_surface :
                            off ? t->on_surface_variant :
                                  t->on_surface;
                s.outline = off ? t->outline_variant : t->on_surface;
                s.border = on ? 0 : vulkui_border(ui, sizes[o->size].border);
        }
        if (o->content)
                s.content = o->content;
        if (o->disabled) {
                if (s.container)
                        s.container = vulkui_faded(t->on_surface,
                                                   M3_DISABLED_CONTAINER);
                s.content = vulkui_faded(t->on_surface, M3_DISABLED);
                s.outline = s.content;
        }
        return s;
}

bool m3_icon_button(VulkUI *ui, VulkUIID id, VulkUIRect r, VulkUIIcon icon,
                    const M3IconButton *o)
{
        M3Surface s;
        float full, radius;
        bool clicked, pill;

        o = o ? o : &plain;
        r = m3_natural(r, m3_icon_button_width(ui, o),
                       vulkui_dp(ui, sizes[o->size].height));
        clicked = vulkui_clicked(ui, id, m3_touch_area(ui, r)) && !o->disabled;
        s = colors(ui, o);

        full = fminf(r.w, r.h) / 2;
        pill = o->square == (o->toggle && o->on);
        radius = pill ? full :
                        fminf(full, vulkui_dp_exact(ui, sizes[o->size].square));
        if (vulkui_is_held(ui, id) && !o->disabled)
                radius = vulkui_dp_exact(ui, sizes[o->size].pressed);
        radius = vulkui_clamp(m3_size(ui, id, PART_PRESS, radius,
                                      VULKUI_SPRING_FLAT),
                              0, full);
        m3_round_surface(ui, id, r, radius, &s);
        if (o->toggle && o->on)
                icon |= VULKUI_ICON_FILLED;
        vulkui_icon_at(ui, icon, r.x + r.w / 2, r.y + r.h / 2,
                       vulkui_dp(ui, sizes[o->size].icon), 0, s.content);
        return clicked;
}
