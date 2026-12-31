/* SPDX-License-Identifier: GPL-3.0-only */
/* adaptive_test FONT.ttf OUTPUT_DIR: uses examples/adaptive through touches, twice:
 * the same program has to do the same with both looks. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "form.h"
#include "headless.h"

static VulkUI *ui;
static Form form;
static VulkUIFrame frame = { .width = 1080,
                             .height = 2340,
                             .inset_top = 90,
                             .inset_bottom = 60 };
static const char *out_dir, *look;
static int failures;

static void check(bool ok, const char *what)
{
        printf("%s %s: %s\n", ok ? "ok  " : "FAIL", look, what);
        failures += !ok;
}

static void run(const VulkUITouch *t)
{
        frame.time += 0.016;
        frame.touch = t;
        vulkui_begin(ui, &frame);
        form_draw(&form, ui);
        vulkui_end(ui);
        frame.back = false;
}

static void settle(void)
{
        int i;

        run(NULL);
        for (i = 0; i < 300 && vulkui_is_animating(ui); ++i)
                run(NULL);
        check(i < 300, "the animations end");
}

static void finger(float x, float y, bool pressed, bool released)
{
        run(&(VulkUITouch){ .x = x,
                            .y = y,
                            .down = !released,
                            .pressed = pressed,
                            .released = released });
}

static void tap(float x, float y)
{
        finger(x, y, true, false);
        finger(x, y, false, true);
        settle();
}

static bool shows(const char *text)
{
        float x, y;

        return vulkui_find_text(ui, text, &x, &y);
}

static float tap_text(const char *text)
{
        float x = 0, y = 0;

        if (vulkui_find_text(ui, text, &x, &y))
                tap(x, y);
        else
                check(false, text);
        return y;
}

static void picture(const char *name)
{
        char path[512];
        int i;

        for (i = 0; i < 6;
             ++i) { /* the first glass makes the swapchain again */
                run(NULL);
                if (vulkui_present(ui) == VULKUI_FAILED) {
                        check(false, vulkui_error(ui));
                        exit(1);
                }
        }
        snprintf(path, sizeof path, "%s/adaptive-%s-%s.ppm", out_dir, look,
                 name);
        check(headless_save(ui, path), name);
}

/* scrolls the page until a text is away from the bars; gives where it is */
static bool see(const char *text, float *x, float *y)
{
        VulkUIID list = form_list(form.place);
        float at, limit = 0;

        vulkui_scroll_offset(ui, list, &limit);
        for (at = 0;; at += 300) {
                vulkui_scroll_to(ui, list, at < limit ? at : limit);
                settle();
                if (vulkui_find_text(ui, text, x, y) && *y > 450 && *y < 1980)
                        return true;
                if (at >= limit)
                        break;
        }
        check(false, text);
        return false;
}

static void tap_in_page(const char *text)
{
        float x, y;

        if (see(text, &x, &y))
                tap(x, y);
}

static void top(void)
{
        vulkui_scroll_to(ui, form_list(form.place), 0);
        settle();
}

static void drag(float x, float y, float to_x, float to_y)
{
        int i;

        finger(x, y, true, false);
        for (i = 1; i <= 8; ++i)
                finger(x + (to_x - x) * (float)i / 8,
                       y + (to_y - y) * (float)i / 8, false, false);
        for (i = 0; i < 8; ++i) /* it stops there */
                finger(to_x, to_y, false, false);
        finger(to_x, to_y, false, true);
        settle();
}

