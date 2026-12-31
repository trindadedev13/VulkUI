/* SPDX-License-Identifier: GPL-3.0-only */
/* Asks to be touched and typed on, one thing at a time, and looks at what comes.
 * Who does it is the system, as a person would, from outside of the program:
 *
 *      do tap WINDOW X Y
 *      do drag WINDOW X Y TO_X TO_Y
 *      do move WINDOW X Y TO_X TO_Y     the same, and it has to go with it
 *      do scroll WINDOW X Y TIMES
 *      do type TEXT
 *      do key backspace, left or done (what ends the typing)
 *
 * In phones the points are of the screen; in computers, of the inside of the
 * window with that title. They are pixels, but points for Apple. It ends by
 * saying "end"; drive.sh waits for it. */
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#ifdef __ANDROID__
#include <android/log.h>
#endif
#ifdef __APPLE__
#include <TargetConditionals.h>
#endif

#include <vulkui/app.h>
#include <vulkui/md3.h>

#if defined __ANDROID__ || (defined __APPLE__ && TARGET_OS_IPHONE)
#define PHONE 1
#define TYPED "VULKUI 42" /* what their tools can type */
#else
#define PHONE 0
#define TYPED "A\xc3\xa7\xc3\xa3o 42" /* Ação 42 */
#endif
#if defined __APPLE__ && TARGET_OS_IPHONE
#define ARROWS 0 /* that keyboard has none */
#else
#define ARROWS 1
#endif

#define SETTLE 1.0 /* seconds, before asking for something */

enum { ID_TAP = 1, ID_SLIDER, ID_FIELD, ID_LIST };
enum { ID_WINDOW = 1 };

/* where the other window opens, and where it is dragged to, in dp */
#define WINDOW_X 60
#define WINDOW_Y 340
#define WINDOW_WIDTH 240
#define WINDOW_HEIGHT 190
#define DRAG_X 50
#define DRAG_Y (-90)

typedef struct Script {
        VulkUI *ui;
        const char *window;
        float x, y; /* pixels, of the window in the screen of a phone */
        int step;
        double since;
        bool asked;
        size_t typed;
} Script;

/* of the other window; the main one reads it after it closes */
static bool window_done;

static void say(const char *format, ...)
{
        char text[256];
        va_list args;

        va_start(args, format);
        vsnprintf(text, sizeof text, format, args);
        va_end(args);
#ifdef __ANDROID__
        __android_log_print(ANDROID_LOG_INFO, "input", "%s", text);
#else
        puts(text);
        fflush(stdout);
#endif
}

/* true once in each step, when it is time to ask for it */
static bool asks(Script *s)
{
        double now = vulkui_current_frame(s->ui)->time;

        vulkui_animate_after(s->ui, 0.1f);
        if (s->since == 0)
                s->since = now;
        if (s->asked || now - s->since < SETTLE)
                return false;
        s->asked = true;
        return true;
}

/* goes to the next step if what it asked for happened */
static void expect(Script *s, bool ok, const char *what)
{
        if (!s->asked || !ok)
                return;
        say("ok %s: %s", s->window, what);
        ++s->step;
        s->since = 0;
        s->asked = false;
}

static float units(const Script *s, float pixels)
{
#ifdef __APPLE__
        return pixels / vulkui_dp(s->ui, 1);
#else
        (void)s;
        return pixels;
#endif
}

static void ask_at(const Script *s, const char *what, float x, float y)
{
        say("do %s %s %.0f %.0f", what, s->window, (double)units(s, s->x + x),
            (double)units(s, s->y + y));
}

static void ask_tap(const Script *s, VulkUIRect r)
{
        ask_at(s, "tap", r.x + r.w * 0.7f, r.y + r.h / 2);
}

static void ask_drag(const Script *s, const char *what, float x, float y,
                     float to_x, float to_y)
{
        say("do %s %s %.0f %.0f %.0f %.0f", what, s->window,
            (double)units(s, s->x + x), (double)units(s, s->y + y),
            (double)units(s, s->x + to_x), (double)units(s, s->y + to_y));
}

