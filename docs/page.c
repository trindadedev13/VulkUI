/* SPDX-License-Identifier: GPL-3.0-only */
/* A page: its blocks, one under the other, and what is in it at the side.
 *
 * First they are measured, what is only done again if the width changes. Then,
 * in each frame, only the ones that are seen are drawn. */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "docs.h"

static bool has_side(const VulkUI *ui)
{
        return vulkui_current_frame(ui)->width > vulkui_dp(ui, 860);
}

float side_of(const VulkUI *ui)
{
        return fmaxf(vulkui_current_frame(ui)->width * 0.03f,
                     vulkui_dp(ui, 16));
}

/* ---- the blocks ---- */

static float min_width(const VulkUI *ui, float width, float dp)
{
        return fminf(width, vulkui_dp(ui, dp));
}

float draw_row(App *a, const Block *rows, int n, int i, VulkUIRect r, bool draw,
               int *link)
{
        VulkUI *ui = a->ui;
        const VulkUITheme *t = vulkui_theme(ui);
        VulkUIID id = ID_BLOCK + 10000 * (VulkUIID)(rows + i - docs_blocks);
        float pad = vulkui_dp(ui, 10), gap = vulkui_dp(ui, 16), column = 0;
        float left, right;
        int k;

        /* the first column is as wide as its longest text, within limits */
        for (k = 0; k < n; ++k)
                column = fmaxf(column, rich_width(ui, FONT_TEXT, rows[k].text));
        column = fminf(fmaxf(column + gap, r.w * 0.3f), r.w * 0.45f);

        left = rich_text(ui, id, FONT_TEXT, r.x, r.y + pad, column - gap,
                         t->on_background, rows[i].text, draw, link);
        right = rich_text(ui, id + 5000, FONT_TEXT, r.x + column, r.y + pad,
                          r.w - column, t->on_background, rows[i].more, draw,
                          link);
        r.h = vulkui_dp(ui, 1);
        r.y += fmaxf(left, right) + 2 * pad;
        if (draw)
                vulkui_draw_rect(ui, r, 0, t->outline_variant);
        return fmaxf(left, right) + 2 * pad + r.h;
}

static float tabs(App *a, VulkUIRect r, bool draw)
{
        static const char *const names[] = {
                "Core", "Material 3", "App", "Vulkan", "WebGPU", "Surface"
        };
        const int first = docs_places[a->place].page;
        VulkUIRow row = { r.x - vulkui_dp(a->ui, 14), r.y, vulkui_dp(a->ui, 40),
                          vulkui_dp(a->ui, 4), r.w + vulkui_dp(a->ui, 14), 0 };
        int page, i = 0;

        for (page = 0; i < 6; ++page) {
                const Page *p = &docs_pages[page];
                VulkUIID id = ID_HEADER + (VulkUIID)i;
                VulkUIRect at = { 0 };
                bool clicked = false;

                if (p->tab != TAB_REFERENCE)
                        continue;
                at = vulkui_next_in_row(&row,
                                        pill(a, id, at, names[i], false, NULL));
                if (draw)
                        pill(a, id, at, names[i], page == first, &clicked);
                if (clicked)
                        go_to(a, p->address);
                ++i;
        }
        return row.y + row.h - r.y;
}

