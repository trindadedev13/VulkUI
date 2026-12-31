/* SPDX-License-Identifier: GPL-3.0-only */
/* vulkui_test FONT.ttf OUTPUT_DIR: uses the gallery through touches, and tries
 * what it does not cover. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gallery.h"
#include "headless.h"

static VulkUI *ui;
static Gallery gallery;
static void draw_gallery(VulkUI *u)
{
        gallery_draw(&gallery, u);
}

static void (*program)(VulkUI *) = draw_gallery;
static VulkUIFrame frame = { .width = 1080,
                             .height = 2340,
                             .inset_top = 90,
                             .inset_bottom = 60,
                             .dark = true };
static const char *out_dir;
static int failures;

static void check(bool ok, const char *what)
{
        printf("%s %s\n", ok ? "ok  " : "FAIL", what);
        failures += !ok;
}

static void run(const VulkUITouch *t)
{
        frame.time += 0.016;
        frame.touch = t;
        vulkui_begin(ui, &frame);
        program(ui);
        vulkui_end(ui);
}

/* until the animations end */
static void settle(void)
{
        int i;

        run(NULL);
        for (i = 0; i < 300 && vulkui_is_animating(ui); ++i)
                run(NULL);
        if (i == 300)
                check(false, "the animations end");
}

static void touch(float x, float y, bool pressed, bool released)
{
        VulkUITouch t = { .x = x,
                          .y = y,
                          .down = !released,
                          .pressed = pressed,
                          .released = released };

        run(&t);
        if (released)
                run(NULL);
}

static void tap(float x, float y)
{
        touch(x, y, true, false);
        touch(x, y, false, true);
}

static bool shows(const char *text)
{
        float x, y;

        settle();
        return vulkui_find_text(ui, text, &x, &y);
}

static void tap_text(const char *text)
{
        float x, y;

        settle();
        if (vulkui_find_text(ui, text, &x, &y))
                tap(x, y);
        else
                check(false, text);
}

static void picture(const char *name)
{
        char path[512];
        int i;

        /* several frames, to go through all the swapchain images */
        for (i = 0; i < 6; ++i) {
                run(NULL);
                if (vulkui_present(ui) == VULKUI_FAILED) {
                        printf("FAIL %s\n", vulkui_error(ui));
                        exit(1);
                }
        }
        snprintf(path, sizeof path, "%s/%s.ppm", out_dir, name);
        check(headless_save(ui, path), name);
}

/* ---- the gallery ---- */

static void check_text(const char *expected, size_t cursor, const char *what)
{
        VulkUIEditing e = { 0 };

        run(NULL);
        check(vulkui_editing(ui, &e) && strcmp(e.text, expected) == 0 &&
                      strcmp(gallery.name, expected) == 0 && e.cursor == cursor,
              what);
}

static void test_typing(void)
{
        VulkUIEditing e = { 0 }, before = { 0 };
        float x, y, below;

        check(!vulkui_editing(ui, &e), "no keyboard before a tap");
        strcpy(gallery.name, "Ab");
        run(NULL);
        tap(540,
            frame.height - frame.inset_bottom - vulkui_dp(ui, 12 + 52 + 40));
        check(vulkui_editing(ui, &before) && strcmp(before.text, "Ab") == 0 &&
                      before.cursor == 2,
              "a tap opens it, with the cursor at the end");
        check(shows("Done") && vulkui_find_text(ui, "Done", &x, &below),
              "field");
        frame.inset_keyboard = 900;
        settle();
        check(vulkui_find_text(ui, "Done", &x, &y) && y < below - 700,
              "the sheet goes above the keyboard");
        vulkui_edit_insert(ui, "\xc3\xa7\xc3\xa3o");
        check_text("Ab\xc3\xa7\xc3\xa3o", 7, "types");
        vulkui_edit_key(ui, VULKUI_KEY_LEFT);
        vulkui_edit_key(ui, VULKUI_KEY_LEFT);
        check_text("Ab\xc3\xa7\xc3\xa3o", 4, "moves by characters");
        vulkui_edit_key(ui, VULKUI_KEY_BACKSPACE);
        vulkui_edit_key(ui, VULKUI_KEY_DELETE);
        check_text("Abo", 2, "erases them whole");
        vulkui_editing(ui, &e);
        check(e.revision == before.revision, "the keyboard is not disturbed");
        strcpy(gallery.name, "New");
        check_text("New", 3, "the program changes it");
        vulkui_editing(ui, &e);
        check(e.revision != before.revision, "and the keyboard is told");
        vulkui_edit_set(ui, "From the system", 4);
        check_text("From the system", 4, "all at once");
        picture("sheet");
        check(vulkui_find_text(ui, "From the system", &x, &y),
              "shows what was typed");
        vulkui_edit_set(ui, "0123456789012345678901234567890\xc3\xa7", 99);
        check_text("0123456789012345678901234567890", 31, "the end is cut");
        vulkui_edit_key(ui, VULKUI_KEY_BACKSPACE);
        vulkui_edit_insert(ui, "\xc3\xa7");
        check_text("012345678901234567890123456789", 30,
                   "never half a character");
        vulkui_edit_set(ui, "VulkUI", 6);
        run(NULL);
        tap(540, 300);
        frame.inset_keyboard = 0;
        settle();
        check(!vulkui_editing(ui, &e) && gallery.showing == NOTHING,
              "a tap outside closes everything");
        tap_text("Sheet");
        settle();
}

