/* SPDX-License-Identifier: GPL-3.0-only */
/* Buttons, and what is chosen, the ones that need more than a label. */
#include <math.h>

#include "adaptive.h"

int adaptive_m3_items(M3Item *out, const VulkUIItem *items, int n)
{
        int i;

        n = n < ADAPTIVE_ITEMS ? n : ADAPTIVE_ITEMS;
        for (i = 0; i < n; ++i)
                out[i] = (M3Item){ .label = items[i].label,
                                   .icon = items[i].icon,
                                   .badge = items[i].badge,
                                   .on = items[i].on,
                                   .disabled = items[i].disabled,
                                   .divider = items[i].divider };
        return n;
}

int adaptive_glass_items(GlassItem *out, const VulkUIItem *items, int n)
{
        int i;

        n = n < ADAPTIVE_ITEMS ? n : ADAPTIVE_ITEMS;
        for (i = 0; i < n; ++i)
                out[i] = (GlassItem){ .label = items[i].label,
                                      .icon = items[i].icon,
                                      .badge = items[i].badge,
                                      .on = items[i].on,
                                      .disabled = items[i].disabled,
                                      .destructive = items[i].destructive,
                                      .divider = items[i].divider };
        return n;
}

bool vulkui_icon_button(VulkUI *ui, VulkUIID id, VulkUIRect r, VulkUIIcon icon,
                        VulkUIButtonKind kind, bool enabled)
{
        M3IconButton look = { .style = kind == VULKUI_PRIMARY ? M3_ICON_FILLED :
                                                                M3_ICON_TONAL,
                              .disabled = !enabled };

        if (vulkui_is_glass(ui))
                return adaptive_button(ui, id, r, icon, NULL, kind, enabled);
        if (kind == VULKUI_DANGER)
                look.content = vulkui_theme(ui)->error;
        return m3_icon_button(ui, id, r, icon, &look);
}

int vulkui_button_group(VulkUI *ui, VulkUIID id, VulkUIRect r,
                        const VulkUIItem *items, int n)
{
        GlassItem glass[ADAPTIVE_ITEMS];
        const char *labels[ADAPTIVE_ITEMS];
        VulkUIIcon icons[ADAPTIVE_ITEMS];
        M3ButtonGroup group = { .style = M3_TONAL };
        int i, clicked;

        n = adaptive_glass_items(glass, items, n);
        if (vulkui_is_glass(ui))
                return glass_button_group(ui, id, r, glass, n);
        for (i = 0; i < n; ++i) {
                labels[i] = items[i].label;
                icons[i] = items[i].icon;
                if (labels[i])
                        group.labels = labels;
                if (icons[i])
                        group.icons = icons;
                if (items[i].on && i < 32)
                        group.on |= 1u << i;
        }
        group.n = n;
        clicked = m3_button_group(ui, id, r, &group);
        return clicked >= 0 && items[clicked].disabled ? -1 : clicked;
}

int vulkui_toolbar(VulkUI *ui, VulkUIID id, VulkUIRect area,
                   const VulkUIItem *items, int n)
{
        float h = vulkui_dp(ui, 50), margin = vulkui_dp(ui, 16), w;
        GlassItem glass[ADAPTIVE_ITEMS];
        M3Item material[ADAPTIVE_ITEMS];
        VulkUIRect r;

        if (!vulkui_is_glass(ui)) {
                n = adaptive_m3_items(material, items, n);
                return m3_floating_toolbar(ui, id, area, material, n, NULL);
        }
        n = adaptive_glass_items(glass, items, n);
        w = fminf(h * 1.1f * (float)n, area.w - 2 * margin);
        r = (VulkUIRect){ area.x + (area.w - w) / 2,
                          area.y + area.h - margin - h, w, h };
        return glass_button_group(ui, id, r, glass, n);
}

