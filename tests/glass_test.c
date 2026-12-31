/* SPDX-License-Identifier: GPL-3.0-only */
/* glass_test FONT.ttf OUTPUT_DIR: uses examples/glass through touches, and looks
 * at the pixels of the glass. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "demo.h"
#include "headless.h"
#include "internal.h"

static VulkUI *ui;
static Demo demo;
static VulkUIFrame frame = { .width = 1080,
                             .height = 2340,
                             .inset_top = 90,
                             .inset_bottom = 60 };
static const char *out_dir;
static int failures;

static void draw_demo(VulkUI *u)
{
        demo_draw(&demo, u);
}

static void (*program)(VulkUI *) = draw_demo;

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

static void tap_text(const char *text)
{
        float x, y;

        if (vulkui_find_text(ui, text, &x, &y))
                tap(x, y);
        else
                check(false, text);
}

static bool shows(const char *text)
{
        float x, y;

        return vulkui_find_text(ui, text, &x, &y);
}

static void present(void)
{
        int i;

        /* the first one with a glass makes the swapchain again */
        for (i = 0; i < 6; ++i) {
                run(NULL);
                if (vulkui_present(ui) == VULKUI_FAILED) {
                        printf("FAIL %s\n", vulkui_error(ui));
                        exit(1);
                }
        }
}

static void picture(const char *name)
{
        char path[512];

        present();
        snprintf(path, sizeof path, "%s/glass-%s.ppm", out_dir, name);
        check(headless_save(ui, path), name);
}

/* moves from one place to another, and stays there */
static void slide(float x, float y, float to_x, float to_y)
{
        int i;

        finger(x, y, true, false);
        for (i = 1; i <= 20; ++i)
                finger(x + (to_x - x) * (float)i / 20,
                       y + (to_y - y) * (float)i / 20, false, false);
        for (i = 0; i < 40; ++i)
                finger(to_x, to_y, false, false);
}

/* presents while the finger is there */
static void held_picture(const char *name, float x, float y)
{
        char path[512];
        int i;

        for (i = 0; i < 6; ++i) {
                finger(x, y, false, false);
                if (vulkui_present(ui) == VULKUI_FAILED)
                        check(false, vulkui_error(ui));
        }
        snprintf(path, sizeof path, "%s/glass-%s.ppm", out_dir, name);
        check(headless_save(ui, path), name);
}

static void lift(float x, float y)
{
        finger(x, y, false, true);
        settle();
}

/* how much a knob grows after a very short tap, from 0 to 1 */
static float tap_grows(VulkUIID id, float x, float y)
{
        float most = 0;
        size_t k;
        int i;

        finger(x, y, true, false);
        finger(x, y, false, true);
        for (i = 0; i < 300 && vulkui_is_animating(ui); ++i) {
                run(NULL);
                for (k = 0; k < ui->motion_count; ++k)
                        if (ui->motions[k].id == id &&
                            ui->motions[k].part == PART_PRESS)
                                most = fmaxf(most, ui->motions[k].value);
        }
        check(i < 300, "and it stops");
        return most;
}

static bool wifi, mic, account;
static int segment;
static char typed[8];

static void draw_knobs(VulkUI *u)
{
        static const char *const labels[] = { "A", "B", "C" };
        const GlassItem items[] = { { .label = "D" }, { .label = "E" } };
        bool clicked;
        static int tab;
        VulkUIColumn c =
                vulkui_scroll_begin(u, 1, (VulkUIRect){ 0, 0, 1080, 2340 }, 0);

        glass_switch(u, 2, vulkui_next(&c, 200), &wifi);
        glass_segments(u, 3, vulkui_next(&c, 200), labels, 3, &segment);
        glass_field(u, 5, vulkui_next(&c, 150), typed, sizeof typed,
                    &(GlassField){ .end = VULKUI_ICON_MIC,
                                   .end_clicked = &clicked });
        mic |= clicked;
        account |= glass_account(
                u, 6, &c, &(GlassAccount){ .name = "Ada", .text = "More" });
        vulkui_next(&c, 4000);
        vulkui_scroll_end(u, 1, &c);
        glass_tab_bar(u, 4, &(GlassTabBar){ .items = items, .n = 2 }, &tab);
}