static void test_gallery(void)
{
        VulkUIColor primary;
        VulkUIEditing e;
        float x, y;
        int i;

        run(NULL);
        check(vulkui_is_animating(ui), "a new card asks for another frame");
        run(NULL);
        run(NULL);
        check(!vulkui_is_animating(ui), "and then it stops");
        picture("gallery");
        tap_text("Disabled");
        check(!shows("Close"), "a disabled button does nothing");
        tap_text("Dialog");
        run(NULL);
        run(NULL);
        picture("dialog_opening");
        check(shows("Close"), "opens a dialog");
        picture("dialog");
        tap_text("Sheet");
        check(!shows("Done"), "what is behind does not react");
        tap_text("Dialog");
        tap_text("Close");
        run(NULL);
        check(vulkui_is_animating(ui) && vulkui_find_text(ui, "Close", &x, &y),
              "it fades out");
        tap(x, y);
        check(gallery.showing == NOTHING, "without reacting");
        check(!shows("Close"), "closes it with the button");
        tap_text("Dialog");
        tap(540, 200);
        check(!shows("Close"), "a tap outside closes it");
        tap_text("Sheet");
        check(shows("Done"), "and the next tap already works");
        test_typing();
        frame.back = true;
        run(NULL);
        check(!vulkui_back_is_unused(ui), "back closes it");
        run(NULL);
        check(vulkui_back_is_unused(ui), "and then it is for the system");
        frame.back = false;
        check(!shows("Done"), "it is closed");
        tap_text("Dark theme");
        check(!vulkui_theme(ui)->dark, "switch");
        tap_text("Dark theme");

        /* dragging a button scrolls the list, and it does not click */
        primary = vulkui_theme(ui)->primary;
        touch(300, 1800, true, false);
        for (i = 1; i <= 10; ++i)
                touch(300, 1800 - 15 * (float)i, false, false);
        touch(300, 1650, false, true);
        for (i = 0; i < 300 && vulkui_is_animating(ui); ++i)
                run(NULL);
        check(i > 2 && i < 300, "the list goes on for a while and stops");
        /* to the end; not over the color picker, which takes the drag */
        touch(300, 1000, true, false);
        touch(300, 600, false, false);
        touch(300, 100, false, false);
        touch(300, 100, false, true);
        check(vulkui_theme(ui)->primary == primary && shows("#7C5CFF"),
              "scrolling changes nothing else");
        picture("gallery_end");

        /* a field in a list goes to where it can be seen */
        check(vulkui_find_text(ui, "#7C5CFF", &x, &y), "color field");
        tap(x, y);
        check(vulkui_editing(ui, &e) && strcmp(e.text, "#7C5CFF") == 0,
              "types a color");
        frame.inset_keyboard = 1000;
        settle();
        vulkui_edit_set(ui, "#12AB", 5);
        check(shows("#12AB") && gallery.picker.color == 0x7C5CFF,
              "it is not one yet");
        check(vulkui_find_text(ui, "#12AB", &x, &y) && y < 1340 && y > 90,
              "above the keyboard");
        vulkui_edit_set(ui, "12ab9f", 6);
        run(NULL);
        check(gallery.picker.color == 0x12AB9F, "now it is");
        picture("typing_color");
        vulkui_focus(ui, 0);
        frame.inset_keyboard = 0;
        check(shows("#12AB9F"), "and it is shown as the others");

        /* wheel */
        for (i = 0; i < 40; ++i)
                run(&(VulkUITouch){ .x = 500, .y = 500, .scroll = -100 });
        check(shows("Buttons"), "the wheel goes to the top");
        run(&(VulkUITouch){ .x = 500, .y = 500, .scroll = 1e5f });
        check(!shows("Buttons"), "and to the end");

        vulkui_set_animations(ui, false);
        gallery.showing = DIALOG;
        run(NULL);
        run(NULL);
        check(!vulkui_is_animating(ui), "without animations");
        gallery.showing = NOTHING;
        settle();
        vulkui_set_animations(ui, true);
        vulkui_scroll_to(ui, 1, 0);
}

