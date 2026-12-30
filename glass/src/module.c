/* SPDX-License-Identifier: GPL-3.0-only */
/* What joins Liquid Glass to the core: the state that it keeps in a VulkUI, that
 * is only the theme. */
#include <stdlib.h>

#include "lg.h"

static void release(VulkUI *ui)
{
        free(ui->module_data[MODULE_GLASS]);
        ui->module_data[MODULE_GLASS] = NULL;
        ui->modules[MODULE_GLASS] = NULL;
}

static const VulkUIModule module = { .free = release };

GlassState *glass_state(VulkUI *ui)
{
        GlassState *s = ui->module_data[MODULE_GLASS];

        if (s)
                return s;
        s = calloc(1, sizeof *s);
        if (!s)
                return NULL;
        ui->module_data[MODULE_GLASS] = s;
        ui->modules[MODULE_GLASS] = &module;
        return s;
}

static void make_theme(GlassTheme *t, bool dark, uint32_t accent)
{
        /* the system colors of iOS 26 */
        static const uint32_t colors[12][2] = {
                { 0xFF383C, 0xFF4245 }, { 0xFF8D28, 0xFF9230 },
                { 0xFFCC00, 0xFFD600 }, { 0x34C759, 0x30D158 },
                { 0x00C8B3, 0x00DAC3 }, { 0x00C3D0, 0x00D2E0 },
                { 0x00C0E8, 0x3CD3FE }, { 0x0088FF, 0x0091FF },
                { 0x6155F5, 0x6D7CFF }, { 0xCB30E0, 0xDB34F2 },
                { 0xFF2D55, 0xFF375F }, { 0x8E8E93, 0x8E8E93 }
        };
        VulkUIColor *all[12] = { &t->red,    &t->orange, &t->yellow, &t->green,
                                 &t->mint,   &t->teal,   &t->cyan,   &t->blue,
                                 &t->indigo, &t->purple, &t->pink,   &t->gray };
        VulkUIColor soft = vulkui_rgb(dark ? 0xEBEBF5 : 0x3C3C43);
        int i;

        t->dark = dark;
        for (i = 0; i < 12; ++i)
                *all[i] = vulkui_rgb(colors[i][dark]);
        t->accent = accent ? vulkui_rgb(accent) : t->blue;
        t->on_accent = vulkui_rgb(
                accent && vulkui_is_light(t->accent) ? 0x000000 : 0xFFFFFF);
        t->label = vulkui_rgb(dark ? 0xFFFFFF : 0x000000);
        t->secondary = vulkui_with_alpha(soft, dark ? 0.7f : 0.6f);
        t->tertiary = vulkui_with_alpha(soft, 0.3f);
        t->separator = vulkui_with_alpha(vulkui_rgb(dark ? 0x545458 : 0x3C3C43),
                                         dark ? 0.45f : 0.2f);
        t->fill = vulkui_with_alpha(vulkui_rgb(0x787880), dark ? 0.32f : 0.16f);
        t->background = vulkui_rgb(dark ? 0x000000 : 0xF2F2F7);
        t->group = vulkui_rgb(dark ? 0x1C1C1E : 0xFFFFFF);
}

const GlassTheme *glass_theme(VulkUI *ui)
{
        static const GlassTheme none; /* without memory */
        GlassState *s = glass_state(ui);
        bool dark;

        if (!s)
                return &none;
        dark = s->mode == GLASS_SYSTEM ? ui->frame.dark : s->mode == GLASS_DARK;
        if (!s->ready || s->theme.dark != dark)
                make_theme(&s->theme, dark, s->accent);
        s->ready = true;
        return &s->theme;
}

void glass_set_theme(VulkUI *ui, GlassMode mode, uint32_t accent)
{
        GlassState *s = glass_state(ui);

        if (!s || (s->mode == mode && s->accent == accent))
                return;
        s->mode = mode;
        s->accent = accent;
        s->ready = false;
}

VulkUIColor glass_mode_color(VulkUI *ui, uint32_t light, uint32_t dark)
{
        return vulkui_rgb(glass_theme(ui)->dark ? dark : light);
}
