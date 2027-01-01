/* SPDX-License-Identifier: GPL-3.0-only */
/* Says what it sees and what is done to it, for run.sh. finger.m touches it. */
#include <stdio.h>
#include <string.h>

#include <vulkui/app.h>
#include <vulkui/md3.h>

#include "finger.h"

enum { ID_BUTTON = 1, ID_LIST, ID_FIELD };
enum { ID_FLOAT = 1 }; /* of the window */

#define STEP 2 /* seconds for what finger.m does */
#define TYPE_TIME 40 /* and at most for what it types, in a busy simulator */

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

/* The window that floats. Each step does something to itself, and finger.m says
 * where it was left. run.sh looks at it. */
static int run_window(VulkUIApp *app, void *data)
{
        VulkUI *ui = vulkui_open(app, &(VulkUIAppConfig){ .title = "window" });
        char text[64] = "Oi";
        bool was_dark = false;
        double since = 0;
        int step = 0;

        (void)data;
        while (vulkui_next_frame(app)) {
                const VulkUIFrame *f = vulkui_current_frame(ui);
                const float gap = vulkui_dp(ui, 12);
                VulkUIRect all = { 0, 0, f->width, f->height };
                VulkUIColumn page = { gap, gap, f->width - 2 * gap, gap };

                vulkui_window_handle(app, all);
                vulkui_draw_rect(ui, all, vulkui_dp(ui, 28),
                                 vulkui_theme(ui)->primary_container);
                m3_text_field(ui, ID_FIELD,
                              vulkui_next(&page, vulkui_dp(ui, 56)), text,
                              sizeof text, &(M3TextField){ .label = "Note" });
                if (m3_button(ui, ID_BUTTON,
                              vulkui_next(&page, vulkui_dp(ui, 48)), "Tap",
                              NULL))
                        puts("window tapped");

                if (f->dark)
                        was_dark = true;
                else if (was_dark) /* the end of run.sh */
                        vulkui_quit(app);
                if (step > 6)
                        continue;
                vulkui_animate_after(ui, 0.1f);
                if (since == 0)
                        since = f->time;
                if (f->time - since < STEP)
                        continue;
                if (step == 4 && finger_window_waits())
                        continue; /* the keyboard takes a while to open */
                if (step == 5 && strcmp(text, FINGER_TYPED) != 0 &&
                    f->time - since < TYPE_TIME)
                        continue;
                since = f->time;
                switch (step++) {
                case 0:
                        finger_window_say("open");
                        finger_window_tap(0.5f, 0.62f);
                        break;
                case 1:
                        finger_window_drag(60, 40);
                        finger_window_say("dragged");
                        break;
                case 2:
                        vulkui_window_resize(app, 240, 160);
                        vulkui_window_move(app, 9999, 9999);
                        finger_window_say("moved");
                        break;
                case 3: /* the keyboard would cover it */
                        finger_window_say_moved("lifted");
                        finger_window_tap(0.8f, 0.25f);
                        break;
                case 4:
                        finger_type();
                        break;
                case 5:
                        if (strcmp(text, FINGER_TYPED) == 0)
                                puts("window typed all");
                        else
                                printf("FAIL the window has \"%s\"\n", text);
                        finger_drag(); /* outside of it */
                        finger_window_say("back");
                        break;
                case 6:
                        if (vulkui_editing(ui, &(VulkUIEditing){ 0 }))
                                puts("FAIL the window still types");
                        puts("window done");
                        break;
                }
        }
        return 0;
}

/* opens the keyboard, types and closes it */
static void type(VulkUIApp *app, VulkUI *ui, VulkUIRect r)
{
        static char text[64] = "Oi";
        static enum { CLOSED, OPEN, TYPED, DONE } step;
        const VulkUIFrame *f = vulkui_current_frame(ui);
        VulkUIEditing e;

        if (m3_text_field(ui, ID_FIELD, r, text, sizeof text,
                          &(M3TextField){ .label = "Name" }))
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
                        puts("enter");
                        finger_enter();
                        step = DONE;
                }
        } else if (step == DONE && f->inset_keyboard == 0) {
                static bool said;

                if (!said) {
                        puts("keyboard closed");
                        vulkui_window_open(app, ID_FLOAT,
                                           &(VulkUIWindow){ .run = run_window,
                                                            .x = 40,
                                                            .y = 300,
                                                            .width = 160,
                                                            .height = 150,
                                                            .transparent = true,
                                                            .frameless = true,
                                                            .on_top = true });
                }
                said = true;
        }
}

int vulkui_main(VulkUIApp *app)
{
        VulkUI *ui = vulkui_open(app, &(VulkUIAppConfig){ .title = "test" });
        float before = 0;
        bool still = true, tapped = false, window = false;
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
                if (vulkui_window_is_open(app, ID_FLOAT) != window) {
                        window = !window;
                        puts(window ? "window opened" : "window closed");
                }
                if (vulkui_is_leaving(app))
                        puts("leaving");

                if (++frames == 2) /* the first one is already there */
                        finger_tap();
                else if (frames < 2)
                        vulkui_animate(ui);
                if (m3_button(ui, ID_BUTTON, button, "Tap", NULL) && !tapped) {
                        puts("tapped");
                        tapped = true;
                        finger_drag();
                }

                type(app, ui,
                     (VulkUIRect){ f->width / 8, f->height * 0.13f,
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