/* ---- the other pages: Material 3 ---- */

static void drag(float x, float y, float dx, float dy, int steps)
{
        int i;

        touch(x, y, true, false);
        for (i = 1; i <= steps; ++i)
                touch(x + dx * (float)i / (float)steps,
                      y + dy * (float)i / (float)steps, false, false);
        touch(x + dx, y + dy, false, true);
}

/* scrolls the list of the page until the text is there */
static void reveal(GalleryPage page, const char *text)
{
        float limit, offset, x, y;

        vulkui_scroll_to(ui, 1 + (VulkUIID)page, 0);
        run(NULL);
        for (offset = 0;; offset += 500) {
                vulkui_scroll_to(ui, 1 + (VulkUIID)page, offset);
                settle();
                vulkui_scroll_offset(ui, 1 + (VulkUIID)page, &limit);
                if ((vulkui_find_text(ui, text, &x, &y) && y > 400 &&
                     y < 1900) ||
                    offset > limit)
                        return;
        }
}

static void test_actions(void)
{
        float x, y;

        tap_text("Actions");
        check(gallery.page == PAGE_ACTIONS, "goes to another page");
        picture("actions");
        reveal(PAGE_ACTIONS, "Month");
        tap_text("Month");
        check(gallery.group == 4 || gallery.segments == 4, "button groups");
        reveal(PAGE_ACTIONS, "Send");
        check(vulkui_find_text(ui, "Send", &x, &y), "split button");
        tap(x + vulkui_dp(ui, 52), y);
        check(gallery.split && shows("Send later"), "opens a menu");
        picture("menu");
        tap_text("Discard");
        check(!gallery.split && !shows("Send later"), "and closes it");
        tap_text("Floating toolbar");
        check(gallery.toolbar, "switch");
        picture("toolbar");
        tap_text("Floating toolbar");
        tap(frame.width - vulkui_dp(ui, 44),
            frame.height - frame.inset_bottom - vulkui_dp(ui, 80 + 44));
        check(gallery.fab_menu && shows("Reminder"), "menu of a button");
        picture("fab_menu");
        tap_text("Reminder");
        check(!gallery.fab_menu && !shows("Reminder"), "that closes too");
}

static void test_inputs(void)
{
        VulkUIEditing e = { 0 };

        tap_text("Inputs");
        picture("inputs");
        tap_text("Download the updates");
        check(gallery.checked[0] && gallery.checked[1], "all the checkboxes");
        tap_text("Download the updates");
        check(!gallery.checked[0] && !gallery.checked[1], "none of them");
        tap_text("Never");
        check(gallery.radio == 2, "radio buttons");
        reveal(PAGE_INPUTS, "Music");
        tap_text("Music");
        check(gallery.chips == 5, "chips");
        reveal(PAGE_INPUTS, "Price");
        tap_text("Price");
        vulkui_edit_insert(ui, "12345678");
        run(NULL);
        check(vulkui_editing(ui, &e) && strcmp(gallery.price, "12345678") == 0,
              "types in a field");
        check(shows("8/6"), "counts the letters");
        vulkui_focus(ui, 0);
        reveal(PAGE_INPUTS, "City");
        tap_text("City");
        picture("select");
        tap_text("Mumbai");
        check(gallery.city == 2, "selects one of a list");
        reveal(PAGE_INPUTS, "2025-08-17");
        tap_text("2025-08-17");
        check(shows("Select date") && shows("August 2025"), "date dialog");
        picture("date");
        tap_text("28");
        tap_text("OK");
        check(gallery.date.day == 28 && gallery.date.month == 8, "a new date");
        tap_text("2025-08-28");
        tap_text("5");
        tap_text("Cancel");
        check(gallery.date.day == 28, "the same one");
        tap_text("10:20");
        check(shows("Select time"), "time dialog");
        picture("time");
        tap_text("4");
        check(shows("55"), "after the hours, the minutes");
        tap_text("45");
        tap_text("PM");
        tap_text("OK");
        check(gallery.time.hour == 16 && gallery.time.minute == 45,
              "a new time");
}

