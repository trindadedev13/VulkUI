/* SPDX-License-Identifier: GPL-3.0-only */
/* Says what it sees and what is done to it, for run.sh. finger.m touches it. */
#include <stdio.h>

#include <vulkui/app.h>
#include <vulkui/md3.h>

#include "finger.h"

enum { ID_BUTTON = 1, ID_LIST };

static void describe(const VulkUIFrame *f)
{
        static VulkUIFrame last;

        if (f->width != last.width || f->height != last.height ||
            f->inset_top != last.inset_top || f->dark != last.dark ||
            f->inset_bottom != last.inset_bottom)
                printf("screen %gx%g top %g bottom %g %s\n", (double)f->width,
                       (double)f->height, (double)f->inset_top,
                       (double)f->inset_bottom, f->dark ? "dark" : "light");
        last = *f;
}

int vulkui_main(VulkUIApp *app)
{
        VulkUI *ui = vulkui_open(app, &(VulkUIAppConfig){ .title = "test" });
        float before = 0;
        bool still = true, tapped = false;
        int frames = 0;

        setvbuf(stdout, NULL, _IOLBF, 0); /* it goes to a file */
        if (!ui)
                return 1;
        while (vulkui_next_frame(app)) {
                const VulkUIFrame *f = vulkui_current_frame(ui);
                VulkUIRect half = { 0, f->height / 2, f->width, f->height / 2 };
                VulkUIRect button = { f->width / 4, f->height / 4, f->width / 2,
                                      vulkui_dp(ui, 60) };
                VulkUIColumn list;
                float top;
                int i;

                describe(f);
                if (vulkui_is_leaving(app))
                        puts("leaving");

                if (++frames == 2) /* the first one is already there */
                        finger_tap();
                else if (frames < 2)
                        vulkui_animate(ui);
                if (vulkui_button(ui, ID_BUTTON, button, "Tap", VULKUI_PRIMARY,
                                  true) &&
                    !tapped) {
                        puts("tapped");
                        tapped = true;
                        finger_drag();
                }

                list = vulkui_scroll_begin(ui, ID_LIST, half, vulkui_dp(ui, 8));
                top = list.y;
                for (i = 0; i < 40; ++i)
                        vulkui_draw_rect(ui,
                                         vulkui_next(&list, vulkui_dp(ui, 40)),
                                         0, vulkui_theme(ui)->primary);
                vulkui_scroll_end(ui, ID_LIST, &list);
                if (!vulkui_is_leaving(app) && before != 0 && still &&
                    top < before) {
                        puts("scrolled");
                        still = false;
                }
                before = top;
        }
        return 0;
}