/* the other programs of the site */
static float demos(App *a, VulkUIRect r, bool draw)
{
        static const struct {
                const char *name, *about, *address;
                int picture;
        } all[] = { { "The gallery", "All the components.", "examples/gallery/", 0 },
                    { "More windows", "A bubble and a window over the page.",
                      "examples/floating/", 5 },
                    { "Liquid Glass", "The look of iOS 26, in any system.",
                      "examples/glass/", 6 },
                    { "Adaptive", "One program with the look of each system.",
                      "examples/adaptive/", 7 } };
        VulkUI *ui = a->ui;
        const VulkUITheme *t = vulkui_theme(ui);
        VulkUIRow row = { r.x, r.y, 0, vulkui_dp(ui, 32), r.w, 0 };
        float w = min_width(ui, r.w, 392), h = w * 800 / 392;
        int i;

        row.h = h + vulkui_dp(ui, 64);
        for (i = 0; i < (int)(sizeof all / sizeof *all); ++i) {
                VulkUIRect at = vulkui_next_in_row(&row, w), run, line = at;
                VulkUIID id = ID_BUTTON + (VulkUIID)i;
                float radius = vulkui_dp(ui, 28);

                if (!draw)
                        continue;
                at.h = h;
                vulkui_draw_image(ui, picture(a, all[i].picture), at, radius);
                vulkui_draw_rect(ui, at, radius,
                                 vulkui_with_alpha(vulkui_rgb(0), 0.28f));
                vulkui_draw_outline(ui, at, radius, vulkui_dp(ui, 1),
                                    t->outline_variant);
                run = vulkui_middle(at,
                                    vulkui_text_width(ui, FONT_BUTTON,
                                                      "Run it here") +
                                            vulkui_dp(ui, 52),
                                    vulkui_dp(ui, 52));
                vulkui_draw_rect(ui, run, run.h / 2, t->primary);
                vulkui_draw_state(ui, id, run, run.h / 2, t->on_primary);
                vulkui_text_center(ui, FONT_BUTTON, run, t->on_primary,
                                   "Run it here", false);
                if (vulkui_clicked(ui, id, run))
                        go_to(a, all[i].address);
                line.y += h + vulkui_dp(ui, 12);
                line.h = vulkui_dp(ui, 26);
                vulkui_label(ui, FONT_TEXT, line, VULKUI_LEFT, t->on_background,
                             all[i].name, true);
                line.y += line.h;
                vulkui_label(ui, FONT_TEXT, line, VULKUI_LEFT, t->on_background,
                             all[i].about, false);
        }
        return row.y + row.h - r.y;
}

/* where the table of a row starts, and how many it has */
static const Block *table(const Block *b, int *n)
{
        const Block *first = b, *end = docs_blocks + docs_block_count;

        while (first > docs_blocks && first[-1].kind == BLOCK_ROW)
                --first;
        for (*n = 0; first + *n < end && first[*n].kind == BLOCK_ROW; ++*n)
                ;
        return first;
}

/* One block, at the top of r. Returns its height; only draws it if asked. */
static float block(App *a, const Block *b, VulkUIRect r, bool draw, int *link)
{
        VulkUI *ui = a->ui;
        const VulkUITheme *t = vulkui_theme(ui);
        VulkUIID id = ID_BLOCK + 10000 * (VulkUIID)(b - docs_blocks);
        VulkUIColor color = t->on_background;
        VulkUIFont font = FONT_TEXT;
        float indent = vulkui_dp(ui, 22), radius = vulkui_dp(ui, 20);
        const Block *rows;
        int n;

        switch (b->kind) {
        case BLOCK_TITLE:
                font = FONT_TITLE;
                break;
        case BLOCK_SECTION:
                font = FONT_SECTION;
                break;
        case BLOCK_HEADING:
                font = FONT_HEADING;
                break;
        case BLOCK_SMALL:
                color = t->on_surface_variant;
                break;
        case BLOCK_ITEM:
                if (draw)
                        vulkui_draw_circle(ui, r.x + vulkui_dp(ui, 8),
                                           r.y + vulkui_dp(ui, 13),
                                           vulkui_dp_exact(ui, 2.5f), color);
                r.x += indent;
                r.w -= indent;
                break;
        case BLOCK_CODE:
                r.h = rich_code_height(ui, r.w, b->text);
                if (draw && rich_code(ui, id, r, b->text, link))
                        copy_text(a, b->text, "The code");
                return r.h;
        case BLOCK_ROW:
                rows = table(b, &n);
                return draw_row(a, rows, n, (int)(b - rows), r, draw, link);
        case BLOCK_SPLIT:
                if (!b->text[0])
                        return 0;
                r.h = vulkui_dp(ui, 1);
                if (draw)
                        vulkui_draw_rect(ui, r, 0, t->outline_variant);
                return r.h;
        case BLOCK_EXAMPLE:
                r.w = min_width(ui, r.w, 392);
                r.h = example_height(ui, b->number);
                if (!draw)
                        return r.h;
                vulkui_push_round_clip(ui, r, radius);
                example_draw(a, r, b->number);
                vulkui_pop_clip(ui);
                vulkui_draw_outline(ui, r, radius, vulkui_dp(ui, 1),
                                    t->outline_variant);
                return r.h;
        case BLOCK_TABS:
                return tabs(a, r, draw);
        case BLOCK_DEMOS:
                return demos(a, r, draw);
        case BLOCK_ICONS:
                return draw_icons(a, r, draw);
        case BLOCK_TEXT:
                break;
        }
        /* longer lines are hard to read */
        if (font == FONT_TEXT)
                r.w = min_width(ui, r.w, 625);
        return rich_text(ui, id, font, r.x, r.y, r.w, color, b->text, draw,
                         link);
}