static void test_pager(void)
{
        float x, y, x0 = 0, x1;

        reveal(PAGE_CONTENT, "Swipe to see the reviews");
        check(vulkui_find_text(ui, "Swipe to see the reviews", &x, &y) &&
                      !vulkui_find_text(ui, "This is the last page", &x, &y),
              "a tab changes the page, and only that one is drawn");
        vulkui_find_text(ui, "Swipe to see the reviews", &x, &y);
        drag(x, y, -300, 0, 40);
        check(gallery.tabs == 1, "a short and slow swipe stays in the page");
        drag(x, y, -200, 0, 4);
        check(gallery.tabs == 2, "a fast one goes to the next");
        drag(x, y, -900, 0, 8);
        check(gallery.tabs == 2, "there is nothing after the last one");
        settle();
        vulkui_find_text(ui, "This is the last page", &x0, &y);
        touch(x, y, true, false);
        touch(x - 60, y, false, false);
        touch(x - 500, y, false, false);
        run(NULL);
        check(vulkui_find_text(ui, "This is the last page", &x1, &y) &&
                      x1 < x0 - 4,
              "but it stretches");
        picture("pager_edge");
        touch(x - 500, y, false, true);
        settle();
        check(vulkui_find_text(ui, "This is the last page", &x1, &y) &&
                      fabsf(x1 - x0) < 1,
              "and goes back");
        drag(x, y, 700, 0, 40);
        check(gallery.tabs == 1, "a long one goes back");
        touch(x, y, true, false);
        touch(x - 60, y, false, false);
        touch(x - 540, y, false, false);
        picture("pager");
        check(vulkui_find_text(ui, "This is the last page", &x, &y),
              "two pages are seen while a finger moves them");
        touch(x, y, false, true);
        settle();
        gallery.tabs = 0;
        check(shows("Swipe to see the details"), "the program changes it too");
        gallery.tabs = 1;
        settle();
        reveal(PAGE_CONTENT, "Swipe to see the reviews");
        vulkui_find_text(ui, "Swipe to see the reviews", &x, &y);
        drag(x, y, 0, -400, 8);
        check(gallery.tabs == 1, "up and down it is the list that moves");
}

static void test_content(void)
{
        float x, y;

        tap_text("Content");
        picture("content");
        tap_text("Trips");
        check(gallery.tabs == 1, "tabs");
        test_pager();
        reveal(PAGE_CONTENT, "Swipe me");
        check(vulkui_find_text(ui, "Swipe me", &x, &y), "item of a list");
        drag(x, y, 60, 0, 40);
        check(shows("Swipe me") && !gallery.swiped,
              "a short and slow swipe is nothing");
        drag(x, y, 800, 0, 8);
        check(!shows("Swipe me") && gallery.swiped, "a long one takes it out");
        reveal(PAGE_CONTENT, "Label small");
        picture("content_end");
}

static void test_feedback(void)
{
        float x, y;
        int i;

        tap(frame.width - 100, frame.height - frame.inset_bottom - 100);
        check(gallery.page == PAGE_FEEDBACK, "the last page");
        picture("feedback");
        /* it never stops: there is no settle() here */
        check(vulkui_find_text(ui, "Snackbar", &x, &y), "messages");
        tap(x, y);
        for (i = 0; i < 60; ++i)
                run(NULL);
        check(vulkui_find_text(ui, "Undo", &x, &y), "a message appears");
        picture("snackbar");
        for (i = 0; i < 300; ++i)
                run(NULL);
        check(!vulkui_find_text(ui, "Undo", &x, &y) && !gallery.snackbar,
              "and leaves by itself");
        vulkui_find_text(ui, "Alert", &x, &y);
        tap(x, y);
        for (i = 0; i < 60; ++i)
                run(NULL);
        picture("alert");
        check(vulkui_find_text(ui, "Delete", &x, &y), "alert");
        tap(x, y);
        for (i = 0; i < 60; ++i)
                run(NULL);
        check(gallery.showing == NOTHING &&
                      !vulkui_find_text(ui, "Delete", &x, &y),
              "that is answered");
        drag(300, 600, 0, 900, 30);
        for (i = 0; i < 60; ++i)
                run(NULL);
        check(gallery.refreshing, "pulls to refresh");
        picture("refreshing");
        for (i = 0; i < 200; ++i)
                run(NULL);
        check(!gallery.refreshing, "until it is done");
}

