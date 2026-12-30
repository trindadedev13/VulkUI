/* SPDX-License-Identifier: GPL-3.0-only */
#include <stdio.h>

#include "docs.h"

#define SEED 0xC8102E /* of the colors */

/* page is a column inside of the box, and area all of it */
#define EXAMPLE(name, height)                                             \
        enum { name##_height = height };                                 \
        static void example_##name(VulkUI *ui, VulkUIColumn page,         \
                                   VulkUIRect area)
#include "examples.h"
#undef EXAMPLE

static const struct {
        void (*draw)(VulkUI *, VulkUIColumn, VulkUIRect);
        int height; /* dp */
} examples[] = {
#define EXAMPLE_ROW(name) { example_##name, name##_height },
#include "examples_list.h" /* written by content.py */
};

float example_height(const VulkUI *ui, int example)
{
        return vulkui_dp(ui, (float)examples[example].height);
}

void example_draw(VulkUI *ui, VulkUIRect area, int example)
{
        float gap = vulkui_dp(ui, 16);
        VulkUIColumn page = { area.x + gap, area.y + gap, area.w - 2 * gap,
                              gap };

        examples[example].draw(ui, page, area);
}

VulkUITheme example_theme(bool dark)
{
        return vulkui_theme_from_color(dark, SEED, VULKUI_VIBRANT);
}
