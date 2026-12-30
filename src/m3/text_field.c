/* SPDX-License-Identifier: GPL-3.0-only */
/* TextField.kt and OutlinedTextField.kt */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "m3.h"

static const M3TextField plain;

typedef struct Colors {
        VulkUIColor text, label, line, icon, trailing, hint, supporting, cursor;
} Colors;

static Colors colors(const VulkUITheme *t, const M3TextField *o, bool focused)
{
        VulkUIColor v = t->on_surface_variant;
        Colors c = { t->on_surface, v, v, v, v, v, v, t->primary };

        if (o->outlined)
                c.line = t->outline;
        if (focused)
                c.label = c.line = t->primary;
        if (o->error)
                c.label = c.line = c.trailing = c.supporting = c.cursor =
                        t->error;
        if (o->disabled) {
                v = vulkui_faded(t->on_surface, M3_DISABLED);
                c.text = c.label = c.icon = c.trailing = c.hint = v;
                c.supporting = c.line = v;
                if (o->outlined)
                        c.line = vulkui_faded(t->on_surface, 0.12f);
        }
        return c;
}

/* the space over the border, for half of the label */
static float top_of(const VulkUI *ui, const M3TextField *o)
{
        return o->outlined && o->label ? vulkui_dp(ui, 8) : 0;
}

static float supporting_height(const VulkUI *ui, float width,
                               const M3TextField *o)
{
        float h = vulkui_dp(ui, 16);

        if (!o->supporting && !o->limit)
                return 0;
        if (o->supporting)
                h = fmaxf(h, vulkui_lines_height(ui, VULKUI_BODY_SMALL,
                                                 width - vulkui_dp(ui, 32),
                                                 o->supporting, false, 0));
        return h + vulkui_dp(ui, 4);
}

float m3_text_field_height(const VulkUI *ui, float width, const M3TextField *o)
{
        float h;

        o = o ? o : &plain;
        h = vulkui_dp(ui, 56);
        if (o->lines > 1)
                h += (float)(o->lines - 1) *
                     vulkui_line_height(ui, VULKUI_BODY_LARGE);
        return h + top_of(ui, o) + supporting_height(ui, width, o);
}

static size_t letters(const char *s)
{
        size_t n = 0;

        for (; *s; ++s)
                n += (*s & 0xc0) != 0x80;
        return n;
}

static void draw_supporting(VulkUI *ui, VulkUIRect r, float y, const char *text,
                            const M3TextField *o, VulkUIColor color)
{
        VulkUIRect line = { r.x + vulkui_dp(ui, 16), y + vulkui_dp(ui, 4),
                            r.w - vulkui_dp(ui, 32), vulkui_dp(ui, 16) };
        char count[32];

        if (o->limit) {
                snprintf(count, sizeof count, "%zu/%d", letters(text),
                         o->limit);
                vulkui_label(ui, VULKUI_BODY_SMALL, line, VULKUI_RIGHT, color,
                             count, false);
                line.w -= vulkui_text_width(ui, VULKUI_BODY_SMALL, count) +
                          vulkui_dp(ui, 16);
        }
        if (o->supporting)
                vulkui_lines(ui, VULKUI_BODY_SMALL, line, VULKUI_LEFT, color,
                             o->supporting, false, 0);
}

/* The border, without the part where the label is. */
static void draw_border(VulkUI *ui, VulkUIRect r, float label, float line,
                        VulkUIColor color)
{
        float radius = vulkui_dp(ui, 4), space = vulkui_dp(ui, 4);
        /* whole pixels, not to have half of one in two parts */
        float start = roundf(r.x + vulkui_dp(ui, 16) - space);
        float end = roundf(fminf(start + label + 2 * space, r.x + r.w));
        float low = roundf(r.y + vulkui_dp(ui, 8)), out = 2;
        VulkUIRect parts[3] = {
                { r.x - out, r.y - out, start - r.x + out, r.h + 2 * out },
                { end, r.y - out, r.x + r.w - end + out, r.h + 2 * out },
                { start, low, end - start, r.y + r.h - low + out }
        };
        int i;

        if (label <= 0) {
                vulkui_draw_outline(ui, r, radius, line, color);
                return;
        }
        for (i = 0; i < 3; ++i) {
                vulkui_push_clip(ui, parts[i]);
                vulkui_draw_outline(ui, r, radius, line, color);
                vulkui_pop_clip(ui);
        }
}

