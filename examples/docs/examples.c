/* SPDX-License-Identifier: GPL-3.0-only */
/* Only this file is C23, as the examples are. */
#include "docs.h"

#include "../../docs/table.h"

float example_height(const VulkUI *ui, int example)
{
        return vulkui_dp(ui, (float)examples[example].height);
}

void example_draw(VulkUI *ui, VulkUIRect area, int example)
{
        draw_example(ui, area, &examples[example]);
}

VulkUITheme example_theme(bool dark)
{
        return vulkui_theme_from_color(dark, SEED, STYLE);
}
