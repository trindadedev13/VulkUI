/* SPDX-License-Identifier: GPL-3.0-only */
/* The same file for every system. */
#include <vulkui/app.h>

#include "gallery.h"

int vulkui_main(VulkUIApp *app)
{
        VulkUI *ui = vulkui_open(app, &(VulkUIAppConfig){ .title = "VulkUI" });
        Gallery gallery = gallery_start();

        while (vulkui_next_frame(app))
                gallery_draw(&gallery, ui);
        return ui ? 0 : 1;
}
