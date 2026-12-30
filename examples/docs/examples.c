/* SPDX-License-Identifier: GPL-3.0-only */
#include <stdio.h>

#include "docs.h"

#define SEED 0xC8102E /* of the colors */

/* The code of an example starts its ids at 1, as in a program, but here there are
 * many of them in the same page: ids is where the ones of each one start. The
 * name of a macro is not changed again inside of itself, so these call the real
 * functions. */
#define m3_alert(ui, id, ...) m3_alert(ui, ids + (id), __VA_ARGS__)
#define m3_app_bar(ui, id, ...) m3_app_bar(ui, ids + (id), __VA_ARGS__)
#define m3_button(ui, id, ...) m3_button(ui, ids + (id), __VA_ARGS__)
#define m3_button_group(ui, id, ...) m3_button_group(ui, ids + (id), __VA_ARGS__)
#define m3_card(ui, id, ...) m3_card(ui, ids + (id), __VA_ARGS__)
#define m3_carousel(ui, id, ...) m3_carousel(ui, ids + (id), __VA_ARGS__)
#define m3_checkbox(ui, id, ...) m3_checkbox(ui, ids + (id), __VA_ARGS__)
#define m3_chip(ui, id, ...) m3_chip(ui, ids + (id), __VA_ARGS__)
#define m3_chip_width(ui, id, ...) m3_chip_width(ui, ids + (id), __VA_ARGS__)
#define m3_circular_progress(ui, id, ...) \
        m3_circular_progress(ui, ids + (id), __VA_ARGS__)
#define m3_date_picker(ui, id, ...) m3_date_picker(ui, ids + (id), __VA_ARGS__)
#define m3_fab(ui, id, ...) m3_fab(ui, ids + (id), __VA_ARGS__)
#define m3_fab_menu(ui, id, ...) m3_fab_menu(ui, ids + (id), __VA_ARGS__)
#define m3_floating_toolbar(ui, id, ...) \
        m3_floating_toolbar(ui, ids + (id), __VA_ARGS__)
#define m3_icon_button(ui, id, ...) m3_icon_button(ui, ids + (id), __VA_ARGS__)
#define m3_linear_progress(ui, id, ...) \
        m3_linear_progress(ui, ids + (id), __VA_ARGS__)
#define m3_list_item(ui, id, ...) m3_list_item(ui, ids + (id), __VA_ARGS__)
#define m3_loading(ui, id, ...) m3_loading(ui, ids + (id), __VA_ARGS__)
#define m3_menu(ui, id, ...) m3_menu(ui, ids + (id), __VA_ARGS__)
#define m3_navigation_bar(ui, id, ...) \
        m3_navigation_bar(ui, ids + (id), __VA_ARGS__)
#define m3_radio_button(ui, id, ...) \
        m3_radio_button(ui, ids + (id), __VA_ARGS__)
#define m3_range_slider(ui, id, ...) \
        m3_range_slider(ui, ids + (id), __VA_ARGS__)
#define m3_search_begin(ui, id, ...) \
        m3_search_begin(ui, ids + (id), __VA_ARGS__)
#define m3_select(ui, id, ...) m3_select(ui, ids + (id), __VA_ARGS__)
#define m3_slider(ui, id, ...) m3_slider(ui, ids + (id), __VA_ARGS__)
#define m3_snackbar(ui, id, ...) m3_snackbar(ui, ids + (id), __VA_ARGS__)
#define m3_split_button(ui, id, ...) \
        m3_split_button(ui, ids + (id), __VA_ARGS__)
#define m3_switch(ui, id, ...) m3_switch(ui, ids + (id), __VA_ARGS__)
#define m3_tabs(ui, id, ...) m3_tabs(ui, ids + (id), __VA_ARGS__)
#define m3_text_field(ui, id, ...) m3_text_field(ui, ids + (id), __VA_ARGS__)
#define m3_time_dialog(ui, id, ...) m3_time_dialog(ui, ids + (id), __VA_ARGS__)
#define vulkui_pager(ui, id, ...) vulkui_pager(ui, ids + (id), __VA_ARGS__)
#define vulkui_pager_position(ui, id) vulkui_pager_position(ui, ids + (id))

/* page is a column inside of the box, and area all of it */
#define EXAMPLE(name, height)                                     \
        enum { name##_height = height };                          \
        static void example_##name(VulkUI *ui, VulkUIColumn page, \
                                   VulkUIRect area, VulkUIID ids)
#include "examples.h"
#undef EXAMPLE

static const struct {
        void (*draw)(VulkUI *, VulkUIColumn, VulkUIRect, VulkUIID);
        int height; /* dp */
} examples[] = {
#define EXAMPLE_ROW(name) { example_##name, name##_height },
#include "examples_list.h" /* written by content.py */
};

float example_height(const VulkUI *ui, int example)
{
        return vulkui_dp(ui, (float)examples[example].height);
}

void example_draw(App *a, VulkUIRect area, int example)
{
        VulkUI *ui = a->ui;
        float gap = vulkui_dp(ui, 16);
        VulkUIColumn page = { area.x + gap, area.y + gap, area.w - 2 * gap,
                              gap };
        int i;

        for (i = 0; i < VULKUI_STYLE_COUNT; ++i)
                vulkui_set_text_style(ui, (VulkUIFont)i, &a->material[i]);
        examples[example].draw(ui, page, area,
                               ID_EXAMPLE + 100 * (VulkUIID)example);
        for (i = 0; i < VULKUI_STYLE_COUNT; ++i)
                vulkui_set_text_style(ui, (VulkUIFont)i, &a->docs[i]);
}

VulkUITheme example_theme(bool dark)
{
        return vulkui_theme_from_color(dark, SEED, VULKUI_VIBRANT);
}