static void test_album(void)
{
        float x = 0, y = 0;

        picture("album");
        if (see("Backup", &x, &y)) {
                tap(1080 - 48 - 48 - 80, y);
                check(!form.backup, "the switch");
                /* the slider is the next one in the card */
                drag(540, y + 180, 800, y + 180);
                check(form.quality > 0.65f && form.quality < 0.95f,
                      "the slider");
        }
        tap_in_page("Everywhere");
        check(form.plan == 1, "an option");
        tap_in_page("Name of the album");
        vulkui_edit_insert(ui, "Trip");
        settle();
        check(strcmp(form.name, "Trip") == 0, "the field");
        vulkui_focus(ui, 0);
        tap_in_page("Notes");
        vulkui_edit_insert(ui, "One\nTwo");
        settle();
        check(strcmp(form.notes, "One\nTwo") == 0, "a field with lines");
        picture("lines");
        vulkui_focus(ui, 0);
        tap_in_page("Not now");
        check(!form.saved, "a button that is off");

        tap_in_page("Save");
        check(form.saved == 1 && form.sheet && shows("Saved"), "the sheet");
        picture("sheet");
        tap_text("Done");
        check(!form.sheet && !shows("Saved"), "its button closes it");
        check(form.message && shows("The album was saved"), "the message");
        picture("message");
        tap_text("Undo");
        check(!form.message, "and its action");
        tap_in_page("Save");
        tap(540, 200);
        check(!form.sheet && !shows("Saved"), "a tap outside of the sheet");

        tap_in_page("Erase...");
        check(form.dialog && shows("Erase the album?"), "the alert");
        picture("alert");
        tap_text("Cancel");
        check(!form.dialog && !form.erased, "its first button");
        tap_in_page("Erase...");
        frame.back = true;
        settle();
        check(!form.dialog && !shows("Erase the album?"), "the back button");
        tap_in_page("Erase...");
        tap_text("Erase");
        check(!form.dialog && form.erased, "its second button");
}

static void test_bars(void)
{
        top();
        tap(1080 - 48 - 66, 90 + 12 + 66); /* the last action */
        check(form.menu && shows("Share"), "the menu");
        picture("menu");
        tap(200, 1500);
        check(!form.menu && !shows("Share"), "a tap outside of it");
        tap(1080 - 48 - 66, 90 + 12 + 66);
        tap_text("Erase...");
        check(!form.menu && form.dialog, "one of its items");
        frame.back = true;
        settle();
        tap(1080 - 48 - 66 - 132, 90 + 12 + 66);
        check(form.drawer, "the drawer");
        picture("drawer");
        frame.back = true;
        settle();
        check(!form.drawer, "the back button closes it");
        tap(1080 - 48 - 66 - 132, 90 + 12 + 66);
        tap(200, frame.inset_top + 36 + 84 + 168 * 2);
        check(!form.drawer && form.place == PLACE_SETTINGS, "a place in it");
        tap(48 + 66, 90 + 12 + 66);
        check(form.place == PLACE_ALBUM, "the arrow of the bar");
}

