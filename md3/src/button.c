/* SPDX-License-Identifier: GPL-3.0-only */
/* Buttons, their groups and split buttons: Button.kt, ToggleButton.kt,
 * ButtonGroup.kt, SplitButton.kt and SegmentedButton.kt. */
#include <math.h>
#include <string.h>

#include "m3.h"

static const struct ButtonSize {
        float height, icon, gap, pad, border;
        float square, pressed; /* corners */
        VulkUIFont font;
} sizes[] = {
        [M3_XSMALL] = { 32, 20, 4, 12, 1, 12, 8, VULKUI_LABEL_LARGE },
        [M3_SMALL] = { 40, 20, 8, 16, 1, 12, 8, VULKUI_LABEL_LARGE },
        [M3_MEDIUM] = { 56, 24, 8, 24, 1, 16, 12, VULKUI_TITLE_MEDIUM },
        [M3_LARGE] = { 96, 32, 12, 48, 2, 28, 16, VULKUI_HEADLINE_SMALL },
        [M3_XLARGE] = { 136, 40, 16, 64, 3, 28, 16, VULKUI_HEADLINE_LARGE },
};

static const M3Button plain;

static M3Label label_of(const char *label, const M3Button *o)
{
        const struct ButtonSize *s = &sizes[o->size];
        M3Label l = { o->icon, s->icon, s->gap, s->font, label };

        return l;
}

float m3_button_height(const VulkUI *ui, M3Size size)
{
        return vulkui_dp(ui, sizes[size].height);
}

float m3_button_width(const VulkUI *ui, const char *label, const M3Button *o)
{
        M3Label l;

        o = o ? o : &plain;
        l = label_of(label, o);
        return fmaxf(vulkui_dp(ui, o->toggle ? 0 : 58),
                     m3_label_width(ui, &l) +
                             2 * vulkui_dp(ui, sizes[o->size].pad));
}

/* the colors of a style, as it is now */
static M3Surface colors(VulkUI *ui, VulkUIID id, const M3Button *o)
{
        const VulkUITheme *t = vulkui_theme(ui);
        M3Surface s = { .disabled = o->disabled };
        bool off = o->toggle && !o->on, on = o->toggle && o->on;

        switch (o->style) {
        case M3_FILLED:
                s.container = off ? t->surface_container : t->primary;
                s.content = off ? t->on_surface_variant : t->on_primary;
                break;
        case M3_TONAL:
                s.container = on ? t->secondary : t->secondary_container;
                s.content = on ? t->on_secondary : t->on_secondary_container;
                break;
        case M3_ELEVATED:
                s.container = on ? t->primary : t->surface_container_low;
                s.content = on ? t->on_primary : t->primary;
                break;
        case M3_OUTLINED:
                s.container = on ? t->inverse_surface : 0;
                s.content = on ? t->inverse_on_surface : t->on_surface_variant;
                s.outline = t->outline_variant;
                s.border = on ? 0 : vulkui_border(ui, sizes[o->size].border);
                break;
        case M3_TEXT:
                s.content = t->primary;
        }
        if (o->container)
                s.container = o->container;
        if (o->content)
                s.content = o->content;
        if (o->disabled) {
                bool tonal = o->style == M3_TONAL && !o->toggle;

                if (s.container)
                        s.container = vulkui_faded(
                                t->on_surface,
                                tonal ? 0.12f : M3_DISABLED_CONTAINER);
                s.outline =
                        vulkui_faded(t->outline_variant, M3_DISABLED_CONTAINER);
                s.content = vulkui_faded(tonal ? t->on_surface :
                                                 t->on_surface_variant,
                                         M3_DISABLED);
                return s;
        }
        if (o->style == M3_ELEVATED)
                s.elevation = m3_elevation(ui, id, 1, 3);
        else if (o->style == M3_FILLED || o->style == M3_TONAL)
                s.elevation = m3_elevation(ui, id, 0, 1);
        return s;
}

/* the corners change while it is pressed, and when it is on */
static float radius_of(VulkUI *ui, VulkUIID id, VulkUIRect r, const M3Button *o)
{
        const struct ButtonSize *s = &sizes[o->size];
        float full = r.h / 2,
              square = fminf(vulkui_dp_exact(ui, s->square), full);
        bool pill = o->square == (o->toggle && o->on);
        float to = pill ? full : square;

        if (vulkui_is_held(ui, id) && !o->disabled)
                to = vulkui_dp_exact(ui, s->pressed);
        return vulkui_clamp(m3_size(ui, id, PART_PRESS, to,
                                    o->toggle ? VULKUI_SPRING_FAST :
                                                VULKUI_SPRING_FLAT),
                            0, full);
}