static void test_around(void)
{
        int i;

        gallery.page = PAGE_BASICS;
        vulkui_scroll_to(ui, 1, 0);
        settle();
        tap(vulkui_dp(ui, 28), frame.inset_top + vulkui_dp(ui, 32));
        check(gallery.drawer && shows("Basics"), "drawer");
        picture("drawer");
        drag(600, 1000, -500, 0, 5);
        settle();
        check(!gallery.drawer, "a finger closes it");
        tap(frame.width - vulkui_dp(ui, 28),
            frame.inset_top + vulkui_dp(ui, 32));
        check(shows("Fruit salad"), "menu of an app bar");
        tap_text("Vibrant");
        check(gallery.variant == VULKUI_VIBRANT, "changes the theme");
        gallery.variant = VULKUI_TONAL_SPOT;

        /* what is touched in a list waits a bit to look pressed */
        settle();
        touch(300, 520, true, false);
        check(!vulkui_is_held(ui, 1010), "it may be going to scroll");
        for (i = 0; i < 8; ++i)
                touch(300, 520, false, false);
        check(vulkui_is_held(ui, 1010), "but it was not");
        touch(300, 520, false, true);
        settle();
        gallery.showing = NOTHING;
        settle();

        check(vulkui_wait(ui) < 0, "nothing to wait for");
        vulkui_animate_after(ui, 2);
        check(vulkui_wait(ui) > 1.9f && vulkui_wait(ui) <= 2, "waits");

        /* a tablet */
        frame.width = 2200;
        frame.height = 1400;
        frame.inset_top = 60;
        settle();
        check(shows("Feedback"), "wide window");
        frame.width = 1080;
        frame.height = 2340;
        frame.inset_top = 90;
        settle();
}

/* ---- what the gallery does not have ---- */

static int clicks;

static void clipped(VulkUI *u)
{
        VulkUIRect all = { 100, 100, 800, 800 };
        VulkUIRect half = { 100, 100, 400, 800 };
        int i;

        vulkui_push_clip(u, half);
        vulkui_draw_rect(u, all, 0, vulkui_rgb(0xFF0000));
        clicks += vulkui_clicked(u, 1, all);
        vulkui_pop_clip(u);
        /* more than the library keeps: they still have to match */
        for (i = 0; i < 20; ++i)
                vulkui_push_clip(u, half);
        for (i = 0; i < 20; ++i)
                vulkui_pop_clip(u);
        vulkui_pop_clip(u); /* one too many */
        vulkui_draw_circle(u, 900, 1500, 50, vulkui_rgb(0x00FF00));
}

static void many(VulkUI *u)
{
        int i;

        for (i = 0; i < 20000; ++i) {
                VulkUIRect r = { (float)(i % 100) * 10, (float)(i / 100) * 10,
                                 8, 8 };

                vulkui_draw_rect(u, r, 2, vulkui_rgb(0x00FF00));
        }
}

static uint32_t pixel(int x, int y)
{
        uint32_t w, h, c = 0;
        uint8_t *p = vulkui_capture(ui, &w, &h);

        if (p)
                memcpy(&c, p + ((uint32_t)y * w + (uint32_t)x) * 4, 4);
        free(p);
        return c;
}

static void test_drawing(void)
{
        program = clipped;
        picture("clip");
        check(pixel(499, 500) == vulkui_rgb(0xFF0000) &&
                      pixel(501, 500) == vulkui_theme(ui)->background,
              "clips what is drawn");
        check(pixel(900, 1500) == vulkui_rgb(0x00FF00), "and only that");
        tap(700, 500);
        check(clicks == 0, "and what is touched");
        tap(300, 500);
        check(clicks == 1, "inside it works");

        program = many;
        picture("many");
        check(pixel(994, 1994) == vulkui_rgb(0x00FF00),
              "draws 20000 shapes in a frame");
}

static void test_text(void)
{
        float w = vulkui_text_width(ui, VULKUI_FONT_BODY, "word word");
        float one = vulkui_paragraph_height(ui, VULKUI_FONT_BODY, w + 1,
                                            "word word");

        check(vulkui_dp(ui, 1) == 3 && vulkui_dp(ui, 2) == 6 &&
                      vulkui_dp_exact(ui, 1) == 2.8125f,
              "sizes in whole pixels, and exact ones");
        check(w == floorf(w) && one == floorf(one),
              "a text takes whole pixels");
        check(vulkui_paragraph_height(ui, VULKUI_FONT_BODY, w, "word word") ==
                      one,
              "a text fits in its own width");
        check(vulkui_paragraph_height(ui, VULKUI_FONT_BODY, w - 1,
                                      "word word") == 2 * one,
              "breaks lines at spaces");
        check(vulkui_paragraph_height(ui, VULKUI_FONT_BODY, 1e5f, "a\nb") ==
                      2 * one,
              "and at \\n");
        check(vulkui_paragraph_height(ui, VULKUI_FONT_BODY, 1, "abc") ==
                      3 * one,
              "a width of nothing still ends");
        check(vulkui_paragraph_height(ui, VULKUI_FONT_BODY, 100, "") == 0,
              "an empty text has no height");
        check(vulkui_text_width(ui, VULKUI_FONT_BODY, "\xe6\xbc\xa2") ==
                      vulkui_text_width(ui, VULKUI_FONT_BODY, "?"),
              "a character that is not in the font");
        check(vulkui_text_width(ui, VULKUI_FONT_BODY, "\xe2\x82\xac") !=
                      vulkui_text_width(ui, VULKUI_FONT_BODY, "?"),
              "and one that is");
}