static void test_widgets(void)
{
        float x, y;
        int i;

        tap_text("Widgets");
        check(form.place == PLACE_WIDGETS, "the navigation");
        check(shows("4"), "a badge");
        picture("widgets");
        if (see("Photos", &x, &y)) {
                tap(540, y - 180);
                vulkui_edit_insert(ui, "sea");
                settle();
                check(strcmp(form.search, "sea") == 0, "the search");
                vulkui_focus(ui, 0);
        }
        tap_in_page("Only the best");
        check(!form.check, "the checkbox");
        tap_in_page("By name");
        check(form.radio == 1, "the radio button");
        tap_in_page("Food");
        check(form.chips[0] && form.chips[1], "a chip");
        vulkui_scroll_to(ui, form_list(form.place), 1e6f);
        settle();
        picture("buttons");
        check(vulkui_find_text(ui, "Trips", &x, &y), "the end of the page");
        {
                float was = form.from;
                float group = y + 48 + 36 + 144 + 36 + 24 + 36 + 72;

                y += 48 + 36 + 72; /* the range is under them */
                drag(48 + 984 * form.to, y, 48 + 984 * 0.9f, y);
                check(form.to > 0.8f && form.from == was, "the end of a range");
                drag(48 + 984 * was, y, 48 + 984 * 0.5f, y);
                check(form.from > 0.4f && form.to > 0.8f, "and its start");
                tap(540 + 130, group);
                check(form.clicked == 3, "a group of buttons");
        }
        tap_in_page("All kinds"); /* two of three */
        check(form.chips[0] && form.chips[1] && form.chips[2],
              "a mixed checkbox");
        tap_in_page("All kinds");
        check(!form.chips[0] && !form.chips[1] && !form.chips[2],
              "and when it is complete");
        vulkui_scroll_to(ui, form_list(form.place), 1e6f);
        settle();
        vulkui_find_text(ui, "Share", &x, &y);
        tap(48 + 3 * 180 + 148 * 3 - 60, y);
        check(form.share && shows("Copy the link"), "a split button");
        picture("split");
        tap_text("Copy the link");
        check(!form.share && !shows("Copy the link"), "its menu");
        tap(48 + 180 + 72, y);
        check(form.tip && shows("They are sorted"), "a rich tooltip");
        picture("tip");
        tap_text("Got it");
        check(!form.tip && !shows("They are sorted"), "its button");
        if (see("Loading", &x, &y)) {
                finger(x, y, true, false);
                finger(x, y, false, true);
        }
        check(form.tab == 2, "a tab");
        for (i = 0; i < 40; ++i) /* what turns there never ends */
                run(NULL);
        picture("loading");
        form.tab = 0;
        settle();
        tap_text("New");
        check(form.place == PLACE_ALBUM, "the floating button");
        form.tab = 1;
        tap_text("Widgets");
        picture("days");
        tap_in_page("22");
        check(form.date.year == 2027 && form.date.month == 3 &&
                      form.date.day == 22,
              "a day");
        form.tab = 0;
}

static void test_settings(void)
{
        float x, y, was;

        tap_text("Settings");
        check(form.place == PLACE_SETTINGS, "the last place");
        picture("settings");
        tap_in_page("Search the settings");
        check(form.finding && shows("Language"), "the search opens");
        vulkui_edit_insert(ui, "Blue");
        settle();
        check(shows("Bluetooth") && strcmp(form.find, "Blue") == 0,
              "what it finds");
        picture("search");
        frame.back = true;
        settle();
        check(!form.finding, "the back button closes the search");
        tap_in_page("Blue");
        tap_text("Bluetooth");
        check(!form.finding && !form.bluetooth, "a result");
        if (see("Wi-Fi", &x, &y)) {
                tap(1080 - 48 - 48 - 80, y);
                check(!form.wifi, "a switch in a row");
        }
        tap_in_page("Language");
        check(shows("Spanish"), "what one chooses from");
        picture("select");
        tap_text("Spanish");
        check(form.language == 2 && !shows("Portuguese"), "one of them");

        tap_in_page("Date");
        check(form.ask_date, "the dialog of a date");
        picture("date");
        tap_text("11");
        check(form.date.day == 22, "nothing changes yet");
        tap_text("OK");
        check(!form.ask_date && form.date.day == 11 && form.date.month == 3,
              "its button");
        tap_in_page("Date");
        tap_text("Cancel");
        check(!form.ask_date && form.date.day == 11, "the other one");

        tap_in_page("Time");
        check(form.ask_time, "the dialog of a time");
        picture("time");
        if (vulkui_is_glass(ui)) { /* the wheels: from 9:41 to 11:41 */
                vulkui_find_text(ui, "09", &x, &y);
                x = 540 - 280; /* the first column */
                drag(x, 1100, x, 1100 - 2 * 108);
        }
        tap_text("OK");
        check(!form.ask_time && form.time.minute == 41 &&
                      form.time.hour == (vulkui_is_glass(ui) ? 11 : 9),
              "and its button");

        top();
        was = 380; /* over the title */
        finger(540, was, true, false);
        for (y = was; y < was + 900; y += 60)
                finger(540, y, false, false);
        picture("pull");
        finger(540, y, false, true);
        check(form.refreshing, "pulling the list");
        frame.time += 3;
        settle();
        check(!form.refreshing, "until it is there");

        if (see("Always dark", &x, &y))
                tap(1080 - 48 - 48 - 80, y);
        check(vulkui_theme(ui)->dark, "the dark theme");
        top();
        picture("settings-dark");
        form.place = PLACE_WIDGETS;
        settle();
        picture("widgets-dark");
        form.place = PLACE_ALBUM;
        settle();
        picture("album-dark");
}

