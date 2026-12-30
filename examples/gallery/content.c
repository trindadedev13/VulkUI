/* SPDX-License-Identifier: GPL-3.0-only */
/* What holds other things, or takes to other places. */
#include <math.h>
#include <stdio.h>

#include "pages.h"

enum {
        PHOTOS = ID_CONTENT,
        TABS,
        TABS_2,
        PAGER,
        LIST_CARD,
        SHAPES,
        TYPE,
        CARD = ID_CONTENT + 100,
        ITEM = ID_CONTENT + 200,
        SWIPE = ID_CONTENT + 300
};

/* soft gradients, to have something to show */
static void make_images(Gallery *g, VulkUI *ui)
{
        enum { SIZE = 64 };
        static uint8_t pixels[SIZE * SIZE * 4];
        int i, x, y;

        for (i = 0; i < GALLERY_IMAGES; ++i) {
                uint32_t a = vulkui_hsv_to_rgb((float)i / GALLERY_IMAGES, 0.55f,
                                               0.95f);
                uint32_t b = vulkui_hsv_to_rgb(
                        fmodf((float)i / GALLERY_IMAGES + 0.2f, 1), 0.7f, 0.6f);

                for (y = 0; y < SIZE; ++y)
                        for (x = 0; x < SIZE; ++x) {
                                uint8_t *p = pixels + (y * SIZE + x) * 4;
                                VulkUIColor c = vulkui_mix(
                                        vulkui_rgb(a), vulkui_rgb(b),
                                        (float)(x + 2 * y) / (3 * SIZE));

                                p[0] = (uint8_t)(c & 0xff);
                                p[1] = (uint8_t)(c >> 8 & 0xff);
                                p[2] = (uint8_t)(c >> 16 & 0xff);
                                p[3] = 0xff;
                        }
                g->images[i] = vulkui_image_create(ui, pixels, SIZE, SIZE);
        }
}

static void photos(Gallery *g, VulkUI *ui, VulkUIColumn *list)
{
        VulkUIRect r = vulkui_next(list, vulkui_dp(ui, 200));
        M3Slides s = m3_carousel(ui, PHOTOS, r, 3 * GALLERY_IMAGES, NULL);

        while (m3_next_slide(ui, &s))
                vulkui_draw_image(ui, g->images[s.i % GALLERY_IMAGES], s.whole,
                                  0);
}

static void cards(VulkUI *ui, VulkUIColumn *list)
{
        static const char *const names[] = { "Filled", "Elevated", "Outlined" };
        VulkUIRect r = vulkui_next(list, vulkui_dp(ui, 96)), one;
        int i;

        for (i = 0; i < 3; ++i) {
                one = vulkui_split(r, i, 3, vulkui_dp(ui, 8));
                m3_card(ui, CARD + (VulkUIID)i, one,
                        &(M3Card){ .style = (M3CardStyle)i });
                vulkui_label(ui, VULKUI_TITLE_SMALL, one, VULKUI_CENTER,
                             vulkui_theme(ui)->on_surface, names[i], false);
        }
}

static void tabs(Gallery *g, VulkUI *ui, VulkUIColumn *list)
{
        static const M3Item items[] = {
                { .label = "Flights", .icon = VULKUI_ICON_FLIGHT },
                { .label = "Trips", .icon = VULKUI_ICON_WORK, .badge = "2" },
                { .label = "Explore", .icon = VULKUI_ICON_EXPLORE }
        };
        static const M3Item names[] = { { .label = "Overview" },
                                        { .label = "Details" },
                                        { .label = "Reviews" } };
        static const char *const texts[] = { "Swipe to see the details",
                                             "Swipe to see the reviews",
                                             "This is the last page" };
        float position = vulkui_pager_position(ui, PAGER);
        M3Tabs first = { .position = &position };
        M3Tabs second = { .secondary = true, .position = &position };
        VulkUIPages pages;
        float h = m3_tabs_height(ui, items, 3, NULL);
        int hit = m3_tabs(ui, TABS, vulkui_next(list, h), items, 3, g->tabs,
                          &first);

        if (hit < 0)
                hit = m3_tabs(ui, TABS_2,
                              vulkui_next(list, m3_tabs_height(ui, names, 3,
                                                               &second)),
                              names, 3, g->tabs, &second);
        else
                vulkui_next(list, m3_tabs_height(ui, names, 3, &second));
        if (hit >= 0)
                g->tabs = hit;

        pages = vulkui_pager(ui, PAGER, vulkui_next(list, vulkui_dp(ui, 96)), 3,
                             &g->tabs);
        while (vulkui_next_page(ui, &pages)) {
                vulkui_draw_rect(ui, pages.area, vulkui_dp(ui, 12),
                                 vulkui_theme(ui)->surface_container);
                vulkui_label(ui, VULKUI_BODY_LARGE, pages.area, VULKUI_CENTER,
                             vulkui_theme(ui)->on_surface, texts[pages.i],
                             false);
        }
}