bool m3_button(VulkUI *ui, VulkUIID id, VulkUIRect r, const char *label,
               const M3Button *o)
{
        M3Surface s;
        M3Label l;
        bool clicked;

        o = o ? o : &plain;
        r = m3_natural(r, m3_button_width(ui, label, o),
                       m3_button_height(ui, o->size));
        clicked = vulkui_clicked(ui, id, m3_touch_area(ui, r)) && !o->disabled;
        s = colors(ui, id, o);
        m3_round_surface(ui, id, r, radius_of(ui, id, r, o), &s);
        l = label_of(label, o);
        m3_label(ui, vulkui_inset(r, vulkui_dp(ui, 8)), &l, s.content,
                 s.content);
        return clicked;
}

/* ---- groups ---- */

#define MAX_BUTTONS 16

/* the one that is pressed gets wider, and the ones next to it narrower */
static void push_neighbors(VulkUI *ui, VulkUIID id, int n, float limit,
                           const float wide[MAX_BUTTONS],
                           float width[MAX_BUTTONS])
{
        int i;

        for (i = 0; i < n; ++i) {
                VulkUIID item = m3_item(id, i);
                float t = vulkui_spring(ui, item, PART_W,
                                        vulkui_is_held(ui, item) ? 1 : 0,
                                        VULKUI_SPRING_FAST);
                bool left = i > 0, right = i < n - 1;
                float by = 0.15f * wide[i] / (left && right ? 2 : 1);

                by = t * fminf(by, limit);
                if (left)
                        width[i - 1] -= by;
                if (right)
                        width[i + 1] -= by;
                width[i] += by * (float)(left + right);
        }
}

/* inner corners: 8 dp, or 4 when pressed, or round when it is on */
static void connected_radii(VulkUI *ui, VulkUIID id, VulkUIRect r, bool first,
                            bool last, bool on, float radii[4])
{
        float full = r.h / 2, inner = vulkui_dp(ui, 8);

        if (on)
                inner = full;
        if (vulkui_is_held(ui, id))
                inner = vulkui_dp(ui, 4);
        inner = vulkui_clamp(m3_size(ui, id, PART_PRESS, inner,
                                     VULKUI_SPRING_FAST),
                             0, full);
        radii[0] = radii[3] = first ? full : inner;
        radii[1] = radii[2] = last ? full : inner;
}

int m3_button_group(VulkUI *ui, VulkUIID id, VulkUIRect r,
                    const M3ButtonGroup *o)
{
        const struct ButtonSize *s = &sizes[o->size];
        float gap = vulkui_dp(ui, o->connected ? 2 : 12), x = r.x;
        float wide[MAX_BUTTONS], width[MAX_BUTTONS];
        int i, clicked = -1, n = o->n < MAX_BUTTONS ? o->n : MAX_BUTTONS;

        r = m3_natural(r, 0, vulkui_dp(ui, s->height));
        for (i = 0; i < n; ++i)
                wide[i] = width[i] = vulkui_split(r, i, n, gap).w;
        if (!o->connected && !o->disabled)
                push_neighbors(ui, id, n, vulkui_dp(ui, s->pad), wide, width);
        for (i = 0; i < n; ++i) {
                VulkUIID item = m3_item(id, i);
                M3Button b = { .style = o->style,
                               .size = o->size,
                               .icon = o->icons ? o->icons[i] : 0,
                               .toggle = true,
                               .on = o->on >> i & 1,
                               .disabled = o->disabled };
                VulkUIRect part = { x, r.y, width[i], r.h };
                M3Label l;
                M3Surface look;
                float radii[4];

                x += width[i] + gap;
                if (b.on && b.icon)
                        b.icon |= VULKUI_ICON_FILLED;
                if (!o->connected) {
                        if (m3_button(ui, item, part,
                                      o->labels ? o->labels[i] : NULL, &b))
                                clicked = i;
                        continue;
                }
                if (vulkui_clicked(ui, item, part) && !o->disabled)
                        clicked = i;
                look = colors(ui, item, &b);
                look.elevation = 0;
                connected_radii(ui, item, part, i == 0, i == n - 1, b.on,
                                radii);
                m3_surface(ui, item, part, radii, &look);
                l = label_of(o->labels ? o->labels[i] : NULL, &b);
                m3_label(ui, vulkui_inset(part, vulkui_dp(ui, 4)), &l,
                         look.content, look.content);
        }
        return clicked;
}

/* ---- split button ---- */

static const struct SplitSize {
        float inner, inner_pressed; /* corners */
        float start, end; /* spaces of the first button */
        float icon, pad; /* of the second one */
} splits[] = {
        [M3_XSMALL] = { 4, 8, 12, 10, 22, 13 },
        [M3_SMALL] = { 4, 12, 16, 12, 22, 13 },
        [M3_MEDIUM] = { 4, 12, 24, 24, 26, 15 },
        [M3_LARGE] = { 8, 20, 48, 48, 38, 29 },
        [M3_XLARGE] = { 12, 20, 64, 64, 50, 43 },
};

static float trailing_width(const VulkUI *ui, M3Size size)
{
        return vulkui_dp(ui, splits[size].icon + 2 * splits[size].pad);
}