/* The label is between two places, and two sizes. */
static void draw_label(VulkUI *ui, const char *label, float up, float x0,
                       float y0, float x1, float y1, float width,
                       VulkUIColor color)
{
        bool small = up >= 1;
        VulkUIFont font = small ? VULKUI_BODY_SMALL : VULKUI_BODY_LARGE;
        float ratio = vulkui_text_size(ui, VULKUI_BODY_SMALL) /
                      vulkui_text_size(ui, VULKUI_BODY_LARGE);
        float h = vulkui_line_height(ui, font);
        VulkUIRect r = { vulkui_lerp(x0, x1, up),
                         vulkui_lerp(y0, y1, up) - h / 2, width, h };
        VulkUIMark mark = vulkui_mark(ui);
        VulkUIChange c = { .x = r.x, .y = r.y + h / 2 };

        vulkui_label(ui, font, r, VULKUI_LEFT, color, label, false);
        c.sx = c.sy = vulkui_lerp(1, ratio, up);
        if (!small && up != 0)
                vulkui_change(ui, mark, &c);
}

static bool icon_button(VulkUI *ui, VulkUIID id, VulkUIRect r, VulkUIIcon icon,
                        bool turned, const M3TextField *o, VulkUIColor color)
{
        bool clicked = false;

        r = vulkui_middle(r, vulkui_dp(ui, 48), vulkui_dp(ui, 48));
        if (id && !o->disabled) {
                clicked = vulkui_clicked(ui, id, r);
                vulkui_draw_state_circle(ui, id, r.x + r.w / 2, r.y + r.h / 2,
                                         vulkui_dp(ui, 20), color);
        }
        vulkui_icon_at(ui, icon, r.x + r.w / 2, r.y + r.h / 2,
                       vulkui_dp(ui, 24), turned ? VULKUI_PI : 0, color);
        return clicked;
}

bool m3_text_field(VulkUI *ui, VulkUIID id, VulkUIRect r, char *text,
                   size_t size, const M3TextField *o)
{
        return m3_field(ui, id, r, text, size, o, false, false);
}

