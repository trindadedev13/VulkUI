/* SPDX-License-Identifier: GPL-3.0-only */
/* The examples of the page of components, running in it. Each one is a window in
 * the canvas that has data-vulkui-window="its place in examples.h, from 1". The
 * page opens the ones that are near the screen; see web/live.js. */
#include <emscripten/emscripten.h>

#include <vulkui/app.h>

#include "table.h"

static int run(VulkUIApp *app, void *data)
{
        const Example *e = data;
        VulkUI *ui = vulkui_open(app, &(VulkUIAppConfig){ .title = e->name });

        while (vulkui_next_frame(app)) {
                const VulkUIFrame *f = vulkui_current_frame(ui);
                VulkUITheme theme =
                        vulkui_theme_from_color(f->dark, SEED, STYLE);

                vulkui_set_theme(ui, &theme);
                draw_example(ui, (VulkUIRect){ 0, 0, f->width, f->height }, e);
        }
        return 0;
}

/* on the web, which program it is does not matter to these */
EMSCRIPTEN_KEEPALIVE void live_open(int id)
{
        vulkui_window_open(NULL, (VulkUIID)id,
                           &(VulkUIWindow){ .run = run,
                                            .data = (void *)&examples[id - 1] });
}

EMSCRIPTEN_KEEPALIVE void live_close(int id)
{
        vulkui_window_close(NULL, (VulkUIID)id);
}

int vulkui_main(VulkUIApp *app)
{
        (void)app;
        EM_ASM({ Module.ready(); });
        return 0; /* the others stay */
}
