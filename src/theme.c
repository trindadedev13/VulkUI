/* SPDX-License-Identifier: GPL-3.0-only AND Apache-2.0 */
/* The color roles of Material 3. The rules of the palettes are the ones of
 * Google's material-color-utilities (Copyright 2021-2025 Google LLC), licensed
 * under the Apache License, Version 2.0; see LICENSE-APACHE. */
#include <math.h>
#include <stddef.h>

#include "hct.h"
#include "internal.h"

/* each palette is one hue and one chroma, in all the tones */
enum {
        PRIMARY,
        SECONDARY,
        TERTIARY,
        NEUTRAL,
        NEUTRAL_VARIANT,
        ERROR,
        PALETTES
};

/* which tone of which palette each role is */
static const struct {
        size_t offset;
        int palette, light, dark;
} roles[] = {
#define ROLE(name, palette, light, dark)                          \
        {                                                         \
                offsetof(VulkUITheme, name), palette, light, dark \
        }
#define ACCENT(name, palette)                                           \
        ROLE(name, palette, 40, 80), ROLE(on_##name, palette, 100, 20), \
                ROLE(name##_container, palette, 90, 30),                \
                ROLE(on_##name##_container, palette, 10, 90)
#define FIXED(name, palette)                              \
        ROLE(name##_fixed, palette, 90, 90),              \
                ROLE(name##_fixed_dim, palette, 80, 80),  \
                ROLE(on_##name##_fixed, palette, 10, 10), \
                ROLE(on_##name##_fixed_variant, palette, 30, 30)
        ACCENT(primary, PRIMARY),
        ACCENT(secondary, SECONDARY),
        ACCENT(tertiary, TERTIARY),
        ACCENT(error, ERROR),
        FIXED(primary, PRIMARY),
        FIXED(secondary, SECONDARY),
        FIXED(tertiary, TERTIARY),
        ROLE(background, NEUTRAL, 98, 6),
        ROLE(on_background, NEUTRAL, 10, 90),
        ROLE(surface, NEUTRAL, 98, 6),
        ROLE(on_surface, NEUTRAL, 10, 90),
        ROLE(surface_variant, NEUTRAL_VARIANT, 90, 30),
        ROLE(on_surface_variant, NEUTRAL_VARIANT, 30, 80),
        ROLE(surface_dim, NEUTRAL, 87, 6),
        ROLE(surface_bright, NEUTRAL, 98, 24),
        ROLE(surface_container_lowest, NEUTRAL, 100, 4),
        ROLE(surface_container_low, NEUTRAL, 96, 10),
        ROLE(surface_container, NEUTRAL, 94, 12),
        ROLE(surface_container_high, NEUTRAL, 92, 17),
        ROLE(surface_container_highest, NEUTRAL, 90, 22),
        ROLE(inverse_surface, NEUTRAL, 20, 90),
        ROLE(inverse_on_surface, NEUTRAL, 95, 20),
        ROLE(inverse_primary, PRIMARY, 80, 40),
        ROLE(outline, NEUTRAL_VARIANT, 50, 60),
        ROLE(outline_variant, NEUTRAL_VARIANT, 80, 30),
        ROLE(scrim, NEUTRAL, 0, 0),
        ROLE(shadow, NEUTRAL, 0, 0),
#undef ROLE
#undef ACCENT
#undef FIXED
};

static void set_role(VulkUITheme *t, size_t i, uint32_t rgb)
{
        VulkUIColor *role = (VulkUIColor *)((char *)t + roles[i].offset);

        *role = vulkui_rgb(rgb);
}

/* ---- from one color ---- */

/* turns a hue by an amount that depends on it */
static double turn(double hue, const int from[8], const int by[8])
{
        int i = 7;

        while (i > 0 && hue < from[i])
                --i;
        return hue + by[i];
}

static void make_palettes(VulkUIVariant variant, double h,
                          VulkUIHCT p[PALETTES])
{
        static const int vibrant[8] = { 0, 41, 61, 101, 131, 181, 251, 301 };
        static const int vibrant_2[8] = { 18, 15, 10, 12, 15, 18, 15, 12 };
        static const int vibrant_3[8] = { 35, 30, 20, 25, 30, 35, 30, 25 };
        static const int expressive[8] = { 0, 21, 51, 121, 151, 191, 271, 321 };
        static const int expressive_2[8] = { 45, 95, 45, 20, 45, 90, 45, 45 };
        static const int expressive_3[8] = { 120, 120, 20, 45, 20, 15, 20, 120 };
        /* chroma of all of them but the error */
        static const double chroma[][5] = {
                [VULKUI_TONAL_SPOT] = { 36, 16, 24, 6, 8 },
                [VULKUI_NEUTRAL] = { 12, 8, 16, 2, 2 },
                [VULKUI_VIBRANT] = { 200, 24, 32, 10, 12 },
                [VULKUI_EXPRESSIVE] = { 40, 24, 32, 8, 12 },
                [VULKUI_RAINBOW] = { 48, 16, 24, 0, 0 },
                [VULKUI_FRUIT_SALAD] = { 48, 36, 36, 10, 16 },
                [VULKUI_MONOCHROME] = { 0, 0, 0, 0, 0 },
        };
        int i;

        for (i = 0; i < ERROR; ++i) {
                p[i].hue = h;
                p[i].chroma = chroma[variant][i];
        }
        p[ERROR].hue = 25;
        p[ERROR].chroma = 84;
        switch (variant) {
        case VULKUI_TONAL_SPOT:
        case VULKUI_RAINBOW:
                p[TERTIARY].hue = h + 60;
                break;
        case VULKUI_VIBRANT:
                p[SECONDARY].hue = turn(h, vibrant, vibrant_2);
                p[TERTIARY].hue = turn(h, vibrant, vibrant_3);
                break;
        case VULKUI_EXPRESSIVE:
                p[PRIMARY].hue = h + 240;
                p[SECONDARY].hue = turn(h, expressive, expressive_2);
                p[TERTIARY].hue = turn(h, expressive, expressive_3);
                p[NEUTRAL].hue = p[NEUTRAL_VARIANT].hue = h + 15;
                break;
        case VULKUI_FRUIT_SALAD:
                p[PRIMARY].hue = p[SECONDARY].hue = h + 310;
                break;
        default:
                break;
        }
}

VulkUITheme vulkui_theme_from_color(bool dark, uint32_t color,
                                    VulkUIVariant variant)
{
        VulkUITheme t = { .dark = dark };
        VulkUIHCT p[PALETTES];
        size_t i;

        make_palettes(variant, vulkui_hct_from_rgb(color).hue, p);
        for (i = 0; i < sizeof roles / sizeof *roles; ++i) {
                const VulkUIHCT *c = &p[roles[i].palette];

                set_role(&t, i,
                         vulkui_hct_to_rgb(c->hue, c->chroma,
                                           dark ? roles[i].dark :
                                                  roles[i].light));
        }
        if (variant == VULKUI_MONOCHROME) { /* it needs more contrast */
                t.primary = vulkui_rgb(dark ? 0xFFFFFF : 0x000000);
                t.on_primary = vulkui_rgb(vulkui_tone(0, dark ? 10 : 90));
                t.primary_container =
                        vulkui_rgb(vulkui_tone(0, dark ? 85 : 25));
                t.on_primary_container = vulkui_rgb(dark ? 0 : 0xFFFFFF);
        }
        return t;
}

VulkUITheme vulkui_default_theme(bool dark, uint32_t accent)
{
        return vulkui_theme_from_color(dark, accent, VULKUI_TONAL_SPOT);
}

uint32_t vulkui_tone(uint32_t rgb, float tone)
{
        VulkUIHCT c = vulkui_hct_from_rgb(rgb);

        return vulkui_hct_to_rgb(c.hue, c.chroma, tone);
}

/* ---- the baseline ---- */

/* The purple palettes are not exactly in HCT: PaletteTokens of Compose. */
static uint32_t baseline_tone(int palette, int tone)
{
        static const uint8_t tones[] = { 0,  4,  6,  10, 12, 17, 20, 22,
                                         24, 30, 40, 50, 60, 80, 87, 90,
                                         92, 94, 95, 96, 98, 100 };
        static const uint32_t neutral[] = {
                0x000000, 0x0F0D13, 0x141218, 0x1D1B20, 0x211F26, 0x2B2930,
                0x322F35, 0x36343B, 0x3B383E, 0x48464C, 0x605D64, 0x79767D,
                0x938F96, 0xCAC5CD, 0xDED8E1, 0xE6E0E9, 0xECE6F0, 0xF3EDF7,
                0xF5EFF7, 0xF7F2FA, 0xFEF7FF, 0xFFFFFF
        };
        /* 10, 20, 30, 40, 50, 60, 80, 90, 100 */
        static const uint32_t others[PALETTES][9] = {
                [PRIMARY] = { 0x21005D, 0x381E72, 0x4F378B, 0x6750A4, 0x7F67BE,
                              0x9A82DB, 0xD0BCFF, 0xEADDFF, 0xFFFFFF },
                [SECONDARY] = { 0x1D192B, 0x332D41, 0x4A4458, 0x625B71,
                                0x7A7289, 0x958DA5, 0xCCC2DC, 0xE8DEF8,
                                0xFFFFFF },
                [TERTIARY] = { 0x31111D, 0x492532, 0x633B48, 0x7D5260, 0x986977,
                               0xB58392, 0xEFB8C8, 0xFFD8E4, 0xFFFFFF },
                [NEUTRAL_VARIANT] = { 0x1D1A22, 0x322F37, 0x49454F, 0x605D66,
                                      0x79747E, 0x938F99, 0xCAC4D0, 0xE7E0EC,
                                      0xFFFFFF },
                [ERROR] = { 0x410E0B, 0x601410, 0x8C1D18, 0xB3261E, 0xDC362E,
                            0xE46962, 0xF2B8B5, 0xF9DEDC, 0xFFFFFF },
        };
        size_t i;

        if (palette != NEUTRAL)
                return others[palette]
                             [tone <= 60 ? tone / 10 - 1 : tone / 10 - 2];
        for (i = 0; tones[i] < tone; ++i)
                ;
        return neutral[i];
}

VulkUITheme vulkui_baseline_theme(bool dark)
{
        VulkUITheme t = { .dark = dark };
        size_t i;

        for (i = 0; i < sizeof roles / sizeof *roles; ++i)
                set_role(&t, i,
                         baseline_tone(roles[i].palette,
                                       dark ? roles[i].dark : roles[i].light));
        return t;
}

void vulkui_set_theme(VulkUI *ui, const VulkUITheme *t)
{
        ui->theme = *t;
}

const VulkUITheme *vulkui_theme(const VulkUI *ui)
{
        return &ui->theme;
}
