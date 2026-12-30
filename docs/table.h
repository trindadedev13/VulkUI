/* SPDX-License-Identifier: GPL-3.0-only */
/* The examples of examples.h, one after the other, for pictures.c and live.c. */
#ifndef DOCS_TABLE_H
#define DOCS_TABLE_H

#include <stdio.h>

#include <vulkui/material.h>

#define SEED 0xC8102E /* of the colors of the site */
#define STYLE VULKUI_VIBRANT

/* page is a column inside of the picture, and area all of it */
#define EXAMPLE(name, height)                                             \
        enum { name##_height = height };                                 \
        static void example_##name(VulkUI *ui, VulkUIColumn page,         \
                                   VulkUIRect area)
#include "examples.h"
#undef EXAMPLE

typedef struct Example {
        const char *name;
        void (*draw)(VulkUI *, VulkUIColumn, VulkUIRect);
        int height; /* dp */
} Example;

static const Example examples[] = {
#define EXAMPLE_ROW(name) { #name, example_##name, name##_height },
#include "examples_list.h" /* written by CMake */
};

static void draw_example(VulkUI *ui, const VulkUIFrame *f, const Example *e)
{
        float gap = vulkui_dp(ui, 16);
        VulkUITheme theme = vulkui_theme_from_color(f->dark, SEED, STYLE);

        vulkui_set_theme(ui, &theme);
        e->draw(ui, (VulkUIColumn){ gap, gap, f->width - 2 * gap, gap },
                (VulkUIRect){ 0, 0, f->width, f->height });
}

#endif
