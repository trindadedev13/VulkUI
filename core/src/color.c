/* SPDX-License-Identifier: GPL-3.0-only */
#include <math.h>

#include "internal.h"

VulkUIColor vulkui_rgb(uint32_t c)
{
        return 0xff000000u | (c & 255) << 16 | (c & 0xff00) | (c >> 16 & 255);
}

VulkUIColor vulkui_with_alpha(VulkUIColor c, float alpha)
{
        return (c & 0xffffff) | (uint32_t)(alpha * 255 + 0.5f) << 24;
}

VulkUIColor vulkui_mix(VulkUIColor a, VulkUIColor b, float t)
{
        uint32_t o = 0xff000000u;
        int i;

        for (i = 0; i < 24; i += 8) {
                float x = (float)(a >> i & 255), y = (float)(b >> i & 255);

                o |= (uint32_t)(x + (y - x) * t + 0.5f) << i;
        }
        return o;
}

VulkUIColor vulkui_blend(VulkUIColor a, VulkUIColor b, float t)
{
        float x = (float)(a >> 24) * (1 - t), y = (float)(b >> 24) * t;

        /* the color of what cannot be seen does not matter */
        if (x + y < 0.5f)
                return 0;
        return (vulkui_mix(a, b, y / (x + y)) & 0xffffff) |
               (uint32_t)(x + y + 0.5f) << 24;
}

static float to_linear(uint32_t c)
{
        float v = (float)(c & 255) / 255;

        return v <= 0.04045f ? v / 12.92f : powf((v + 0.055f) / 1.055f, 2.4f);
}

bool vulkui_is_light(VulkUIColor c)
{
        float luminance = 0.2126f * to_linear(c) + 0.7152f * to_linear(c >> 8) +
                          0.0722f * to_linear(c >> 16);

        return luminance > 0.2812f; /* CIE lightness of 60 */
}

void vulkui_rgb_to_hsv(uint32_t rgb, float *h, float *s, float *v)
{
        float r = (float)((rgb >> 16) & 255) / 255;
        float g = (float)((rgb >> 8) & 255) / 255;
        float b = (float)(rgb & 255) / 255;
        float max = fmaxf(r, fmaxf(g, b)), d = max - fminf(r, fminf(g, b));

        *v = max;
        if (max > 0)
                *s = d / max;
        if (d <= 0)
                return;
        if (max == r)
                *h = (g - b) / d;
        else if (max == g)
                *h = 2 + (b - r) / d;
        else
                *h = 4 + (r - g) / d;
        *h /= 6;
        if (*h < 0)
                *h += 1;
}

static uint32_t hsv_channel(float h, float s, float v, float offset)
{
        float k = fmodf(h * 6 + offset, 6);
        float m = fmaxf(fminf(k, fminf(4 - k, 1)), 0);

        return (uint32_t)((v - v * s * m) * 255 + 0.5f);
}

uint32_t vulkui_hsv_to_rgb(float h, float s, float v)
{
        return hsv_channel(h, s, v, 5) << 16 | hsv_channel(h, s, v, 3) << 8 |
               hsv_channel(h, s, v, 1);
}