/* in a list, that first waits to see if the finger scrolls */
static void test_taps(void)
{
        program = draw_knobs;
        settle();
        check(tap_grows(2, 540, 100) > 0.9f && wifi,
              "a short tap makes the knob of a switch grow");
        check(tap_grows(3, 900, 300) > 0.9f && segment == 2,
              "the one of the segments");
        check(tap_grows(4, 660, 2340 - 60 - 35 * 3) > 0.9f,
              "and the one of the tab bar");
        tap(200, 475);
        check(!mic, "the field is not its microphone");
        tap(1080 - 75, 475);
        check(mic, "the microphone of a field");
        mic = false;
        tap(200, 475);
        vulkui_edit_insert(ui, "a");
        settle();
        check(typed[0] == 'a', "and it can be typed in");
        tap(1080 - 75, 475);
        check(!mic && !typed[0], "with a text it is the button that clears it");
        vulkui_focus(ui, 0);
        tap(540, 700);
        check(account, "the account");
        program = draw_demo;
}

/* ---- the example ---- */

static void test_demo(void)
{
        const float dp = 3;
        const float tabs = 2340 - 60 - 4 * dp - 31 * dp;
        float x, y;

        settle();
        picture("drops");
        demo.x = 60;
        demo.y = 76;
        settle();
        picture("melted");
        demo.x = 0;
        demo.y = 130;

        /* the menu grows from its button */
        tap(21 * dp + 60, 2340 - 60 - 4 * dp - 74 * dp - 25 * dp);
        check(demo.menu && shows("By date"), "the menu opens");
        picture("menu");
        tap_text("By date");
        check(!demo.menu && demo.sorted == 1, "an item closes it");
        check(!shows("By date"), "and it is gone");
        tap(21 * dp + 60, 2340 - 60 - 4 * dp - 74 * dp - 25 * dp);
        tap(540, 300);
        check(!demo.menu, "a tap outside closes it too");

        tap_text("Save");
        check(demo.sheet && shows("New album"), "the sheet opens");
        picture("sheet");
        slide(540, 1700, 540, 2200);
        lift(540, 2200);
        check(!demo.sheet && !shows("New album"), "a finger takes it away");

        /* the lens of the tab bar follows the finger */
        slide(200, tabs, 500, tabs);
        held_picture("lens", 500, tabs);
        lift(500, tabs);
        check(demo.tab == 1, "it chooses where it is lifted");
        picture("controls");

        vulkui_find_text(ui, "Wi-Fi", &x, &y);
        tap(930, y);
        check(!demo.wifi, "a tap turns the switch off");
        slide(890, y, 980, y);
        held_picture("switch", 980, y);
        lift(980, y);
        check(demo.wifi, "a finger takes it to the other side");
        tap_text("Large");
        check(demo.size == 2, "a segment");

        vulkui_find_text(ui, "Volume and light", &x, &y);
        slide(300, y + 126, 700, y + 126);
        held_picture("slider", 700, y + 126);
        lift(700, y + 126);
        check(fabsf(demo.volume - 0.68f) < 0.05f, "the slider");

        tap_text("Alert");
        check(shows("Delete the photo?"), "the alert opens");
        picture("alert");
        tap(540, 200);
        check(demo.alert, "it waits for an answer");
        tap_text("Cancel");
        check(!demo.alert && !shows("Delete the photo?"), "and closes");
        tap_text("Sheet");
        frame.back = true;
        settle();
        check(!demo.sheet, "the back button closes the sheet");

        tap(1080 - 21 * dp - 90, tabs);
        settle();
        vulkui_edit_insert(ui, "glass");
        settle();
        check(strcmp(demo.search, "glass") == 0, "the field");
        vulkui_focus(ui, 0);

        frame.dark = true;
        settle();
        picture("controls-dark");
        demo.tab = 0;
        settle();
        picture("drops-dark");
        demo.menu = true;
        settle();
        picture("menu-dark");
        demo.menu = false;
        demo.tab = 1;
        settle();
        tap_text("Settings");
        slide(540, 1600, 540, 1200);
        lift(540, 1200);
        picture("settings-dark");
        frame.dark = false;
        settle();
        picture("settings");
}

/* ---- the pixels ---- */

static VulkUIGlass glass;
static bool layered, dark_page;