static float space_between(const App *a, const Block *up, const Block *down)
{
        bool reference = docs_pages[a->laid_out].tab == TAB_REFERENCE;
        float dp = 14;

        if (down->kind == BLOCK_SECTION)
                dp = up->kind == BLOCK_TITLE ? 24 : 56;
        else if (down->kind == BLOCK_SPLIT)
                dp = down->text[0] ? 28 : 0;
        else if (up->kind == BLOCK_SPLIT)
                dp = up->text[0] ? 28 : 16;
        else if (up->kind == BLOCK_TITLE)
                dp = 16;
        else if (up->kind == BLOCK_SECTION)
                dp = 12;
        else if (up->kind == BLOCK_HEADING)
                dp = 8;
        else if (down->kind == BLOCK_HEADING)
                dp = 32;
        else if (down->kind == BLOCK_ROW && up->kind == BLOCK_ROW)
                dp = 0;
        else if (down->kind == BLOCK_ITEM && up->kind == BLOCK_ITEM)
                dp = 6;
        else if (up->kind == BLOCK_CODE) /* the next thing of a header */
                dp = reference ? 34 : 18;
        else if (up->kind == BLOCK_TABS)
                dp = 20;
        return vulkui_dp(a->ui, dp);
}

static void lay_out(App *a, int page, float width)
{
        VulkUI *ui = a->ui;
        const Page *p = &docs_pages[page];
        bool two = a->wide > vulkui_dp(ui, 1100), split = false;
        float left = vulkui_dp(ui, 392), gap = vulkui_dp(ui, 28), y = 0;
        float top = 0, bottom = 0; /* of what is on the right */
        int i, link = 0;

        a->laid_out = page;
        a->width = width;
        for (i = p->first; i < p->first + p->n; ++i) {
                const Block *b = &docs_blocks[i];
                VulkUIRect *r = &a->spots[i];

                if (b->kind == BLOCK_SPLIT || b->kind == BLOCK_SECTION) {
                        y = fmaxf(y, bottom);
                        split = false;
                }
                if (i > p->first)
                        y += space_between(a, b - 1, b);
                *r = (VulkUIRect){ 0, y, split ? left : width, 0 };
                if (split && b->kind == BLOCK_CODE)
                        *r = (VulkUIRect){ left + gap, top, width - left - gap,
                                           0 };
                r->h = block(a, b, *r, false, &link);
                if (split && b->kind == BLOCK_CODE)
                        bottom = top + r->h;
                else
                        y += r->h;
                if (b->kind == BLOCK_SPLIT) {
                        split = two;
                        top = y + vulkui_dp(ui, b->text[0] ? 28 : 16);
                }
        }
        a->height = fmaxf(y, bottom);
}

/* a line around what was looked for by its name */
static void mark(App *a, int first, float x, float y)
{
        VulkUI *ui = a->ui;
        const Page *p = &docs_pages[docs_places[a->place].page];
        VulkUIRect r = a->spots[first];
        int i = first;

        while (docs_blocks[i].kind != BLOCK_CODE && i + 1 < p->first + p->n)
                ++i;
        r.w = a->width;
        r.h = a->spots[i].y + a->spots[i].h - r.y;
        r.x += x;
        r.y += y;
        vulkui_draw_outline(ui, vulkui_inset(r, -vulkui_dp(ui, 10)),
                            vulkui_dp(ui, 20), vulkui_dp(ui, 2),
                            vulkui_theme(ui)->primary);
}

/* ---- what is in the page ---- */

static bool has_sections(int page)
{
        int i;

        for (i = 0; i < docs_section_count; ++i)
                if (docs_sections[i].page == page)
                        return true;
        return false;
}