/* apart from each other by 2 dp; the first one leaves with a swipe */
static void items(Gallery *g, VulkUI *ui, VulkUIColumn *list)
{
        static const char *const names[] = { "Swipe me", "Brunch this weekend",
                                             "Birthday gift" };
        static const char *const texts[] = {
                "To one side or the other", "I'll be in the neighborhood",
                "Have any ideas about what to get?"
        };
        static const char *const avatars[] = { "S", "A", "M" };
        const VulkUITheme *t = vulkui_theme(ui);
        int i, first = g->swiped ? 1 : 0;
        VulkUIColumn c = section_begin(ui, LIST_CARD, list, "List");

        c.gap = vulkui_dp(ui, 2);
        for (i = first; i < 3; ++i) {
                M3ListItem look = { .supporting = texts[i],
                                    .avatar = avatars[i],
                                    .trailing = i ? "3 min" : NULL,
                                    .index = i - first,
                                    .count = 3 - first };
                VulkUIRect r = vulkui_next(
                        &c, m3_list_item_height(ui, c.w, names[i], &look));
                VulkUIRect icon = r;

                if (i == 0) {
                        vulkui_draw_rect(ui, r, vulkui_dp(ui, 16),
                                         t->tertiary_container);
                        icon.x += vulkui_dp(ui, 24);
                        icon.w = vulkui_dp(ui, 24);
                        vulkui_icon(ui, VULKUI_ICON_ARCHIVE, icon,
                                    t->on_tertiary_container);
                        icon.x = r.x + r.w - vulkui_dp(ui, 48);
                        vulkui_icon(ui, VULKUI_ICON_ARCHIVE, icon,
                                    t->on_tertiary_container);
                        if (m3_swipe(ui, SWIPE, &r, NULL) != M3_NO_SWIPE)
                                g->swiped = 1;
                }
                m3_list_item(ui, ITEM + (VulkUIID)i, r, names[i], &look);
        }
        section_end(ui, LIST_CARD, list, &c);
}

static void shapes(VulkUI *ui, VulkUIColumn *list)
{
        const VulkUITheme *t = vulkui_theme(ui);
        const VulkUIColor colors[] = { t->primary, t->secondary, t->tertiary };
        VulkUIColumn c = section_begin(ui, SHAPES, list, "Shapes");
        VulkUIRow row = {
                c.x, c.y, vulkui_dp(ui, 40), vulkui_dp(ui, 8), c.w, 0
        };
        int i;

        for (i = 0; i < VULKUI_SHAPE_COUNT; ++i)
                vulkui_draw_shape(ui, vulkui_next_in_row(&row, row.h),
                                  (VulkUIShape)i, (VulkUIShape)i, 0, 0,
                                  colors[i % 3]);
        c.y = row.y + row.h + c.gap;
        section_end(ui, SHAPES, list, &c);
}

static void type(VulkUI *ui, VulkUIColumn *list)
{
        static const char *const names[] = {
                "Display large",  "Display medium",  "Display small",
                "Headline large", "Headline medium", "Headline small",
                "Title large",    "Title medium",    "Title small",
                "Body large",     "Body medium",     "Body small",
                "Label large",    "Label medium",    "Label small"
        };
        VulkUIColumn c = section_begin(ui, TYPE, list, "Type scale");
        int i;

        for (i = 0; i < 15; ++i) {
                VulkUIFont f = (VulkUIFont)(VULKUI_DISPLAY_LARGE + i);

                vulkui_label(ui, f, vulkui_next(&c, vulkui_line_height(ui, f)),
                             VULKUI_LEFT, vulkui_theme(ui)->on_surface,
                             names[i], false);
        }
        section_end(ui, TYPE, list, &c);
}

void draw_content(Gallery *g, VulkUI *ui, VulkUIColumn *list)
{
        if (g->images[0] == 0)
                make_images(g, ui);
        photos(g, ui, list);
        cards(ui, list);
        tabs(g, ui, list);
        items(g, ui, list);
        shapes(ui, list);
        type(ui, list);
}
