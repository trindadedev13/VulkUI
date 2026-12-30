/* SPDX-License-Identifier: GPL-3.0-only */
/* core_test FONT.ttf OUTPUT_DIR: a program without Material 3. It is only linked
 * to vulkui::vulkui, so it is not even built if the core needs something else. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "headless.h"

#define SIZE 400
#define WHITE 0xFFFFFF
#define BLUE 0x2060C0
#define GREEN 0x208040

enum { ID_BUTTON = 1, ID_NAME, ID_LIST, ID_ROW };

static VulkUI *ui;
static VulkUIFrame frame = { .width = SIZE, .height = SIZE };
static char name[32];
static int taps, failures;

static void check(bool ok, const char *what)
{
        printf("%s %s\n", ok ? "ok  " : "FAIL", what);
        failures += !ok;
}

/* the widget of this program */
static bool button(VulkUIID id, VulkUIRect r, const char *label)
{
        float held = vulkui_spring(ui, id, 0, vulkui_is_held(ui, id) ? 1 : 0,
                                   VULKUI_SPRING_FAST);
        VulkUIColor color =
                vulkui_mix(vulkui_rgb(BLUE), vulkui_rgb(GREEN), held);

        vulkui_draw_shadow(ui, r, 8, 4);
        vulkui_draw_rect(ui, r, 8, color);
        vulkui_text_center(ui, VULKUI_FONT_BUTTON, r, vulkui_rgb(WHITE), label,
                           false);
        return vulkui_clicked(ui, id, r);
}

static void run(const VulkUITouch *t)
{
        VulkUIEditor look = { .font = VULKUI_BODY_LARGE,
                              .color = vulkui_rgb(0),
                              .cursor = vulkui_rgb(BLUE) };
        VulkUIRect list = { 20, 200, 360, 180 };
        VulkUIColumn column;
        int i;

        frame.time += 0.016;
        frame.touch = t;
        vulkui_begin(ui, &frame);
        if (button(ID_BUTTON, (VulkUIRect){ 20, 20, 360, 60 }, "Tap"))
                ++taps;
        vulkui_editor(ui, ID_NAME, (VulkUIRect){ 20, 100, 360, 60 }, name,
                      sizeof name, &look);
        column = vulkui_scroll_begin(ui, ID_LIST, list, 4);
        for (i = 0; i < 10; ++i)
                button(ID_ROW + (VulkUIID)i, vulkui_next(&column, 40), "Row");
        vulkui_scroll_end(ui, ID_LIST, &column);
        vulkui_end(ui);
}

static void tap(float x, float y)
{
        VulkUITouch t = { .x = x, .y = y, .down = true, .pressed = true };

        run(&t);
        t = (VulkUITouch){ .x = x, .y = y, .released = true };
        run(&t);
        run(NULL);
}

/* 0xRRGGBB of a point of the screen */
static uint32_t pixel(const char *path, int x, int y)
{
        unsigned char *file, *p;
        size_t size;
        uint32_t color;
        int i;

        for (i = 0; i < 60 && (i < 6 || vulkui_is_animating(ui)); ++i) {
                run(NULL);
                if (vulkui_present(ui) == VULKUI_FAILED)
                        return 1;
        }
        if (!headless_save(ui, path))
                return 1;
        file = headless_read_file(path, &size);
        if (!file || size < SIZE * SIZE * 3) {
                free(file);
                return 1;
        }
        p = file + size - SIZE * SIZE * 3 + (y * SIZE + x) * 3;
        color = (uint32_t)p[0] << 16 | (uint32_t)p[1] << 8 | p[2];
        free(file);
        return color;
}

int main(int argc, char **argv)
{
        VulkUIConfig config = { .density = 1 };
        VulkUIEditing e;
        char path[512];
        void *font = argc > 2 ? headless_read_file(argv[1], &config.font_size) :
                                NULL;

        if (!font)
                return 2;
        snprintf(path, sizeof path, "%s/core.ppm", argv[2]);
        config.font = font;
        ui = vulkui_create(&config);
        if (!ui || !headless_attach(ui, SIZE, SIZE)) {
                printf("FAIL %s\n", ui ? vulkui_error(ui) : "font");
                return 1;
        }
        check(pixel(path, 3, 396) == WHITE, "it is white behind");
        check(pixel(path, 40, 50) == BLUE, "a rectangle");
        vulkui_set_background(ui, vulkui_rgb(GREEN));
        check(pixel(path, 3, 396) == GREEN, "another background");

        tap(100, 50);
        check(taps == 1, "a tap");
        tap(100, 130);
        check(vulkui_editing(ui, &e), "a tap starts typing");
        vulkui_edit_insert(ui, "Hi");
        run(NULL);
        check(strcmp(name, "Hi") == 0, "what is typed");
        vulkui_destroy(ui);
        free(font);
        return failures != 0;
}