/* Returns where the one being read is, if it is shown. */
static VulkUIRect side_links(App *a, int page, VulkUIColumn *list, float row,
                             bool highlight)
{
        VulkUI *ui = a->ui;
        const VulkUITheme *t = vulkui_theme(ui);
        float pad = vulkui_dp(ui, 12), line = vulkui_line_height(ui, FONT_SIDE);
        VulkUIRect now = { 0 };
        int i;

        for (i = 0; i < docs_section_count; ++i) {
                const Section *s = &docs_sections[i];
                VulkUIID id = ID_SECTION + (VulkUIID)i;
                float x = pad + (s->inside ? vulkui_dp(ui, 14) : 0), h;
                bool on = highlight && i == a->section;
                VulkUIColor color = on ? t->on_secondary_container :
                                         t->on_surface_variant;
                VulkUIRect r;

                if (s->page != page)
                        continue;
                h = vulkui_paragraph_height(ui, FONT_SIDE, list->w - x - pad,
                                            s->title);
                r = vulkui_next(list, h + row - line);
                if (on) {
                        now = r;
                        vulkui_draw_rect(ui, r, vulkui_dp(ui, 14),
                                         t->secondary_container);
                }
                vulkui_draw_state(ui, id, r, vulkui_dp(ui, 14), color);
                vulkui_paragraph(ui, FONT_SIDE, r.x + x, r.y + (row - line) / 2,
                                 r.w - x - pad, color, s->title);
                if (vulkui_clicked(ui, id, r))
                        go_to(a, s->address);
        }
        return now;
}

/* the list at the side, that goes along with what is read */
static void draw_side(App *a, int page, VulkUIRect r)
{
        VulkUI *ui = a->ui;
        VulkUIID id = ID_SIDE + (VulkUIID)page;
        float row = vulkui_dp(ui, 33);
        VulkUIColumn list = vulkui_scroll_begin(ui, id, r, 0);
        VulkUIRect now = side_links(a, page, &list, row, true);

        vulkui_scroll_end(ui, id, &list);
        if (a->section == a->shown_section && a->wait == 0)
                return;
        a->shown_section = a->section;
        if (now.y < r.y || now.y + now.h > r.y + r.h) {
                float to = vulkui_scroll_offset(ui, id, NULL) + now.y - r.y -
                           r.h / 3;

                vulkui_scroll_to(ui, id, fmaxf(to, 0));
                vulkui_animate(ui);
        }
}

/* the same in a phone: a box that opens. Returns its height. */
static float draw_contents(App *a, int page, VulkUIRect r)
{
        VulkUI *ui = a->ui;
        const VulkUITheme *t = vulkui_theme(ui);
        float closed = vulkui_dp(ui, 54), pad = vulkui_dp(ui, 10), h = closed;
        float row = vulkui_dp(ui, 41);
        VulkUIColumn list = { r.x + pad, r.y + closed, r.w - 2 * pad, 0 };
        VulkUIRect title = { r.x, r.y, r.w, closed }, icon = title;
        int i;

        if (a->contents) {
                for (i = 0; i < docs_section_count; ++i)
                        if (docs_sections[i].page == page)
                                h += row;
                h += pad;
        }
        r.h = h;
        vulkui_draw_rect(ui, r, vulkui_dp(ui, 16), t->surface_container_low);
        vulkui_draw_state(ui, ID_CONTENTS, title, vulkui_dp(ui, 16),
                          t->on_background);
        title.x += vulkui_dp(ui, 18);
        vulkui_label(ui, FONT_BUTTON, title, VULKUI_LEFT, t->on_background,
                     "On this page", false);
        icon.x += icon.w - vulkui_dp(ui, 42);
        icon.w = vulkui_dp(ui, 24);
        vulkui_icon(ui,
                    a->contents ? VULKUI_ICON_KEYBOARD_ARROW_UP :
                                  VULKUI_ICON_KEYBOARD_ARROW_DOWN,
                    icon, t->on_surface_variant);
        title.x = r.x;
        if (vulkui_clicked(ui, ID_CONTENTS, title)) {
                a->contents = !a->contents;
                vulkui_animate(ui);
        }
        if (h > closed)
                side_links(a, page, &list, row, false);
        return h;
}

/* ---- all of it ---- */

