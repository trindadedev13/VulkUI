/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef VULKUI_HCT_H
#define VULKUI_HCT_H

#include <stdint.h>

/* HCT, the color space of Material You: hue (0-360) and chroma from CAM16, tone
 * (0-100) from CIE L*. Colors are 0xRRGGBB. */
typedef struct VulkUIHCT {
        double hue, chroma, tone;
} VulkUIHCT;

VulkUIHCT vulkui_hct_from_rgb(uint32_t rgb);
/* the closest sRGB color; if the chroma is too high for sRGB it is lowered */
uint32_t vulkui_hct_to_rgb(double hue, double chroma, double tone);

#endif
