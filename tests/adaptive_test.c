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

static void test_look(VulkUILook which, const char *name)
{
        float x = 0, y = 0;

        look = name;
        form = (Form){ .look = which, .quality = 0.5f };
        frame.dark = false;
        settle();
        check(vulkui_is_glass(ui) == (which == VULKUI_LOOK_GLASS), "the look");
        picture("form");

        vulkui_find_text(ui, "Backup", &x, &y);
        tap(1080 - 48 - 48 - 80, y);
        check(form.backup, "the switch");
        /* the slider is the next one in the card */
        finger(540, y + 180, true, false);
        finger(700, y + 180, false, false);
        finger(800, y + 180, false, false);
        finger(800, y + 180, false, true);
        settle();
        check(form.quality > 0.65f && form.quality < 0.95f, "the slider");
        tap_text("Everywhere");
        check(form.plan == 1, "an option");
        tap(540, y - 180);
        vulkui_edit_insert(ui, "Trip");
        settle();
        check(strcmp(form.name, "Trip") == 0, "the field");
        vulkui_focus(ui, 0);
        settle();
        tap_text("Not now");

        tap_text("Save");
        check(form.saved == 1 && form.sheet && shows("Saved"), "the sheet");
        picture("sheet");
        tap_text("Done");
        check(!form.sheet && !shows("Saved"), "its button closes it");
        tap_text("Save");
        tap(540, 200);
        check(!form.sheet && !shows("Saved"), "and a tap outside");

        tap_text("Erase...");
        check(form.dialog && shows("Erase the album?"), "the dialog");
        picture("dialog");
        tap_text("Cancel");
        check(!form.dialog && !form.erased, "the first button");
        tap_text("Erase...");
        frame.back = true;
        settle();
        check(!form.dialog && !shows("Erase the album?"), "the back button");
        tap_text("Erase...");
        tap(540, 200);
        check(!form.dialog && !shows("Erase the album?"), "a tap outside");
        tap_text("Erase...");
        /* the button of the page has another text */
        vulkui_find_text(ui, "Cancel", &x, &y);
        tap(1080 - x, y);
        check(!form.dialog && form.erased, "the second button");

        frame.dark = true;
        settle();
        check(vulkui_theme(ui)->dark, "the dark theme");
        picture("dark");
        frame.dark = false;
        settle();
}

static void test_choice(void)
{
        bool apple = false;
        VulkUIColor blue;

#ifdef __APPLE__
        apple = true;
#endif
        look = "choice";
        form = (Form){ .look = VULKUI_LOOK_SYSTEM };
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