/* black on the left and white on the right, with a glass in the middle */
static void draw_halves(VulkUI *u)
{
        VulkUIRect r = { 400, 1000, 280, 280 };

        vulkui_set_background(u, vulkui_rgb(dark_page ? 0x202020 : 0xFFFFFF));
        vulkui_draw_rect(u, (VulkUIRect){ 0, 0, 540, 2340 }, 0,
                         vulkui_rgb(0x000000));
        vulkui_draw_glass(u, r, 60, &glass);
        if (layered) { /* the second one sees the first */
                vulkui_draw_rect(u, vulkui_inset(r, 60), 0,
                                 vulkui_rgb(0xFF0000));
                vulkui_draw_glass(u, vulkui_inset(r, 80), 20,
                                  &(VulkUIGlass){ .blur = 0 });
        }
}

static void draw_alone(VulkUI *u)
{
        vulkui_draw_glass(u, (VulkUIRect){ 400, 1000, 280, 280 }, 60, &glass);
}

/* a window that shows what is behind it */
static void test_transparent(void)
{
        uint32_t w, h, x = 540, y = 1140;
        uint8_t *all, *p;

        vulkui_detach(ui);
        if (!headless_attach_transparent(ui, 1080, 2340)) {
                check(false, vulkui_error(ui));
                return;
        }
        program = draw_alone;
        glass = (VulkUIGlass){ .blur = 20,
                               .tint = vulkui_with_alpha(vulkui_rgb(0xFF0000),
                                                         0.5f) };
        present();
        all = vulkui_capture(ui, &w, &h);
        check(all != NULL, "a transparent window");
        if (!all)
                return;
        p = all + ((size_t)y * w + x) * 4;
        check(p[3] > 100 && p[3] < 150 && p[0] > 100 && p[0] < 150,
              "the glass over nothing only has its tint");
        check(all[3] == 0, "and there is nothing around it");
        free(all);
}

static int pixel(int x, int y, int channel)
{
        uint32_t w, h;
        uint8_t *all = vulkui_capture(ui, &w, &h);
        int v = all ? all[((size_t)y * w + (size_t)x) * 4 + (size_t)channel] :
                      -1;

        free(all);
        return v;
}

static void test_pixels(void)
{
        int plain;

        program = draw_halves;
        glass = (VulkUIGlass){ .blur = 0 };
        present();
        check(pixel(530, 1140, 0) < 5 && pixel(550, 1140, 0) > 250,
              "without anything it is transparent");
        check(pixel(200, 1140, 0) == 0 && pixel(900, 1140, 0) == 255,
              "what is around stays as it was");

        glass.blur = 40;
        present();
        check(pixel(530, 1140, 0) > 40 && pixel(550, 1140, 0) < 215,
              "it blurs what is behind");
        check(pixel(530, 900, 0) == 0, "but not what is out of it");

        glass = (VulkUIGlass){ .bevel = 140, .refraction = 200 };
        present();
        check(pixel(674, 1140, 0) < 40 && pixel(406, 1140, 0) > 200,
              "the edges bend it");

        glass = (VulkUIGlass){ .tint = vulkui_rgb(0x00FF00) };
        present();
        check(pixel(450, 1140, 1) > 250 && pixel(450, 1140, 0) < 5, "the tint");

        glass = (VulkUIGlass){ .tint = vulkui_with_alpha(vulkui_rgb(0x808080),
                                                         0.5f) };
        present();
        plain = pixel(620, 1140, 0);
        glass.dim = 0.5f;
        present();
        check(plain > 180 && pixel(620, 1140, 0) < plain * 0.7f,
              "it gets darker over something light");
        dark_page = true;
        glass.dim = 0;
        present();
        plain = pixel(620, 1140, 0);
        glass.dim = 0.5f;
        present();
        check(abs(pixel(620, 1140, 0) - plain) < 3, "but not over the dark");
        dark_page = false;

        glass = (VulkUIGlass){ .shadow = 60, .shadow_alpha = 0.5f };
        present();
        check(pixel(700, 1140, 0) < 230 && pixel(900, 1140, 0) == 255,
              "the shadow");

        glass = (VulkUIGlass){ .blur = 0 };
        layered = true;
        present();
        check(pixel(540, 1140, 0) > 250 && pixel(540, 1140, 1) < 5,
              "a glass over another sees what is between them");
        layered = false;

        /* the size of the window changes with a glass on it */
        vulkui_surface_changed(ui, 0, 0);
        present();
        check(pixel(530, 1140, 0) < 5 && pixel(550, 1140, 0) > 250,
              "after another swapchain");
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
        demo = demo_start();
        test_demo();
        test_taps();
        test_pixels();
        test_transparent();
        vulkui_destroy(ui);
        free(font);
        return failures > 0;
}
