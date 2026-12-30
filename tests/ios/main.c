/* SPDX-License-Identifier: GPL-3.0-only */
/* Says what it sees and what is done to it, for run.sh. finger.m touches it. */
#include <stdio.h>
#include <string.h>

#include <vulkui/app.h>
#include <vulkui/md3.h>

#include "finger.h"

enum { ID_BUTTON = 1, ID_LIST, ID_FIELD };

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

/* opens the keyboard, types and closes it */
static void type(VulkUI *ui, VulkUIRect r)
{
        static char text[64] = "Oi";
        static enum { CLOSED, OPEN, TYPED, DONE } step;
        const VulkUIFrame *f = vulkui_current_frame(ui);
        VulkUIEditing e;

        if (vulkui_text_field(ui, ID_FIELD, r, text, sizeof text,
                              &(VulkUITextField){ .label = "Name" }))
                printf("text %s\n", text);
        if (step == CLOSED && f->inset_keyboard > f->inset_bottom) {
                printf("keyboard open %g\n", (double)f->inset_keyboard);
                finger_type();
                step = OPEN;
        } else if (step == OPEN && strcmp(text, FINGER_TYPED) == 0 &&
                   vulkui_editing(ui, &e) && e.cursor == 2) {
                puts("typed all");
                step = TYPED;
                vulkui_animate_after(ui, 4); /* for the picture */
        } else if (step == TYPED) {
                static double since;

                if (since == 0)
                        since = f->time;
                if (f->time - since > 4) {
                        finger_enter();
                        step = DONE;
                }
        } else if (step == DONE && f->inset_keyboard == 0) {
                static bool said;

                if (!said)
                        puts("keyboard closed");
                said = true;
        }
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

                type(ui, (VulkUIRect){ f->width / 8, f->height * 0.13f,
                                       f->width * 3 / 4, vulkui_dp(ui, 56) });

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
                        finger_tap_field();
                }
                before = top;
        }
        return 0;
}
