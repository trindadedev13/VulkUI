/* SPDX-License-Identifier: GPL-3.0-only */
/* vulkui_pictures FONTS_DIR OUTPUT_DIR: draws what the site shows, without a
 * screen, and writes its colors. FONTS_DIR has Roboto-Regular.ttf, and may have
 * Roboto-Medium.ttf and Roboto-Bold.ttf. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <vulkui/material.h>

#include "gallery.h"
#include "headless.h"

#define DENSITY 2
#define WIDTH 392 /* dp */
#define SEED 0xC8102E /* of the colors of the site */
#define STYLE VULKUI_VIBRANT

/* page is a column inside of the picture, and area all of it */
#define EXAMPLE(name, height)                                             \
        enum { name##_height = height };                                 \
        static void example_##name(VulkUI *ui, VulkUIColumn page,         \
                                   VulkUIRect area)
#include "examples.h"
#undef EXAMPLE

typedef void (*Example)(VulkUI *, VulkUIColumn, VulkUIRect);

static const struct {
        const char *name;
        Example draw;
        int height;
} examples[] = {
#define EXAMPLE_ROW(name) { #name, example_##name, name##_height },
#include "examples_list.h" /* written by CMake */
};

static const char *fonts, *out;
static Example example;
static Gallery gallery;

static void fail(const char *what)
{
        fprintf(stderr, "%s\n", what);
        exit(1);
}

static VulkUIFile font(const char *name)
{
        char path[512];
        VulkUIFile f = { NULL, 0 };

        snprintf(path, sizeof path, "%s/%s", fonts, name);
        f.data = headless_read_file(path, &f.size);
        return f;
}

static void draw(VulkUI *ui, const VulkUIFrame *f)
{
        float gap = vulkui_dp(ui, 16);
        VulkUIRect area = { 0, 0, f->width, f->height };
        VulkUIColumn page = { gap, gap, f->width - 2 * gap, gap };
        VulkUITheme theme;

        if (!example) {
                gallery_draw(&gallery, ui);
                return;
        }
        theme = vulkui_theme_from_color(f->dark, SEED, STYLE);
        vulkui_set_theme(ui, &theme);
        example(ui, page, area);
}

static void picture(const char *name, const char *suffix, int height, bool dark)
{
        VulkUIFile regular = font("Roboto-Regular.ttf");
        VulkUIFile medium = font("Roboto-Medium.ttf");
        VulkUIFile bold = font("Roboto-Bold.ttf");
        VulkUI *ui = vulkui_create(&(VulkUIConfig){ .font = regular.data,
                                                    .font_size = regular.size,
                                                    .medium = medium,
                                                    .bold = bold,
                                                    .density = DENSITY });
        VulkUIFrame f = { .width = WIDTH * DENSITY,
                          .height = (float)(height * DENSITY),
                          .dark = dark };
        char path[512];
        int i;

        if (!ui)
                fail("The font is missing");
        if (!headless_attach(ui, (uint32_t)f.width, (uint32_t)f.height))
                fail(vulkui_error(ui));
        /* long enough for what opens, and less than a snackbar stays */
        for (i = 0; i < 100; ++i) {
                f.time += 0.016;
                vulkui_begin(ui, &f);
                draw(ui, &f);
                vulkui_end(ui);
        }
        /* through all the images of the swapchain */
        for (i = 0; i < 6; ++i)
                if (vulkui_present(ui) == VULKUI_FAILED)
                        fail(vulkui_error(ui));
        snprintf(path, sizeof path, "%s/%s%s.ppm", out, name, suffix);
        if (!headless_save(ui, path))
                fail(path);
        vulkui_detach(ui);
        vulkui_destroy(ui);
        free((void *)regular.data);
        free((void *)medium.data);
        free((void *)bold.data);
}

/* the pages of the gallery, each one with its colors */
static void phones(void)
{
        static const struct {
                GalleryPage page;
                uint32_t color;
                bool dark;
                GalleryModal showing;
        } looks[] = { { PAGE_ACTIONS, SEED, false, NOTHING },
                      { PAGE_INPUTS, 0x2E7D32, true, NOTHING },
                      { PAGE_CONTENT, 0xB8860B, false, NOTHING },
                      { PAGE_INPUTS, 0x3F6FE0, true, TIME },
                      { PAGE_FEEDBACK, 0x00838F, false, NOTHING } };
        char name[16];
        int i;

        example = NULL;
        for (i = 0; i < 5; ++i) {
                gallery = gallery_start();
                gallery.page = looks[i].page;
                gallery.showing = looks[i].showing;
                gallery.fab_menu = i == 0;
                gallery.snackbar = i == 4;
                gallery.follow_system = false;
                gallery.dark = looks[i].dark;
                gallery.variant = STYLE;
                vulkui_color_picker_set(&gallery.picker, looks[i].color);
                snprintf(name, sizeof name, "phone%d", i);
                picture(name, "", 800, looks[i].dark);
        }
}

static void write_color(FILE *f, const char *name, VulkUIColor c)
{
        fprintf(f, "--%s:#%02x%02x%02x;", name, (unsigned)(c & 255),
                (unsigned)(c >> 8 & 255), (unsigned)(c >> 16 & 255));
}

static void colors_of(FILE *f, bool dark)
{
        VulkUITheme t = vulkui_theme_from_color(dark, SEED, STYLE);

#define COLOR(role) write_color(f, #role, t.role)
        COLOR(background);
        COLOR(on_background);
        COLOR(primary);
        COLOR(on_primary);
        COLOR(primary_container);
        COLOR(on_primary_container);
        COLOR(secondary);
        COLOR(secondary_container);
        COLOR(on_secondary_container);
        COLOR(tertiary);
        COLOR(on_surface_variant);
        COLOR(surface_container_low);
        COLOR(surface_container);
        COLOR(surface_container_high);
        COLOR(outline);
        COLOR(outline_variant);
#undef COLOR
}

static void write_theme(void)
{
        char path[512];
        FILE *f;

        snprintf(path, sizeof path, "%s/theme.css", out);
        f = fopen(path, "w");
        if (!f)
                fail(path);
        fprintf(f, ":root{color-scheme:light dark;");
        colors_of(f, false);
        fprintf(f, "}\n@media(prefers-color-scheme:dark){:root{");
        colors_of(f, true);
        fprintf(f, "}}\n");
        fclose(f);
}

int main(int argc, char **argv)
{
        size_t i;

        if (argc != 3)
                fail("usage: vulkui_pictures FONTS_DIR OUTPUT_DIR");
        fonts = argv[1];
        out = argv[2];
        write_theme();
        phones();
        for (i = 0; i < sizeof examples / sizeof *examples; ++i) {
                example = examples[i].draw;
                picture(examples[i].name, "", examples[i].height, false);
                picture(examples[i].name, "_dark", examples[i].height, true);
        }
        return 0;
}