bool vulkui_floating_button(VulkUI *ui, VulkUIID id, VulkUIRect area,
                            VulkUIIcon icon, const char *label)
{
        float h = vulkui_dp(ui, 56), margin = vulkui_dp(ui, 20), w = h;
        VulkUIRect r;

        if (!vulkui_is_glass(ui))
                return m3_fab(ui, id, area, icon, &(M3Fab){ .label = label });
        if (label)
                w = glass_button_width(ui, icon, label);
        r = (VulkUIRect){ area.x + area.w - margin - w,
                          area.y + area.h - margin - h, w, h };
        return glass_button(ui, id, r, icon, label, GLASS_PROMINENT);
}

/* one capsule with a line between the two parts */
static bool glass_split(VulkUI *ui, VulkUIID id, VulkUIRect r,
                        const char *label, VulkUIButtonKind kind, bool *open)
{
        const GlassTheme *t = glass_theme(ui);
        VulkUIID more = vulkui_sub_id(id, 1);
        bool main = kind == VULKUI_PRIMARY;
        VulkUIColor color = main                  ? t->on_accent :
                            kind == VULKUI_DANGER ? t->red :
                                                    t->label;
        VulkUIRect first = r, second = r, line;
        VulkUIMark mark = vulkui_mark(ui);
        float radii[4] = { r.h / 2, 0, 0, r.h / 2 }, held, turn;
        bool clicked;

        second.w = fminf(r.h, r.w / 2);
        first.w = r.w - second.w;
        second.x += first.w;
        clicked = vulkui_clicked(ui, id, first);
        if (vulkui_clicked(ui, more, second))
                *open = !*open;
        glass_surface(ui, r, r.h / 2, main ? GLASS_PROMINENT : GLASS_REGULAR);
        /* which one the finger is on */
        held = vulkui_spring(ui, id, PART_ON, vulkui_is_held(ui, id) ? 1 : 0,
                             VULKUI_SPRING_FLAT);
        vulkui_draw_corners(ui, first, radii, vulkui_faded(t->fill, held));
        held = vulkui_spring(ui, more, PART_ON,
                             vulkui_is_held(ui, more) || *open ? 1 : 0,
                             VULKUI_SPRING_FLAT);
        radii[1] = radii[2] = r.h / 2;
        radii[0] = radii[3] = 0;
        vulkui_draw_corners(ui, second, radii, vulkui_faded(t->fill, held));
        line = vulkui_middle((VulkUIRect){ second.x, r.y, 0, r.h },
                             fmaxf(1, vulkui_dp(ui, 1)), r.h * 0.5f);
        vulkui_draw_rect(ui, line, 0, vulkui_faded(color, 0.25f));
        vulkui_label(ui, VULKUI_GLASS_BODY, first, VULKUI_CENTER, color, label,
                     true);
        turn = vulkui_spring(ui, more, PART_OPEN, *open ? VULKUI_PI : 0,
                             VULKUI_SPRING_FLAT);
        vulkui_icon_at(ui, VULKUI_ICON_KEYBOARD_ARROW_DOWN,
                       second.x + second.w * 0.46f, r.y + r.h / 2,
                       vulkui_dp(ui, 22), turn, color);
        glass_give(ui, id, mark, r);
        return clicked;
}

bool vulkui_split_button(VulkUI *ui, VulkUIID id, VulkUIRect r,
                         const char *label, VulkUIButtonKind kind, bool *open)
{
        M3Button look = { .style = kind == VULKUI_PRIMARY ? M3_FILLED :
                                                            M3_TONAL };

        if (vulkui_is_glass(ui))
                return glass_split(ui, id, r, label, kind, open);
        if (kind == VULKUI_DANGER) {
                look.container = vulkui_theme(ui)->error_container;
                look.content = vulkui_theme(ui)->on_error_container;
        }
        return m3_split_button(ui, id, r, label, open, &look);
}

/* ---- choosing ---- */