float m3_split_button_width(const VulkUI *ui, const char *label,
                            const M3Button *o)
{
        M3Label l;

        o = o ? o : &plain;
        l = label_of(label, o);
        return m3_label_width(ui, &l) + trailing_width(ui, o->size) +
               vulkui_dp(ui, splits[o->size].start + splits[o->size].end + 2);
}

/* rounder on one side: the contents look centered a bit to the other one */
static float optical(const float radii[4])
{
        return 0.11f * (radii[0] + radii[3] - radii[1] - radii[2]) / 2;
}

bool m3_split_button(VulkUI *ui, VulkUIID id, VulkUIRect r, const char *label,
                     bool *open, const M3Button *o)
{
        VulkUIID more = vulkui_sub_id(id, 1);
        const struct SplitSize *size;
        VulkUIRect first, second;
        float full, inner, radii[4], turn;
        M3Surface s;
        M3Label l;
        bool clicked;

        o = o ? o : &plain;
        size = &splits[o->size];
        r = m3_natural(r, m3_split_button_width(ui, label, o),
                       m3_button_height(ui, o->size));
        first = second = r;
        second.w = trailing_width(ui, o->size);
        second.x = r.x + r.w - second.w;
        first.w = r.w - second.w - vulkui_dp(ui, 2);
        full = r.h / 2;
        clicked = vulkui_clicked(ui, id, first) && !o->disabled;
        if (vulkui_clicked(ui, more, second) && !o->disabled)
                *open = !*open;

        inner = vulkui_dp(ui,
                          vulkui_is_held(ui, id) || vulkui_is_hovered(ui, id) ?
                                  size->inner_pressed :
                                  size->inner);
        inner = m3_size(ui, id, PART_PRESS, inner, VULKUI_SPRING_FLAT);
        radii[0] = radii[3] = full;
        radii[1] = radii[2] = inner;
        s = colors(ui, id, o);
        m3_surface(ui, id, first, radii, &s);
        l = label_of(label, o);
        first.x += vulkui_dp(ui, (size->start - size->end) / 2);
        m3_label(ui, first, &l, s.content, s.content);

        inner = vulkui_dp(ui, vulkui_is_held(ui, more) ||
                                              vulkui_is_hovered(ui, more) ?
                                      size->inner_pressed :
                                      size->inner);
        inner = vulkui_clamp(m3_size(ui, more, PART_PRESS, *open ? full : inner,
                                     VULKUI_SPRING_FLAT),
                             0, full);
        radii[0] = radii[3] = inner;
        radii[1] = radii[2] = full;
        s = colors(ui, more, o);
        m3_surface(ui, more, second, radii, &s);
        turn = vulkui_spring(ui, more, PART_OPEN, *open ? VULKUI_PI : 0,
                             VULKUI_SPRING_FLAT);
        vulkui_icon_at(ui, VULKUI_ICON_KEYBOARD_ARROW_DOWN,
                       second.x + second.w / 2 + optical(radii),
                       second.y + r.h / 2, vulkui_dp(ui, size->icon), turn,
                       s.content);
        return clicked;
}

/* ---- segmented buttons ---- */

int m3_segmented_buttons(VulkUI *ui, VulkUIID id, VulkUIRect r,
                         const char *const *labels, int n, uint32_t on)
{
        const VulkUITheme *t = vulkui_theme(ui);
        float line = vulkui_border(ui, 1);
        int i, clicked = -1;

        r = m3_natural(r, 0, vulkui_dp(ui, 40));
        for (i = 0; i < n; ++i) {
                VulkUIID item = m3_item(id, i);
                VulkUIRect part = vulkui_split(r, i, n, -line);
                float full = r.h / 2, icon = vulkui_dp(ui, 18), text, x, open;
                float radii[4] = { 0 };
                M3Surface s = { .content = t->on_surface,
                                .outline = t->outline,
                                .border = line };

                if (vulkui_clicked(ui, item, part))
                        clicked = i;
                if (on >> i & 1) {
                        s.container = t->secondary_container;
                        s.content = t->on_secondary_container;
                }
                if (i == 0)
                        radii[0] = radii[3] = full;
                if (i == n - 1)
                        radii[1] = radii[2] = full;
                /* they share the borders */
                m3_surface(ui, item, part, radii, &s);

                /* the mark appears, and pushes the label */
                open = m3_fraction(ui, item, PART_ON, on >> i & 1,
                                   VULKUI_SPRING_FLAT);
                text = fminf(vulkui_text_width(ui, VULKUI_LABEL_LARGE,
                                               labels[i]),
                             part.w - vulkui_dp(ui, 24));
                x = part.x +
                    (part.w - text - open * (icon + vulkui_dp(ui, 8))) / 2;
                vulkui_icon_at(ui, VULKUI_ICON_CHECK, x + icon / 2,
                               part.y + part.h / 2, icon * open, 0,
                               vulkui_faded(s.content, open));
                part.x = x + open * (icon + vulkui_dp(ui, 8));
                part.w = text + 1;
                vulkui_label(ui, VULKUI_LABEL_LARGE, part, VULKUI_LEFT,
                             s.content, labels[i], false);
        }
        return clicked;
}