static float draw_footer(App *a, float y)
{
        static const char text[] =
                "VulkUI, under the \0041;GPLv3\005. \0042;Source code\005. This "
                "site is made from the README, the headers and the examples of "
                "the repository, and it is a program that uses it.";
        VulkUI *ui = a->ui;
        const VulkUITheme *t = vulkui_theme(ui);
        const float width = vulkui_current_frame(ui)->width;
        float side = fmaxf(width * 0.04f, vulkui_dp(ui, 16));
        float pad = vulkui_dp(ui, 28);
        int link = 0;

        vulkui_draw_rect(ui, (VulkUIRect){ 0, y, width, vulkui_dp(ui, 1) }, 0,
                         t->outline_variant);
        y += pad;
        y += rich_text(ui, ID_FOOTER, FONT_SIDE, side, y,
                       min_width(ui, width - 2 * side, 625),
                       t->on_surface_variant, text, true, &link);
        if (link == 1)
                go_to(a, "https://github.com/trindadedev13/VulkUI/blob/main/"
                         "LICENSE");
        if (link == 2)
                go_to(a, "https://github.com/trindadedev13/VulkUI");
        return y + pad;
}

/* the last one with its title over the first part of the window */
static void find_section(App *a, int page, float y, float line)
{
        int i, now = -1;

        for (i = 0; i < docs_section_count; ++i) {
                const Section *s = &docs_sections[i];

                if (s->page != page)
                        continue;
                if (now < 0 ||
                    y + a->spots[docs_pages[page].first + s->block].y <= line)
                        now = i;
        }
        a->section = now;
}

void draw_page(App *a, VulkUIRect area)
{
        VulkUI *ui = a->ui;
        const VulkUIFrame *f = vulkui_current_frame(ui);
        const Place *place = &docs_places[a->place];
        const Page *p = &docs_pages[place->page];
        VulkUIID id = ID_PAGE + (VulkUIID)place->page;
        bool side = has_side(ui) && has_sections(place->page);
        VulkUIRect in = area, list_at = { 0 };
        VulkUIColumn list;
        int i, link = 0;
        float y, start;

        if (f->width != a->wide) {
                a->wide = f->width;
                a->laid_out = -1;
        }
        list = vulkui_scroll_begin(ui, id, area, 0);
        y = list.y;
        if (p->tab == TAB_HOME) {
                y = draw_home(a, area, y);
        } else {
                float gap = fminf(fmaxf(f->width * 0.04f, vulkui_dp(ui, 24)),
                                  vulkui_dp(ui, 64));

                in.x = side_of(ui);
                if (f->width > vulkui_dp(ui, 1280))
                        in.x += (f->width - vulkui_dp(ui, 1280)) / 2;
                in.w = f->width - 2 * in.x;
                y += vulkui_dp(ui, has_side(ui) ? 36 : 20);
                if (side) {
                        list_at = in;
                        list_at.y = area.y + vulkui_dp(ui, 36);
                        list_at.w = vulkui_dp(ui, 240);
                        list_at.h = area.h - vulkui_dp(ui, 46);
                        in.x += list_at.w + gap;
                        in.w -= list_at.w + gap;
                } else if (has_sections(place->page)) {
                        in.y = y;
                        y += draw_contents(a, place->page, in) +
                             vulkui_dp(ui, 28);
                }
                if (a->laid_out != place->page || in.w != a->width)
                        lay_out(a, place->page, in.w);
                for (i = p->first; i < p->first + p->n; ++i) {
                        VulkUIRect r = a->spots[i];

                        r.x += in.x;
                        r.y += y;
                        if (r.y + r.h > area.y && r.y < f->height)
                                block(a, &docs_blocks[i], r, true, &link);
                }
                /* it is a name, and not a section */
                if (place->block > 0 && !strchr(place->address, '/'))
                        mark(a, p->first + place->block, in.x, y);
                find_section(a, place->page, y, area.y + vulkui_dp(ui, 120));
        }
        start = y - list.y; /* of the blocks, if it was not scrolled */
        if (p->tab != TAB_HOME)
                y += a->height + vulkui_dp(ui, 64);
        y = draw_footer(a, y);
        list.y = y + f->inset_bottom;
        vulkui_scroll_end(ui, id, &list);
        if (side)
                draw_side(a, place->page, list_at);

        /* the list has no size before its first frame */
        if (a->wait > 0 && place == &docs_places[a->place]) {
                float to = a->offset;

                if (to < 0)
                        to = place->block > 0 ?
                                     start - vulkui_dp(ui, 20) +
                                             a->spots[p->first + place->block]
                                                     .y :
                                     0;
                vulkui_scroll_to(ui, id, to);
                --a->wait;
                vulkui_animate(ui);
        }
        if (link)
                go_to(a, docs_links[link]);
}