static void draw_label(VulkUI *ui, VulkUIRect r, float used, const char *label)
{
        if (!label)
                return;
        r.x += used;
        r.w -= used;
        vulkui_label(
                ui, vulkui_is_glass(ui) ? VULKUI_GLASS_BODY : VULKUI_BODY_LARGE,
                r, VULKUI_LEFT, vulkui_theme(ui)->on_surface, label, false);
}

/* a circle with a mark, as where Apple lets one choose many things */
static bool glass_check(VulkUI *ui, VulkUIID id, VulkUIRect r,
                        const char *label, bool on, bool one, bool mixed)
{
        const GlassTheme *t = glass_theme(ui);
        float size = vulkui_dp(ui, 26), x = r.x + vulkui_dp(ui, 16);
        float y = r.y + r.h / 2, part, held;
        bool clicked = vulkui_clicked(ui, id, r);

        held = vulkui_spring(ui, id, PART_PRESS, vulkui_is_held(ui, id) ? 1 : 0,
                             VULKUI_SPRING_FLAT);
        part = vulkui_spring(ui, id, PART_ON, on ? 1 : 0, VULKUI_SPRING_FAST);
        size *= 1 - 0.12f * held;
        vulkui_draw_ring(ui, x, y, size * 0.42f, vulkui_dp_exact(ui, 1.5f),
                         t->tertiary);
        if (part > 0.01f) {
                float k = size * 0.42f * vulkui_clamp(part, 0, 1.1f);

                vulkui_draw_circle(ui, x, y, k, t->accent);
                if (one)
                        vulkui_draw_circle(ui, x, y, k * 0.42f, t->on_accent);
                else
                        vulkui_icon_at(ui,
                                       mixed ? VULKUI_ICON_REMOVE :
                                               VULKUI_ICON_CHECK,
                                       x, y, k * 1.45f, 0, t->on_accent);
        }
        draw_label(ui, r, vulkui_dp(ui, 38), label);
        return clicked;
}

bool vulkui_checkbox(VulkUI *ui, VulkUIID id, VulkUIRect r, const char *label,
                     bool *on)
{
        float w = vulkui_dp(ui, 48);
        VulkUIRect box = { r.x, r.y, w, r.h };

        if (vulkui_is_glass(ui)) {
                bool clicked = glass_check(ui, id, r, label, *on, false, false);

                *on ^= clicked;
                return clicked;
        }
        draw_label(ui, r, w, label);
        return m3_checkbox(ui, id, box, on, &(M3Toggle){ .row = r });
}

bool vulkui_mixed_checkbox(VulkUI *ui, VulkUIID id, VulkUIRect r,
                           const char *label, VulkUICheck state)
{
        float w = vulkui_dp(ui, 48);
        VulkUIRect box = { r.x, r.y, w, r.h };

        if (vulkui_is_glass(ui))
                return glass_check(ui, id, r, label, state != VULKUI_UNCHECKED,
                                   false, state == VULKUI_MIXED);
        draw_label(ui, r, w, label);
        return m3_tristate_checkbox(ui, id, box,
                                    state == VULKUI_MIXED   ? M3_MIXED :
                                    state == VULKUI_CHECKED ? M3_ON :
                                                              M3_OFF,
                                    &(M3Toggle){ .row = r });
}

bool vulkui_radio(VulkUI *ui, VulkUIID id, VulkUIRect r, const char *label,
                  bool selected)
{
        float w = vulkui_dp(ui, 48);
        VulkUIRect box = { r.x, r.y, w, r.h };

        if (vulkui_is_glass(ui))
                return glass_check(ui, id, r, label, selected, true, false);
        draw_label(ui, r, w, label);
        return m3_radio_button(ui, id, box, selected, &(M3Toggle){ .row = r });
}

float vulkui_chip_width(VulkUI *ui, VulkUIID id, const char *label, bool on)
{
        if (vulkui_is_glass(ui))
                return vulkui_bold_width(ui, VULKUI_GLASS_SUBHEADLINE, label) +
                       vulkui_dp(ui, 28);
        return m3_chip_width(ui, id, label,
                             &(M3Chip){ .style = M3_CHIP_FILTER, .on = on });
}