/* a tablet: the places are on the left */
static void test_wide(void)
{
        const VulkUIFrame phone = frame;
        float x = 0, y = 0;

        frame.width = 2700;
        frame.height = 1700;
        if (!headless_attach(ui, 2700, 1700)) {
                check(false, "a wide screen");
                return;
        }
        form.appearance = VULKUI_FOLLOW_SYSTEM;
        settle();
        check(vulkui_find_text(ui, "Settings", &x, &y) && x < 700 && y < 700,
              "the places are on the side");
        picture("wide");
        tap(x, y);
        check(form.place == PLACE_SETTINGS, "and they work");
        picture("wide-settings");
        vulkui_find_text(ui, "Widgets", &x, &y);
        tap(x, y);
        picture("wide-widgets");
        tap_text("New");
        check(form.place == PLACE_ALBUM, "the floating button is there too");
        frame = phone;
        headless_attach(ui, 1080, 2340);
        settle();
}

static void test_look(VulkUILook which, const char *name)
{
        look = name;
        form = form_start();
        form.look = which;
        frame.dark = false;
        settle();
        check(vulkui_is_glass(ui) == (which == VULKUI_LOOK_GLASS), "the look");
        test_album();
        test_bars();
        test_widgets();
        test_settings();
        test_wide();
}

static void test_choice(void)
{
        bool apple = false;
        VulkUIColor blue;

#ifdef __APPLE__
        apple = true;
#endif
        look = "choice";
        form = form_start();
        form.place = PLACE_SETTINGS;
        settle();
        check(vulkui_is_glass(ui) == apple, "glass only in the ones of Apple");
        vulkui_begin(ui, &frame);
        vulkui_adaptive(ui, NULL);
        check(vulkui_is_glass(ui) == apple, "and it is the usual one");
        vulkui_adaptive(ui, &(VulkUIAdaptive){ .look = VULKUI_LOOK_GLASS,
                                               .appearance = VULKUI_ALWAYS_DARK,
                                               .accent = 0x34C759 });
        check(vulkui_theme(ui)->dark &&
                      vulkui_theme(ui)->primary == vulkui_rgb(0x34C759) &&
                      glass_theme(ui)->accent == vulkui_rgb(0x34C759),
              "its mode and its color");
        vulkui_adaptive(ui, &(VulkUIAdaptive){ .look = VULKUI_LOOK_GLASS });
        blue = vulkui_theme(ui)->primary;
        vulkui_adaptive(ui, &(VulkUIAdaptive){ .look = VULKUI_LOOK_MATERIAL });
        check(!vulkui_theme(ui)->dark && vulkui_theme(ui)->primary != blue,
              "it can change again");
        vulkui_end(ui);

        settle();
        tap_text("Glass");
        check(form.look == VULKUI_LOOK_GLASS && vulkui_is_glass(ui),
              "from the program");
        tap_text("Material");
        check(form.look == VULKUI_LOOK_MATERIAL && !vulkui_is_glass(ui),
              "and back");
}

int main(int argc, char **argv)
{
        VulkUIConfig config = { .density = 3 };
        void *font;

        if (argc < 3)
                return 2;
        setvbuf(stdout, NULL, _IOLBF, 0);
        font = headless_read_file(argv[1], &config.font_size);
        config.font = font;
        out_dir = argv[2];
        ui = vulkui_create(&config);
        if (!ui || !headless_attach(ui, 1080, 2340)) {
                printf("FAIL %s\n", ui ? vulkui_error(ui) : "vulkui_create");
                return 1;
        }
        test_look(VULKUI_LOOK_MATERIAL, "material");
        test_look(VULKUI_LOOK_GLASS, "glass");
        test_choice();
        vulkui_destroy(ui);
        free(font);
        return failures > 0;
}