static bool types(const Script *s)
{
        VulkUIEditing e;

        return vulkui_editing(s->ui, &e);
}

/* each step of the field, that is the same in both windows. False after them */
static bool type(Script *s, int step, VulkUIRect field, const char *text)
{
        switch (step) {
        case 0:
                if (asks(s))
                        ask_tap(s, field);
                expect(s, types(s), "a field gets the focus");
                return true;
        case 1:
                if (asks(s))
                        say("do type " TYPED "X");
                if (strlen(text) != s->typed) /* to know what is missing */
                        say("   has \"%s\"", text);
                s->typed = strlen(text);
                expect(s, strcmp(text, TYPED "X") == 0, "types");
                return true;
        case 2:
                if (asks(s))
                        say("do key backspace");
                expect(s, strcmp(text, TYPED) == 0, "deletes");
                return true;
        case 3: {
                VulkUIEditing e;

                if (!ARROWS) {
                        s->asked = true;
                        expect(s, true, "has no arrows");
                        return true;
                }
                if (asks(s))
                        say("do key left");
                expect(s,
                       vulkui_editing(s->ui, &e) &&
                               e.cursor == strlen(TYPED) - 1,
                       "moves the cursor");
                return true;
        }
        case 4:
                if (asks(s))
                        say("do key done");
                expect(s, !types(s), "leaves the field");
                return true;
        }
        return false;
}

/* ---- the other window ---- */

static int run_window(VulkUIApp *app, void *data)
{
        VulkUI *ui = vulkui_open(app, &(VulkUIAppConfig){ .title = "Other" });
        Script s = { .ui = ui, .window = "Other" };
        char text[64] = "";
        int taps = 0;

        (void)data;
        if (PHONE && ui) {
                s.x = vulkui_dp(ui, WINDOW_X);
                s.y = vulkui_dp(ui, WINDOW_Y);
        }
        while (vulkui_next_frame(app)) {
                const VulkUIFrame *f = vulkui_current_frame(ui);
                const float gap = vulkui_dp(ui, 12);
                VulkUIColumn page = { gap, 0, f->width - 2 * gap, gap };
                VulkUIRect title = vulkui_next(&page, vulkui_dp(ui, 40));
                VulkUIRect button = vulkui_next(&page, vulkui_dp(ui, 48));
                VulkUIRect field = vulkui_next(&page, vulkui_dp(ui, 56));

                vulkui_window_handle(app, title);
                vulkui_label(ui, VULKUI_FONT_TITLE, title, VULKUI_CENTER,
                             vulkui_theme(ui)->on_background, "Drag", false);
                if (m3_button(ui, ID_TAP, button, "Tap", NULL))
                        ++taps;
                m3_text_field(ui, ID_FIELD, field, text, sizeof text,
                              &(M3TextField){ .label = "Text",
                                              .input = VULKUI_INPUT_CODE });
                switch (s.step) {
                case 0:
                        if (asks(&s))
                                ask_tap(&s, button);
                        expect(&s, taps == 1, "a tap");
                        break;
                case 1: { /* the next one says if it is there */
                        float x = title.x + title.w / 2;
                        float y = title.y + title.h / 2;
                        float dx = vulkui_dp(ui, DRAG_X);
                        float dy = vulkui_dp(ui, DRAG_Y);

                        if (asks(&s)) {
                                ask_drag(&s, "move", x, y, x + dx, y + dy);
                                if (PHONE) {
                                        s.x += dx;
                                        s.y += dy;
                                }
                                ++s.step;
                                s.since = f->time + 1; /* the finger is slow */
                                s.asked = false;
                        }
                        break;
                }
                case 2:
                        if (asks(&s))
                                ask_tap(&s, button);
                        expect(&s, taps == 2, "a tap after dragging it");
                        break;
                default:
                        if (type(&s, s.step - 3, field, text))
                                break;
                        window_done = taps == 2;
                        vulkui_quit(app);
                }
        }
        return 0;
}

/* ---- the main one ---- */