/* ---- a widget with its own text ---- */

#define ID_NOTE 900

static char note[256] = "one\ntwo";
static size_t note_at = 7;
static VulkUITyped note_typed;
static bool note_used, note_save;
static float note_zoom = 1;

static void draw_note(VulkUI *u)
{
        VulkUIRect r = { 100, 400, 800, 400 };

        note_used = false;
        note_save = vulkui_shortcut(u, 'S', VULKUI_CTRL);
        note_zoom *= vulkui_zoomed(u, r);
        vulkui_mono_text(u, r.x, r.y, 40 * note_zoom, vulkui_rgb(0xFFFFFF),
                         note, strlen(note), VULKUI_MONO_ITALIC);
        if (vulkui_clicked(u, ID_NOTE, r))
                vulkui_focus(u, ID_NOTE);
        if (!vulkui_typing(u, ID_NOTE, VULKUI_INPUT_SOURCE))
                return;
        if (vulkui_typed(u, ID_NOTE, &note_typed)) {
                const VulkUITyped *t = &note_typed;
                char rest[256];

                note_used = true;
                strcpy(rest, note + note_at + t->after);
                note_at -= t->before;
                snprintf(note + note_at, sizeof note - note_at, "%s%s", t->text,
                         rest);
                note_at += strlen(t->text);
                note_at = (size_t)((int)note_at + t->move);
        }
        vulkui_typing_near(u, ID_NOTE, note, strlen(note), note_at);
}

static uint32_t note_revision(void)
{
        VulkUIEditing e = { 0 };

        run(NULL);
        return vulkui_editing(ui, &e) && e.own_text ? e.revision : 0;
}

static void test_own_text(void)
{
        VulkUIEditing e;
        uint32_t before;

        program = draw_note;
        settle();
        vulkui_edit_insert(ui, "x");
        run(NULL);
        check(!note_used, "nobody is typing");
        tap(200, 500);
        run(NULL);
        check(vulkui_editing(ui, &e) && e.cursor == 7 &&
                      strcmp(e.text, note) == 0 &&
                      e.kind == VULKUI_INPUT_SOURCE,
              "the keyboard sees what is near the cursor");
        before = note_revision();
        vulkui_edit_set(ui, "one\ntwo!", 8);
        run(NULL);
        check(note_used && strcmp(note, "one\ntwo!") == 0 && note_at == 8,
              "what the keyboard adds");
        vulkui_edit_set(ui, "onetwo!", 3);
        run(NULL);
        check(strcmp(note, "onetwo!") == 0 && note_at == 3,
              "what it takes away");
        vulkui_edit_set(ui, "onetwo!", 5);
        run(NULL);
        check(note_used && note_typed.move == 2 && note_at == 5,
              "it moves the cursor");
        vulkui_edit_set(ui, "on\xc3\xa9two!", 4);
        run(NULL);
        check(strcmp(note, "on\xc3\xa9two!") == 0 && note_at == 4,
              "a letter becomes another");
        vulkui_edit_set(ui, "on\xc3\xa8two!", 4);
        run(NULL);
        check(note_typed.before == 2 &&
                      strcmp(note_typed.text, "\xc3\xa8") == 0,
              "characters are not cut");
        check(note_revision() == before, "and it is not disturbed");
        strcpy(note, "new");
        note_at = 1;
        check(note_revision() != before, "until the program changes the text");

        vulkui_key(ui, VULKUI_KEY_TAB, VULKUI_SHIFT);
        run(NULL);
        check(note_used && note_typed.key == VULKUI_KEY_TAB &&
                      note_typed.mods == VULKUI_SHIFT,
              "keys");
        vulkui_key(ui, 'S', VULKUI_CTRL);
        run(NULL);
        check(note_save && !note_used, "a shortcut is used only once");
        vulkui_key(ui, 'S', VULKUI_CTRL | VULKUI_SHIFT);
        run(NULL);
        check(!note_save && note_used, "another one is not the same");

        vulkui_set_clipboard(ui, "\xc3\xa7 copied");
        check(strcmp(vulkui_clipboard(ui), "\xc3\xa7 copied") == 0, "copies");
        run(&(VulkUITouch){ .x = 200, .y = 500, .zoom = 1.5f });
        run(&(VulkUITouch){ .x = 5, .y = 500, .zoom = 1.5f });
        run(NULL);
        check(note_zoom == 1.5f, "zoom, only where the fingers are");
        check(vulkui_mono_cell(ui, 100) > vulkui_mono_cell(ui, 50) &&
                      vulkui_mono_cell(ui, 33.3f) ==
                              floorf(vulkui_mono_cell(ui, 33.3f)),
              "cells of whole pixels");
        tap(200, 500);
        tap(200, 500);
        check(vulkui_clicks(ui) >= 2, "two taps");
        frame.time += 1;
        tap(200, 500);
        check(vulkui_clicks(ui) == 1, "one tap, much later");
        tap(500, 1500);
        check(vulkui_editing(ui, &e), "a tap outside does not close it");
        program = draw_gallery;
        run(NULL);
        check(!vulkui_editing(ui, &e), "it is closed when it is not there");
}