bool m3_field(VulkUI *ui, VulkUIID id, VulkUIRect r, char *text, size_t size,
              const M3TextField *o, bool only_read, bool open)
{
        const VulkUITheme *t = vulkui_theme(ui);
        VulkUIID trailing = vulkui_sub_id(id, 1);
        float radii[4] = { 0 }, pad = vulkui_dp(ui, 16), thick, up, alpha;
        float extra, middle, hint, line, label_y, start;
        VulkUIEditor editor = { .font = VULKUI_BODY_LARGE };
        VulkUIRect in;
        bool focused, empty, changed, expanded, hit = false;
        Colors c;

        o = o ? o : &plain;
        r = m3_natural(r, vulkui_dp(ui, 280),
                       m3_text_field_height(
                               ui, r.w > 0 ? r.w : vulkui_dp(ui, 280), o));
        extra = supporting_height(ui, r.w, o);
        r.y += top_of(ui, o);
        r.h -= top_of(ui, o) + extra;
        focused = only_read ? open : ui->edit.id == id;
        c = colors(t, o, focused);

        /* the colors go from one to the other */
        alpha = m3_fraction(ui, id, PART_COLOR, focused,
                            VULKUI_SPRING_FLAT_FAST);
        if (!o->disabled && !o->error) {
                Colors off = colors(t, o, false), on = colors(t, o, true);

                c.label = vulkui_mix(off.label, on.label, alpha);
                c.line = vulkui_mix(off.line, on.line, alpha);
        }

        empty = text[0] == '\0' && !(ui->edit.id == id && ui->edit.text[0]);
        expanded = o->label && empty && !focused;
        up = vulkui_spring(ui, id, PART_LABEL, expanded ? 0 : 1,
                           VULKUI_SPRING_FAST);
        thick = m3_size(ui, id, PART_SIZE, vulkui_border(ui, focused ? 2 : 1),
                        VULKUI_SPRING_FAST);

        if (o->outlined) {
                float w = 0;

                if (o->label)
                        w = vulkui_text_width(ui, VULKUI_BODY_SMALL, o->label) *
                            vulkui_clamp(up, 0, 1);
                draw_border(ui, r, w, thick, c.line);
        } else if (o->round) {
                vulkui_draw_rect(ui, r, r.h / 2,
                                 o->error ? t->error_container :
                                            t->surface_container_high);
        } else {
                VulkUIRect bottom = { r.x, r.y + r.h - thick, r.w, thick };

                radii[0] = radii[1] = vulkui_dp(ui, 4);
                vulkui_draw_corners(ui, r, radii, t->surface_container_highest);
                vulkui_draw_rect(ui, bottom, 0, c.line);
        }

        in = r;
        in.x += pad;
        in.w -= 2 * pad;
        if (o->icon) {
                VulkUIRect at = { r.x, r.y, vulkui_dp(ui, 48), r.h };

                icon_button(ui, 0, at, o->icon, false, o, c.icon);
                in.x += vulkui_dp(ui, 36);
                in.w -= vulkui_dp(ui, 36);
        }
        if (o->trailing_icon) {
                VulkUIRect at = { r.x + r.w - vulkui_dp(ui, 48), r.y,
                                  vulkui_dp(ui, 48), r.h };

                hit = icon_button(ui, o->trailing_clicked ? trailing : 0, at,
                                  o->trailing_icon, open, o, c.trailing);
                in.w -= vulkui_dp(ui, 36);
        }
        start = in.x;
        line = vulkui_line_height(ui, VULKUI_BODY_LARGE);
        /* the first line, or the only one */
        if (o->lines > 1)
                middle = r.y + pad + line / 2;
        else
                middle = r.y + r.h / 2;
        label_y = middle;
        if (!o->outlined && o->label)
                middle += vulkui_dp(ui, 8);

        /* what only is there with the text */
        alpha = m3_fraction(ui, id, PART_FADE, !expanded,
                            VULKUI_SPRING_FLAT_FAST);
        if (o->prefix && alpha > 0) {
                VulkUIRect at = { in.x, middle - line / 2, in.w, line };
                float w = vulkui_text_width(ui, VULKUI_BODY_LARGE, o->prefix) +
                          vulkui_dp(ui, 2);

                vulkui_label(ui, VULKUI_BODY_LARGE, at, VULKUI_LEFT,
                             vulkui_faded(c.hint, alpha), o->prefix, false);
                in.x += w;
                in.w -= w;
        }
        if (o->suffix && alpha > 0) {
                VulkUIRect at = { in.x, middle - line / 2, in.w, line };

                vulkui_label(ui, VULKUI_BODY_LARGE, at, VULKUI_RIGHT,
                             vulkui_faded(c.hint, alpha), o->suffix, false);
                in.w -= vulkui_text_width(ui, VULKUI_BODY_LARGE, o->suffix) +
                        vulkui_dp(ui, 2);
        }
        hint = vulkui_spring(ui, id, PART_ON,
                             o->placeholder && empty && !expanded ? 1 : 0,
                             empty && focused ? VULKUI_SPRING_FLAT_SLOW :
                                                VULKUI_SPRING_FLAT_FAST);
        in.y = middle - line / 2;
        in.h = o->lines > 1 ?
                       r.y + r.h - vulkui_dp(ui, o->outlined ? 8 : 4) - in.y :
                       line;
        if (o->placeholder && empty && hint > 0) {
                VulkUIRect at = { in.x, in.y, in.w, line };

                vulkui_label(ui, VULKUI_BODY_LARGE, at, VULKUI_LEFT,
                             vulkui_faded(c.hint, vulkui_clamp(hint, 0, 1)),
                             o->placeholder, false);
        }

        editor.kind = o->input;
        editor.color = c.text;
        editor.cursor = c.cursor;
        editor.password = o->password;
        editor.lines = o->lines > 1;
        editor.disabled = o->disabled;
        editor.touch = r;
        if (o->trailing_clicked && o->trailing_icon)
                editor.touch.w -= vulkui_dp(ui, 48);
        if (only_read) {
                changed = vulkui_clicked(ui, id, r) && !o->disabled;
                vulkui_label(ui, VULKUI_BODY_LARGE, in, VULKUI_LEFT, c.text,
                             text, false);
        } else {
                changed = vulkui_editor(ui, id, in, text, size, &editor);
        }

        if (o->label)
                draw_label(ui, o->label, up, start, label_y,
                           o->outlined ? r.x + pad : start,
                           o->outlined ? r.y : label_y - vulkui_dp(ui, 12),
                           r.x + r.w - pad - start, c.label);
        if (extra > 0)
                draw_supporting(ui, r, r.y + r.h, text, o, c.supporting);
        if (hit)
                *o->trailing_clicked = true;
        return changed;
}