bool vulkui_chip(VulkUI *ui, VulkUIID id, VulkUIRect r, const char *label,
                 bool on)
{
        const GlassTheme *t = glass_theme(ui);
        VulkUIMark mark;
        float part;
        bool clicked;

        if (!vulkui_is_glass(ui))
                return m3_chip(ui, id, r, label,
                               &(M3Chip){ .style = M3_CHIP_FILTER, .on = on });
        clicked = vulkui_clicked(ui, id, r);
        part = vulkui_spring(ui, id, PART_COLOR, on ? 1 : 0,
                             VULKUI_SPRING_FLAT);
        mark = vulkui_mark(ui);
        vulkui_draw_rect(ui, r, r.h / 2,
                         vulkui_blend(t->fill, t->accent, part));
        glass_glow(ui, id, r, r.h / 2);
        vulkui_label(ui, VULKUI_GLASS_SUBHEADLINE, r, VULKUI_CENTER,
                     vulkui_blend(t->label, t->on_accent, part), label, on);
        glass_give(ui, id, mark, r);
        return clicked;
}

int vulkui_tabs(VulkUI *ui, VulkUIID id, VulkUIRect r,
                const char *const *labels, int n, int selected)
{
        M3Item items[ADAPTIVE_ITEMS] = { { 0 } };
        int i, clicked;

        if (vulkui_is_glass(ui))
                return vulkui_segmented(ui, id, r, labels, n, selected);
        n = n < ADAPTIVE_ITEMS ? n : ADAPTIVE_ITEMS;
        for (i = 0; i < n; ++i)
                items[i].label = labels[i];
        clicked = m3_tabs(ui, id, r, items, n, selected, NULL);
        return clicked >= 0 ? clicked : selected;
}

/* the finger takes the closest one, until it is lifted */
static bool glass_range(VulkUI *ui, VulkUIID id, VulkUIRect r, float *start,
                        float *end)
{
        const GlassTheme *t = glass_theme(ui);
        float w = vulkui_dp(ui, 38), h = vulkui_dp(ui, 24), x, y, at;
        float *both[] = { start, end };
        VulkUIRect way = { r.x + w / 2, r.y, r.w - w, r.h }, track = r;
        VulkUIMemory *m = vulkui_remember(ui, id);
        bool held = vulkui_dragged(ui, id, r, &x, &y), changed = false;
        int i, which = m ? m->i[0] : 0;

        if (way.w <= 0)
                return false;
        if (held) {
                at = vulkui_clamp((ui->touch.x - way.x) / way.w, 0, 1);
                if (ui->touch.pressed) {
                        which = fabsf(at - *end) < fabsf(at - *start) ||
                                (*start == *end && at > *end);
                        if (m)
                                m->i[0] = which;
                }
                at = which ? fmaxf(at, *start) : fminf(at, *end);
                changed = *both[which] != at;
                *both[which] = at;
        }
        track.h = vulkui_dp(ui, 6);
        track.y += (r.h - track.h) / 2;
        vulkui_draw_rect(ui, track, track.h / 2, t->fill);
        track.x = way.x + way.w * *start;
        track.w = way.w * (*end - *start);
        vulkui_draw_rect(ui, track, 0, t->accent);
        for (i = 0; i < 2; ++i) {
                float press =
                        glass_held(ui, vulkui_sub_id(id, (uint32_t)i + 1),
                                   held && !ui->touch.released && i == which);
                VulkUIRect knob = { way.x + way.w * *both[i] - w / 2,
                                    r.y + (r.h - h) / 2, w, h };

                knob = vulkui_middle(knob, w + vulkui_dp_exact(ui, 18) * press,
                                     h + vulkui_dp_exact(ui, 14) * press);
                if (press < 1) {
                        VulkUIMark mark = vulkui_mark(ui);

                        vulkui_draw_shadow(ui, knob, knob.h / 2,
                                           vulkui_dp(ui, 3));
                        vulkui_draw_rect(ui, knob, knob.h / 2,
                                         vulkui_rgb(0xFFFFFF));
                        vulkui_change(ui, mark,
                                      &(VulkUIChange){ .fade = vulkui_clamp(
                                                               press, 0, 1) });
                }
                glass_lens(ui, knob, press);
        }
        return changed;
}

