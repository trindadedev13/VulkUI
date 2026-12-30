/* SPDX-License-Identifier: GPL-3.0-only */
/* What goes over the screen without stopping it. */
#include "internal.h"

bool vulkui_popup_begin(VulkUI *ui, VulkUIID id, VulkUIRect r)
{
        VulkUILayer what = { .id = id,
                             .entrance = ENTER_AT_ONCE,
                             .level = LEVEL_POPUP,
                             .covers = true,
                             .panel = r };

        return vulkui_layer_begin(ui, &what) != NULL;
}

void vulkui_popup_end(VulkUI *ui)
{
        vulkui_layer_end(ui);
}