static int under, over;
static int pressed_long;
static bool popup, long_press;

static void draw_popup(VulkUI *u)
{
        VulkUIColumn list =
                vulkui_scroll_begin(u, 700, (VulkUIRect){ 0, 0, 400, 800 }, 0);
        VulkUIRect r = { 100, 300, 200, 200 }, all = { 0, 0, 400, 800 };

        vulkui_next(&list, 4000);
        vulkui_scroll_end(u, 700, &list);
        under += vulkui_clicked(u, 701, all);
        if (long_press)
                pressed_long += vulkui_long_pressed(u, 701);
        if (popup && vulkui_popup_begin(u, 702, r)) {
                over += vulkui_clicked(u, 703, r);
                vulkui_popup_end(u);
        }
        m3_scrollbar(u, 704, (VulkUIRect){ 380, 0, 20, 800 }, 700);
}

static void test_popup(void)
{
        program = draw_popup;
        popup = true;
        settle();
        tap(200, 400);
        check(over == 1 && under == 0, "a popup takes what is over it");
        tap(200, 700);
        check(over == 1 && under == 1, "and nothing else");
        run(&(VulkUITouch){ .x = 200, .y = 400, .scroll = 50, .mouse = true });
        check(vulkui_scroll_offset(ui, 700, NULL) == 0, "not even the wheel");
        popup = false;
        run(NULL);
        run(NULL);
        tap(200, 400);
        check(under == 2, "until it is gone");

        run(&(VulkUITouch){ .x = 390, .y = 10, .down = true, .pressed = true });
        run(&(VulkUITouch){ .x = 200, .y = 330, .down = true });
        run(NULL);
        check(fabsf(vulkui_scroll_offset(ui, 700, NULL) - 1600) < 2,
              "a bar moves the list");
        run(&(VulkUITouch){ .x = 200, .y = 900, .released = true });
        run(NULL);
        check(vulkui_scroll_offset(ui, 700, NULL) == 3200, "to the end");

        long_press = true;
        run(&(VulkUITouch){
                .x = 200, .y = 400, .down = true, .pressed = true });
        frame.time += 1;
        run(NULL);
        run(&(VulkUITouch){ .x = 200, .y = 500, .down = true });
        run(&(VulkUITouch){ .x = 200, .y = 600, .released = true });
        run(NULL);
        check(pressed_long == 1 && vulkui_scroll_offset(ui, 700, NULL) == 3200,
              "after a long press the list does not move");
}

static void test_colors(void)
{
        float h, s, v;
        uint32_t c;
        bool same = true;

        for (c = 0; c < 0x1000000; c += 4099) {
                h = s = v = 0;
                vulkui_rgb_to_hsv(c, &h, &s, &v);
                same = same && vulkui_hsv_to_rgb(h, s, v) == c;
        }
        check(same, "RGB to HSV and back");
        check(vulkui_mix(vulkui_rgb(0), vulkui_rgb(0xFFFFFF), 0.5f) ==
                      vulkui_rgb(0x808080),
              "mixes colors");
        check(vulkui_is_light(vulkui_rgb(0xFFEB3B)) &&
                      !vulkui_is_light(vulkui_rgb(0x1A237E)),
              "light and dark colors");
}

