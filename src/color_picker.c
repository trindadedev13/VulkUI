/* SPDX-License-Identifier: GPL-3.0-only */
/* Shades, hues and a field with the hex value. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "internal.h"

void vulkui_color_picker_set(VulkUIColorPicker *p, uint32_t color)
{
        if (p->color == color && p->v > 0)
                return; /* keeps the exact position of the handles */
        p->color = color;
        vulkui_rgb_to_hsv(color, &p->h, &p->s, &p->v);
}

static bool sat_val_square(VulkUI *ui, VulkUIColorPicker *p, VulkUIID id,
                           VulkUIRect r)
{
        float x, y, tx, ty;
        bool changed = vulkui_dragged(ui, id, r, &tx, &ty);

        if (changed) {
                p->s = tx;
                p->v = 1 - ty;
                p->color = vulkui_hsv_to_rgb(p->h, p->s, p->v);
        }
        vulkui_draw_shades(ui, r, vulkui_dp(ui, 14), p->h);
        x = vulkui_clamp(r.x + p->s * r.w, r.x + vulkui_dp(ui, 12),
                         r.x + r.w - vulkui_dp(ui, 12));
        y = vulkui_clamp(r.y + (1 - p->v) * r.h, r.y + vulkui_dp(ui, 12),
                         r.y + r.h - vulkui_dp(ui, 12));
        vulkui_draw_circle(ui, x, y, vulkui_dp(ui, 12), 0x40000000);
        vulkui_draw_circle(ui, x, y, vulkui_dp(ui, 11), vulkui_rgb(0xFFFFFF));
        vulkui_draw_circle(ui, x, y, vulkui_dp(ui, 8.5f), vulkui_rgb(p->color));
        return changed;
}

static bool hue_strip(VulkUI *ui, VulkUIColorPicker *p, VulkUIID id,
                      VulkUIRect r)
{
        /* taller than the strip, to be easier to hit */
        VulkUIRect area = { r.x + r.h / 2, r.y - vulkui_dp(ui, 8), r.w - r.h,
                            r.h + vulkui_dp(ui, 14) };
        VulkUIRect hit = { r.x, area.y, r.w, area.h };
        float x, y, tx, ty;
        bool changed = vulkui_dragged(ui, id, hit, &tx, &ty);

        if (changed) {
                p->h = vulkui_clamp((tx * hit.w - r.h / 2) / area.w, 0, 1);
                p->color = vulkui_hsv_to_rgb(p->h, p->s, p->v);
        }
        vulkui_draw_hues(ui, r, r.h / 2);
        x = area.x + p->h * area.w;
        y = r.y + r.h / 2;
        vulkui_draw_circle(ui, x, y, vulkui_dp(ui, 12), vulkui_rgb(0xFFFFFF));
        vulkui_draw_circle(ui, x, y, vulkui_dp(ui, 9),
                           vulkui_rgb(vulkui_hsv_to_rgb(p->h, 1, 1)));
        return changed;
}

/* RRGGBB, with or without # */
static bool parse_hex(const char *s, uint32_t *color)
{
        s += strspn(s, "# ");
        if (strspn(s, "0123456789abcdefABCDEF") != 6 || s[6] != '\0')
                return false;
        *color = (uint32_t)strtoul(s, NULL, 16);
        return true;
}

static bool hex_row(VulkUI *ui, VulkUIColorPicker *p, VulkUIID id, VulkUIRect r)
{
        const VulkUITheme *t = &ui->theme;
        float line = vulkui_line_height(ui, VULKUI_BODY_LARGE);
        VulkUIRect sample = { r.x + vulkui_dp(ui, 6), r.y + vulkui_dp(ui, 6),
                              vulkui_dp(ui, 36), vulkui_dp(ui, 36) };
        VulkUIRect field = { sample.x + sample.w + vulkui_dp(ui, 12),
                             r.y + (r.h - line) / 2, 0, line };
        VulkUIEditor editor = { .font = VULKUI_BODY_LARGE,
                                .kind = VULKUI_INPUT_CODE,
                                .color = t->on_surface,
                                .cursor = t->primary,
                                .touch = r };
        bool changed = false;
        uint32_t color;

        field.w = r.x + r.w - field.x - vulkui_dp(ui, 12);
        /* what is being typed stays there, even if it is not a color yet */
        if (ui->edit.id != id ||
            (parse_hex(p->hex, &color) && color != p->color))
                snprintf(p->hex, sizeof p->hex, "#%06X",
                         (unsigned)p->color & 0xffffff);

        vulkui_draw_rect(ui, r, vulkui_dp(ui, 16),
                         t->surface_container_highest);
        if (vulkui_editor(ui, id, field, p->hex, sizeof p->hex, &editor) &&
            parse_hex(p->hex, &color) && color != p->color) {
                vulkui_color_picker_set(p, color);
                changed = true;
        }
        if (ui->edit.id == id)
                vulkui_draw_outline(ui, r, vulkui_dp(ui, 16), vulkui_dp(ui, 2),
                                    t->primary);
        vulkui_draw_rect(ui, sample, vulkui_dp(ui, 12), vulkui_rgb(p->color));
        vulkui_draw_outline(ui, sample, vulkui_dp(ui, 12), vulkui_dp(ui, 0.75f),
                            vulkui_faded(t->on_surface, 0.14f));
        return changed;
}

bool vulkui_color_picker(VulkUI *ui, VulkUIID first, VulkUIRect r,
                         VulkUIColorPicker *p)
{
        VulkUIColumn c = { r.x, r.y, r.w, 0 };
        VulkUIRect square = vulkui_next(&c, vulkui_dp(ui, 168));
        VulkUIRect strip, hex;
        bool changed;

        c.y += vulkui_dp(ui, 16);
        strip = vulkui_next(&c, vulkui_dp(ui, 26));
        c.y += vulkui_dp(ui, 14);
        hex = vulkui_next(&c, vulkui_dp(ui, 48));

        changed = sat_val_square(ui, p, first, square);
        changed = hue_strip(ui, p, first + 1, strip) || changed;
        changed = hex_row(ui, p, first + 2, hex) || changed;
        return changed;
}
