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
#define RED 0xC02020
#define BLACK 0x000000

enum { ID_BUTTON = 1, ID_NAME, ID_LIST, ID_ROW };

static VulkUI *ui;
static VulkUIFrame frame = { .width = SIZE, .height = SIZE };
static char name[32];
static int taps, failures;
static VulkUIImage image; /* drawn as it is, and under a color */
static VulkUIColor tint;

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
        vulkui_draw_image(ui, image, (VulkUIRect){ 20, 165, 30, 30 }, 0);
        vulkui_draw_image_tinted(ui, image, (VulkUIRect){ 60, 165, 30, 30 }, 0,
                                 tint);
        vulkui_draw_gradient(ui, (VulkUIRect){ 100, 165, 280, 30 }, 0,
                             (VulkUIColor[4]){ vulkui_rgb(RED), vulkui_rgb(BLUE),
                                               vulkui_rgb(RED),
                                               vulkui_rgb(BLUE) });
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

/* each part of the color, as the GPU may round it */
static bool near(uint32_t a, uint32_t b, int by)
{
        int i;

        for (i = 0; i < 24; i += 8)
                if (abs((int)(a >> i & 255) - (int)(b >> i & 255)) > by)
                        return false;
        return true;
}

/* the next frame of a video, of a single color */
static void update(uint32_t color, uint32_t size)
{
        static uint8_t pixels[64 * 64 * 4];
        uint32_t i;

        for (i = 0; i < size * size; ++i) {
                pixels[i * 4] = (uint8_t)(color >> 16);
                pixels[i * 4 + 1] = (uint8_t)(color >> 8);
                pixels[i * 4 + 2] = (uint8_t)color;
                pixels[i * 4 + 3] = 255;
        }
        image = vulkui_image_update(ui, image, pixels, size, size);
}

static void test_images(const char *path)
{
        VulkUIImage first;
        int i;

        tint = vulkui_rgb(0xFFFFFF);
        update(RED, 64);
        first = image;
        check(image != 0 && pixel(path, 35, 180) == RED, "an image");
        tint = vulkui_with_alpha(vulkui_rgb(0xFFFFFF), 0);
        check(pixel(path, 75, 180) == WHITE, "one that faded");
        tint = vulkui_rgb(BLACK);
        check(pixel(path, 75, 180) == BLACK, "one under a color");
        /* a frame after another, without waiting, with two sizes */
        for (i = 0; i < 12; ++i) {
                update(i % 2 ? BLUE : RED, i < 6 ? 64 : i % 3 ? 32 : 48);
                run(NULL);
                if (vulkui_present(ui) == VULKUI_FAILED)
                        check(false, vulkui_error(ui));
        }
        update(GREEN, 64);
        check(image == first && pixel(path, 35, 180) == GREEN, "a video");
        check(near(pixel(path, 101, 180), RED, 4) &&
                      near(pixel(path, 378, 180), BLUE, 4) &&
                      near(pixel(path, 240, 180),
                           (RED >> 1 & 0x7F7F7F) + (BLUE >> 1 & 0x7F7F7F), 4),
              "a color for each corner");
        vulkui_image_destroy(ui, image);
        image = 0;
        check(pixel(path, 35, 180) == WHITE, "an image that is gone");
}

static void test_keys(void)
{
        vulkui_key(ui, VULKUI_KEY_CHANNEL_UP, 0);
        frame.time += 0.016;
        vulkui_begin(ui, &frame);
        check(vulkui_shortcut(ui, VULKUI_KEY_CHANNEL_UP, 0),
              "a key of a remote control");
        check(!vulkui_shortcut(ui, VULKUI_KEY_CHANNEL_UP, 0), "only once");
        vulkui_end(ui);
        vulkui_key(ui, '5', 0);
        frame.time += 0.016;
        vulkui_begin(ui, &frame);
        check(vulkui_shortcut(ui, '5', 0), "a number, without a field");
        vulkui_end(ui);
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
        test_images(path);
        test_keys();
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