/* the clock of the phone is dark or light by what is under it */
static void test_over_light(void *font, size_t size)
{
        VulkUI *u = vulkui_create(&(VulkUIConfig){
                .density = 1, .font = font, .font_size = size });
        VulkUIFrame f = { .width = 400, .height = 800 };
        VulkUITheme day = vulkui_baseline_theme(false);
        VulkUITheme night = vulkui_baseline_theme(true);
        bool light[3];
        int part, i;

        /* the theme for the light, a dialog over it, and without the dialog */
        for (part = 0; part < 3; ++part) {
                for (i = 0; i < 90; ++i) {
                        VulkUIRect r;

                        f.time += 0.016;
                        vulkui_begin(u, &f);
                        vulkui_set_theme(u, &day);
                        if (part == 1 &&
                            m3_modal_begin(u, 1, M3_DIALOG, 300, 200, &r))
                                m3_modal_end(u);
                        vulkui_end(u);
                }
                light[part] = vulkui_is_over_light(u);
        }
        check(light[0] && light[2], "a light theme is light");
        check(!light[1], "and dark behind a dialog");
        vulkui_begin(u, &f);
        vulkui_set_theme(u, &night);
        vulkui_end(u);
        check(!vulkui_is_over_light(u), "a dark theme is dark");
        vulkui_destroy(u);
}

static bool pixel_is(const uint8_t *p, int color, int alpha)
{
        return abs(p[0] - color) < 3 && abs(p[1] - color) < 3 &&
               abs(p[2] - color) < 3 && abs(p[3] - alpha) < 3;
}

/* a window that floats: one half is empty, and then it grows */
static void test_transparent(void *font, size_t size)
{
        VulkUI *u = vulkui_create(
                &(VulkUIConfig){ .font = font, .font_size = size });
        uint32_t w = 0, h = 0, side;
        uint8_t *p;

        check(u && headless_attach_transparent(u, 64, 64), "transparent");
        for (side = 64; u && side <= 96; side += 32) {
                VulkUIFrame f = { .width = (float)side, .height = (float)side };

                if (side > 64) {
                        vulkui_surface_changed(u, side, side);
                        vulkui_present(u);
                }
                vulkui_begin(u, &f);
                vulkui_draw_rect(u, (VulkUIRect){ 0, 0, 16, f.height }, 0,
                                 0xFFFFFFFF);
                vulkui_draw_rect(u, (VulkUIRect){ 16, 0, 16, f.height }, 0,
                                 0x80FFFFFF);
                vulkui_end(u);
                check(vulkui_present(u) == VULKUI_OK, "show it");
                p = vulkui_capture(u, &w, &h);
                check(p && w == side && h == side, "the size that was asked");
                if (p) {
                        const uint8_t *row = p + (size_t)w * (h / 2) * 4;

                        check(pixel_is(row + 8 * 4, 255, 255), "solid");
                        check(pixel_is(row + 24 * 4, 128, 128),
                              "premultiplied");
                        check(pixel_is(row + 48 * 4, 0, 0), "nothing");
                }
                free(p);
        }
        vulkui_destroy(u);
}

static void test_life_cycle(void *font, size_t size)
{
        VulkUIConfig bad = { .font = "not a font at all", .font_size = 18 };
        VulkUIConfig good = { .font = font, .font_size = size };
        VulkUI *other;

        check(!vulkui_create(&bad), "refuses a bad font");
        check(!vulkui_set_density(ui, 2), "no new density while attached");
        other = vulkui_create(&good);
        check(other && headless_attach(other, 300, 200),
              "two at the same time");
        check(vulkui_present(ui) != VULKUI_FAILED &&
                      vulkui_present(other) != VULKUI_FAILED,
              "both draw");
        vulkui_destroy(other);

        vulkui_surface_changed(ui, 0, 0);
        check(vulkui_present(ui) == VULKUI_RETRY &&
                      vulkui_present(ui) == VULKUI_OK,
              "after a new size");
        vulkui_detach(ui);
        vulkui_detach(ui);
        check(vulkui_present(ui) == VULKUI_FAILED, "nothing to draw on");
        check(vulkui_set_density(ui, 1.5f) && vulkui_set_density(ui, 8) &&
                      headless_attach(ui, 1080, 2340),
              "new density and new surface");
        vulkui_destroy(NULL);
}

int main(int argc, char **argv)
{
        VulkUIConfig config = { .density = 2.8125f };
        void *font = argc > 2 ? headless_read_file(argv[1], &config.font_size) :
                                NULL;

        if (!font)
                return 2;
        out_dir = argv[2];
        config.font = font;
        gallery = gallery_start();
        ui = vulkui_create(&config);
        if (!ui || !headless_attach(ui, 1080, 2340)) {
                printf("FAIL %s\n", ui ? vulkui_error(ui) : "font");
                return 1;
        }
        test_gallery();
        test_actions();
        test_inputs();
        test_content();
        test_feedback();
        test_around();
        test_drawing();
        test_text();
        test_own_text();
        test_popup();
        test_colors();
        test_over_light(font, config.font_size);
        test_transparent(font, config.font_size);
        test_life_cycle(font, config.font_size);
        vulkui_destroy(ui);
        free(font);
        return failures != 0;
}