int vulkui_main(VulkUIApp *app)
{
        VulkUI *ui = vulkui_open(app, &(VulkUIAppConfig){ .title = "Main",
                                                          .width = 420,
                                                          .height = 640 });
        Script s = { .ui = ui, .window = "Main" };
        char text[64] = "";
        float slider = 0.2f;
        int taps = 0;

        if (!ui)
                return 1;
        while (vulkui_next_frame(app)) {
                const VulkUIFrame *f = vulkui_current_frame(ui);
                const float gap = vulkui_dp(ui, 16);
                VulkUIColumn page = { gap, f->inset_top + gap,
                                      f->width - 2 * gap, gap };
                VulkUIRect button = vulkui_next(&page, vulkui_dp(ui, 48));
                VulkUIRect bar = vulkui_next(&page, vulkui_dp(ui, 48));
                VulkUIRect field = vulkui_next(&page, vulkui_dp(ui, 56));
                VulkUIRect area = { page.x, page.y, page.w,
                                    f->height - page.y };
                VulkUIColumn list;
                int i;

                /* to know if what does not work is the touch or what it does */
                if (f->touch && (f->touch->pressed || f->touch->released ||
                                 f->touch->cancelled))
                        say("   %s at %.0f %.0f",
                            f->touch->pressed  ? "pressed" :
                            f->touch->released ? "released" :
                                                 "cancelled",
                            (double)units(&s, f->touch->x),
                            (double)units(&s, f->touch->y));
                if (m3_button(ui, ID_TAP, button, "Tap", NULL))
                        ++taps;
                m3_slider(ui, ID_SLIDER, bar, &slider, NULL);
                m3_text_field(ui, ID_FIELD, field, text, sizeof text,
                              &(M3TextField){ .label = "Text",
                                              .input = VULKUI_INPUT_CODE });
                list = vulkui_scroll_begin(ui, ID_LIST, area, gap);
                for (i = 0; i < 40; ++i)
                        vulkui_draw_rect(ui,
                                         vulkui_next(&list, vulkui_dp(ui, 40)),
                                         0, vulkui_theme(ui)->primary);
                vulkui_scroll_end(ui, ID_LIST, &list);

                switch (s.step) {
                case 0:
                        if (asks(&s))
                                ask_tap(&s, button);
                        expect(&s, taps == 1, "a tap");
                        break;
                case 1:
                        if (asks(&s))
                                ask_drag(&s, "drag", bar.x + bar.w * 0.2f,
                                         bar.y + bar.h / 2,
                                         bar.x + bar.w * 0.8f,
                                         bar.y + bar.h / 2);
                        expect(&s, fabsf(slider - 0.8f) < 0.06f, "a drag");
                        break;
                case 2: {
                        float x = area.x + area.w / 2;
                        float y = area.y + area.h * 0.7f;

                        if (asks(&s)) {
                                if (PHONE)
                                        ask_drag(&s, "drag", x, y, x,
                                                 area.y + area.h * 0.2f);
                                else
                                        say("do scroll %s %.0f %.0f 3",
                                            s.window, (double)units(&s, x),
                                            (double)units(&s, y));
                        }
                        expect(&s,
                               vulkui_scroll_offset(ui, ID_LIST, NULL) >
                                       vulkui_dp(ui, 60),
                               "scrolls");
                        break;
                }
                default:
                        if (type(&s, s.step - 3, field, text))
                                break;
                        if (s.step == 8) {
                                vulkui_window_open(
                                        app, ID_WINDOW,
                                        &(VulkUIWindow){
                                                .run = run_window,
                                                .x = WINDOW_X,
                                                .y = WINDOW_Y,
                                                .width = WINDOW_WIDTH,
                                                .height = WINDOW_HEIGHT });
                                ++s.step;
                        } else if (s.step == 9 &&
                                   !vulkui_window_is_open(app, ID_WINDOW)) {
                                ++s.step;
                                if (!window_done || taps != 1)
                                        say("FAIL %d taps, and the window %s",
                                            taps,
                                            window_done ? "ended" :
                                                          "did not end");
                                else
                                        say("end");
                        }
                }
        }
        return 0;
}