bool vulkui_range_slider(VulkUI *ui, VulkUIID id, VulkUIRect r, float *start,
                         float *end)
{
        return vulkui_is_glass(ui) ?
                       glass_range(ui, id, r, start, end) :
                       m3_range_slider(ui, id, r, start, end, NULL);
}

bool vulkui_select(VulkUI *ui, VulkUIID id, VulkUIRect r, const char *label,
                   const char *const *options, int n, int *selected)
{
        const GlassTheme *t = glass_theme(ui);
        VulkUIID menu = vulkui_sub_id(id, 2);
        GlassItem items[ADAPTIVE_ITEMS] = { { 0 } };
        float side = vulkui_dp(ui, 16), icon = vulkui_dp(ui, 20), radius;
        VulkUIMemory *m;
        VulkUIRect in, anchor = r;
        bool open;
        int i, hit;

        if (!vulkui_is_glass(ui))
                return m3_select(ui, id, r, options, n, selected,
                                 &(M3TextField){ .label = label });
        m = vulkui_remember(ui, id);
        open = m && m->i[0];
        if (vulkui_clicked(ui, id, r))
                open = true;
        radius = fminf(r.h / 2, vulkui_dp(ui, 26));
        vulkui_draw_rect(ui, r, radius, t->fill);
        glass_glow(ui, id, r, radius);
        in = (VulkUIRect){ r.x + side, r.y, r.w - 2 * side, r.h };
        vulkui_icon_at(ui, VULKUI_ICON_UNFOLD_MORE, in.x + in.w - icon / 2,
                       r.y + r.h / 2, icon, 0, t->secondary);
        in.w -= icon + vulkui_dp(ui, 6);
        if (*selected >= 0 && *selected < n) {
                const char *text = options[*selected];

                vulkui_label(ui, VULKUI_GLASS_BODY, in, VULKUI_RIGHT,
                             label ? t->secondary : t->label, text, false);
                in.w -= vulkui_text_width(ui, VULKUI_GLASS_BODY, text) +
                        vulkui_dp(ui, 8);
        }
        if (label && in.w > 0)
                vulkui_label(ui, VULKUI_GLASS_BODY, in, VULKUI_LEFT, t->label,
                             label, false);
        n = n < ADAPTIVE_ITEMS ? n : ADAPTIVE_ITEMS;
        for (i = 0; i < n; ++i) {
                items[i].label = options[i];
                items[i].on = i == *selected;
        }
        anchor.x += r.w / 2; /* it comes from the value */
        anchor.w /= 2;
        hit = glass_menu(ui, menu, anchor, items, n, &open);
        m = vulkui_remember(ui, id);
        if (m)
                m->i[0] = open;
        if (hit < 0 || hit == *selected)
                return false;
        *selected = hit;
        return true;
}

bool vulkui_search(VulkUI *ui, VulkUIID id, VulkUIRect r, char *text,
                   size_t size, const char *placeholder)
{
        if (vulkui_is_glass(ui))
                return glass_field(ui, id, r, text, size,
                                   &(GlassField){ .placeholder = placeholder,
                                                  .icon = VULKUI_ICON_SEARCH,
                                                  .flat = true });
        return m3_text_field(ui, id, r, text, size,
                             &(M3TextField){ .round = true,
                                             .placeholder = placeholder,
                                             .icon = VULKUI_ICON_SEARCH });
}
