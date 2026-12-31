/* SPDX-License-Identifier: GPL-3.0-only */
/* The same file for every system. */
#include <vulkui/app.h>

#include "demo.h"

int vulkui_main(VulkUIApp *app)
{
        VulkUI *ui =
                vulkui_open(app, &(VulkUIAppConfig){ .title = "Liquid Glass" });
        Demo demo = demo_start();

        while (vulkui_next_frame(app))
                demo_draw(&demo, ui);
        return ui ? 0 : 1;
}
