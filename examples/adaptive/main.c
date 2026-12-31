/* SPDX-License-Identifier: GPL-3.0-only */
/* The same file for every system. */
#include <vulkui/app.h>

#include "form.h"

int vulkui_main(VulkUIApp *app)
{
        VulkUI *ui =
                vulkui_open(app, &(VulkUIAppConfig){ .title = "Adaptive" });
        Form form = form_start();

        while (vulkui_next_frame(app))
                form_draw(&form, ui);
        return ui ? 0 : 1;
}
