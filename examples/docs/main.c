/* SPDX-License-Identifier: GPL-3.0-only */
/* The documentation of VulkUI, in a program made with it. What it says comes
 * from the README, the headers and examples.h: see content.py. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <vulkui/app.h>

#include "docs.h"

#define MAX_FOUND 80
#define MAX_HISTORY 64
#define MAX_EXAMPLES 256

/* The examples use the small numbers. */
enum {
        ID_NAVIGATION = 1000,
        ID_BAR,
        ID_LIST_BAR,
        ID_QUERY,
        ID_FILTER,
        ID_FILLED,
        ID_SNACKBAR,
        ID_RUN,
        ID_RESULTS,
        ID_ICONS,
        ID_LIST = 1010, /* + the tab */
        ID_ROW = 10000, /* + the page */
        ID_RESULT = 20000,
        ID_ICON = 30000,
        ID_PAGE = 40000, /* + the page: how far it was scrolled */
        ID_BLOCK = 1000000 /* + 10000 for each block */
};

typedef struct Place {
        int page;
        float offset;
} Place;

typedef struct App {
        VulkUIApp *app;
        VulkUI *ui;
        Tab tab;
        int page[TAB_ICONS]; /* of each tab */
        bool reading; /* in a narrow window: the page, and not the list */
        bool from_search; /* where the page was opened */
        bool wide;
        bool dark, dark_chosen;

        Place history[MAX_HISTORY]; /* before following a link */
        int history_count;
        int fresh; /* frames in which the example waits */
        int wait; /* frames until it can go to this block or offset */
        int to_block;
        float to_offset;

        char address[128]; /* the last one that was shown */
        int find_row; /* frames in which the list goes to the chosen page */

        float *heights; /* of the blocks, for this width; < 0: not known */
        float width;

        char query[64], filter[64];
        int found[MAX_FOUND], found_count;
        bool filled;
        char message[256]; /* in the snackbar */
        bool started[MAX_EXAMPLES]; /* the ones that wait for a click */
} App;

static const M3Item tabs[TAB_COUNT] = {
        { .label = "Guide", .icon = VULKUI_ICON_LIGHTBULB },
        { .label = "Examples", .icon = VULKUI_ICON_WIDGETS },
        { .label = "Reference", .icon = VULKUI_ICON_CODE },
        { .label = "Icons", .icon = VULKUI_ICON_APPS },
        { .label = "Search", .icon = VULKUI_ICON_SEARCH }
};

static void say(App *a, const char *what, const char *happened)
{
        snprintf(a->message, sizeof a->message, "%s%s", what, happened);
        vulkui_animate(a->ui);
}

/* ---- going around ---- */

static void open_page(App *a, int page, int block)
{
        VulkUIID id;

        if (page != a->page[docs_pages[page].tab] ||
            a->tab != docs_pages[page].tab)
                a->fresh = 2;
        /* each example has its own idea of what is number 1 */
        for (id = 1; a->fresh && id < 10; ++id)
                vulkui_scroll_to(a->ui, id, 0);
        a->tab = docs_pages[page].tab;
        a->page[a->tab] = page;
        a->reading = true;
        a->find_row = 2;
        a->wait = 2; /* the list has no size before its first frame */
        a->to_block = block;
        a->to_offset = 0;
        vulkui_focus(a->ui, 0);
        vulkui_animate(a->ui);
}

static void follow(App *a, int link)
{
        const Link *l = &docs_links[link];

        if (l->url && address_open(l->url))
                return;
        if (l->url) {
                vulkui_copy(a->app, l->url);
                say(a, l->url, " was copied");
                return;
        }
        if (a->history_count == MAX_HISTORY)
                memmove(a->history, a->history + 1,
                        (size_t)--a->history_count * sizeof *a->history);
        a->history[a->history_count++] = (Place){
                a->page[a->tab],
                vulkui_scroll_offset(a->ui,
                                     ID_PAGE + (VulkUIID)a->page[a->tab], NULL)
        };
        if (l->page >= 0)
                open_page(a, l->page, l->block);
        else
                a->tab = TAB_ICONS;
}

static void go_back(App *a)
{
        if (a->history_count > 0) {
                Place to = a->history[--a->history_count];

                open_page(a, to.page, 0);
                a->to_offset = to.offset;
        } else if (a->from_search) {
                a->from_search = false;
                a->tab = TAB_SEARCH;
        } else {
                a->reading = false;
        }
        vulkui_animate(a->ui);
}

static bool can_go_back(const App *a)
{
        return a->history_count > 0 ||
               (a->tab < TAB_ICONS &&
                (a->from_search || (a->reading && !a->wide)));
}

static void choose_tab(App *a, int tab)
{
        if (tab < 0)
                return;
        /* the same one again goes to its list */
        if (tab == (int)a->tab || !a->wide)
                a->reading = false;
        a->from_search = false;
        a->history_count = 0;
        if (tab != (int)a->tab)
                a->fresh = 2;
        a->tab = (Tab)tab;
        if (tab == TAB_SEARCH)
                vulkui_focus(a->ui, ID_QUERY);
        vulkui_animate(a->ui);
}

/* ---- a page ---- */

static float space_before(const VulkUI *ui, BlockKind kind)
{
        return vulkui_dp(ui, kind == BLOCK_HEADING ? 24 :
                             kind == BLOCK_ITEM    ? 6 :
                             kind == BLOCK_ROW     ? 0 :
                                                     12);
}

/* a table with room has two columns */
static float first_column(const VulkUI *ui, float width)
{
        return width >= vulkui_dp(ui, 480) ? width * 0.4f : 0;
}

/* One block, at the top of r. Returns its height; only draws it if asked. */
static float block(App *a, const Block *b, VulkUIID id, VulkUIRect r, bool draw,
                   int *link)
{
        VulkUI *ui = a->ui;
        const VulkUITheme *t = vulkui_theme(ui);
        float indent = vulkui_dp(ui, 20), dot = vulkui_dp(ui, 5), column, h;
        float pad = vulkui_dp(ui, 12);

        switch (b->kind) {
        case BLOCK_HEADING:
                return rich_text(ui, id, VULKUI_TITLE_LARGE, r.x, r.y, r.w,
                                 t->on_surface, b->text, draw, link);
        case BLOCK_ITEM:
                if (draw)
                        vulkui_draw_circle(ui, r.x + indent / 2 - dot / 2,
                                           r.y + vulkui_dp(ui, 12), dot / 2,
                                           t->primary);
                return rich_text(ui, id, VULKUI_BODY_LARGE, r.x + indent, r.y,
                                 r.w - indent, t->on_surface_variant, b->text,
                                 draw, link);
        case BLOCK_CODE:
                r.h = rich_code_height(ui, r.w, b->text);
                if (draw && rich_code(ui, id, r, b->text, link)) {
                        char *text = rich_plain(b->text);

                        if (text)
                                vulkui_copy(a->app, text);
                        free(text);
                        say(a, "The code", " was copied");
                }
                return r.h;
        case BLOCK_ROW:
                column = first_column(ui, r.w);
                h = rich_text(ui, id, VULKUI_BODY_MEDIUM, r.x, r.y + pad,
                              column > 0 ? column - pad : r.w, t->on_surface,
                              b->text, draw, link);
                if (column > 0) {
                        float other = rich_text(ui, id + 5000,
                                                VULKUI_BODY_MEDIUM,
                                                r.x + column, r.y + pad,
                                                r.w - column,
                                                t->on_surface_variant, b->more,
                                                draw, link);

                        h = other > h ? other : h;
                } else {
                        h += rich_text(ui, id + 5000, VULKUI_BODY_MEDIUM, r.x,
                                       r.y + pad + h, r.w,
                                       t->on_surface_variant, b->more, draw,
                                       link);
                }
                r.y += h + 2 * pad;
                r.h = vulkui_dp(ui, 1);
                if (draw)
                        vulkui_draw_rect(ui, r, 0, t->outline_variant);
                return h + 2 * pad;
        case BLOCK_EXAMPLE:
                r.h = example_height(ui, b->example);
                if (!draw)
                        return r.h;
                /* their heights are for something like a phone */
                r.w = fminf(r.w, vulkui_dp(ui, 400));
                vulkui_push_round_clip(ui, r, vulkui_dp(ui, 16));
                if (b->text[0] && !a->started[b->example]) {
                        VulkUIRect run = vulkui_middle(
                                r, m3_button_width(ui, b->text, NULL),
                                vulkui_dp(ui, 40));

                        a->started[b->example] =
                                m3_button(ui, ID_RUN, run, b->text, NULL);
                } else if (a->fresh) {
                        vulkui_animate(ui);
                } else {
                        example_draw(ui, r, b->example);
                }
                vulkui_pop_clip(ui);
                vulkui_draw_outline(ui, r, vulkui_dp(ui, 16), vulkui_dp(ui, 1),
                                    t->outline_variant);
                return r.h;
        case BLOCK_TEXT:
                break;
        }
        return rich_text(ui, id, VULKUI_BODY_LARGE, r.x, r.y, r.w,
                         t->on_surface_variant, b->text, draw, link);
}

static float block_height(App *a, int i, float width)
{
        int link = 0;

        if (a->heights[i] < 0)
                a->heights[i] = block(a, &docs_blocks[i], 0,
                                      (VulkUIRect){ 0, 0, width, 0 }, false,
                                      &link);
        return a->heights[i];
}

/* where a page of a list goes, in the middle if there is a lot of room */
static VulkUIRect margins(const VulkUI *ui, VulkUIRect r, float widest)
{
        float side = vulkui_dp(ui, 16);

        if (r.w - 2 * side > vulkui_dp(ui, widest))
                side = (r.w - vulkui_dp(ui, widest)) / 2;
        r.x += side;
        r.w -= 2 * side;
        return r;
}

static void forget_heights(App *a)
{
        int i;

        for (i = 0; i < docs_block_count; ++i)
                a->heights[i] = -1;
}

static void draw_article(App *a, VulkUIRect area)
{
        VulkUI *ui = a->ui;
        const VulkUIFrame *f = vulkui_current_frame(ui);
        const Page *p = &docs_pages[a->page[a->tab]];
        const M3Item actions[] = { { .icon = a->dark ? VULKUI_ICON_LIGHT_MODE :
                                                       VULKUI_ICON_DARK_MODE } };
        VulkUIID id = ID_PAGE + (VulkUIID)a->page[a->tab];
        M3AppBar bar = { .list = id,
                         .subtitle = p->group[0] ? p->group : NULL,
                         .icon = can_go_back(a) ? VULKUI_ICON_ARROW_BACK : 0,
                         .actions = actions,
                         .n = 1 };
        VulkUIRect all = m3_app_bar_page(ui, area, &bar), r;
        VulkUIColumn list;
        int i, hit, link = 0;
        float top, y;

        r = margins(ui, all, 760);
        if (r.w != a->width) {
                a->width = r.w;
                forget_heights(a);
        }
        if (a->wait > 0) {
                float to = a->to_offset;

                for (i = 0; i < a->to_block; ++i)
                        to += space_before(ui, docs_blocks[p->first + i].kind) +
                              block_height(a, p->first + i, r.w);
                vulkui_scroll_to(ui, id, to);
                --a->wait;
                vulkui_animate(ui);
        }
        list = vulkui_scroll_begin(ui, id, r, 0);
        list.y += m3_app_bar_space(ui, &bar);
        top = area.y;
        for (i = p->first, y = list.y; i < p->first + p->n; ++i) {
                float h = block_height(a, i, r.w);

                y += space_before(ui, docs_blocks[i].kind);
                if (y + h > top && y < f->height)
                        block(a, &docs_blocks[i],
                              ID_BLOCK + 10000 * (VulkUIID)i,
                              (VulkUIRect){ r.x, y, r.w, h }, true, &link);
                y += h;
        }
        list.y = y + vulkui_dp(ui, 32);
        vulkui_scroll_end(ui, id, &list);
        hit = m3_app_bar(ui, ID_BAR, area, p->title, &bar);
        if (hit == 0) {
                a->dark = !a->dark;
                a->dark_chosen = true;
                vulkui_animate(ui);
        }
        if (hit == M3_NAVIGATION)
                go_back(a);
        if (link)
                follow(a, link);
}

/* ---- the list of pages ---- */

static bool row(VulkUI *ui, VulkUIID id, VulkUIRect r, const char *text,
                bool on)
{
        const VulkUITheme *t = vulkui_theme(ui);
        VulkUIColor color = on ? t->on_secondary_container : t->on_surface;

        if (on)
                vulkui_draw_rect(ui, r, r.h / 2, t->secondary_container);
        vulkui_draw_state(ui, id, r, r.h / 2, color);
        vulkui_label(ui, VULKUI_LABEL_LARGE,
                     (VulkUIRect){ r.x + vulkui_dp(ui, 16), r.y,
                                   r.w - vulkui_dp(ui, 32), r.h },
                     VULKUI_LEFT, color, text, on);
        return vulkui_clicked(ui, id, r);
}

static void draw_list(App *a, VulkUIRect area)
{
        VulkUI *ui = a->ui;
        const VulkUIFrame *f = vulkui_current_frame(ui);
        const char *group = "";
        VulkUIID id = ID_LIST + (VulkUIID)a->tab;
        float offset = vulkui_scroll_offset(ui, id, NULL);
        M3AppBar bar = { .list = id };
        VulkUIRect page = m3_app_bar_page(ui, area, &bar);
        VulkUIColumn list;
        int i, chosen = -1;

        page.x += vulkui_dp(ui, 12);
        page.w -= vulkui_dp(ui, 24);
        list = vulkui_scroll_begin(ui, id, page, 0);
        list.y += m3_app_bar_space(ui, &bar);
        for (i = 0; i < docs_page_count; ++i) {
                const Page *p = &docs_pages[i];
                VulkUIRect r;

                if (p->tab != a->tab)
                        continue;
                if (strcmp(group, p->group) != 0) {
                        group = p->group;
                        r = vulkui_next(&list, vulkui_dp(ui, 48));
                        r.x += vulkui_dp(ui, 16);
                        r.y += vulkui_dp(ui, 8);
                        vulkui_label(ui, VULKUI_TITLE_SMALL, r, VULKUI_LEFT,
                                     vulkui_theme(ui)->primary, group, false);
                }
                r = vulkui_next(&list, vulkui_dp(ui, a->wide ? 40 : 48));
                if (r.y + r.h > area.y && r.y < f->height &&
                    row(ui, ID_ROW + (VulkUIID)i, r, p->title,
                        a->wide && i == a->page[a->tab]))
                        chosen = i;
                /* a link may go to one that is not seen */
                if (i == a->page[a->tab] && a->find_row > 0 &&
                    (r.y < area.y + vulkui_dp(ui, 64) ||
                     r.y + r.h > area.y + area.h))
                        offset += r.y - area.y - area.h / 2;
        }
        list.y += vulkui_dp(ui, 16);
        vulkui_scroll_end(ui, id, &list);
        if (a->find_row > 0) {
                vulkui_scroll_to(ui, id, offset > 0 ? offset : 0);
                --a->find_row;
                vulkui_animate(ui);
        }
        m3_app_bar(ui, ID_LIST_BAR, area, tabs[a->tab].label, &bar);
        if (chosen >= 0) {
                a->from_search = false;
                a->history_count = 0;
                open_page(a, chosen, 0);
        }
}

/* ---- icons ---- */

/* only small letters and digits, as in the entries */
static void clean(const char *s, char *out)
{
        for (; *s; ++s) {
                if (*s >= 'A' && *s <= 'Z')
                        *out++ = (char)(*s - 'A' + 'a');
                else if ((*s >= 'a' && *s <= 'z') || (*s >= '0' && *s <= '9'))
                        *out++ = *s;
        }
        *out = '\0';
}

static void without_prefix(char *key, const char *prefix)
{
        size_t n = strlen(prefix);

        if (strncmp(key, prefix, n) == 0 && key[n])
                memmove(key, key + n, strlen(key + n) + 1);
}

static void draw_icons(App *a, VulkUIRect area)
{
        VulkUI *ui = a->ui;
        const VulkUITheme *t = vulkui_theme(ui);
        const VulkUIFrame *f = vulkui_current_frame(ui);
        VulkUIRect r = margins(ui, area, 1000), cell, bar;
        float gap = vulkui_dp(ui, 8), chip;
        M3Chip look = { .on = a->filled };
        char wanted[sizeof a->filter], key[64];
        VulkUIColumn list;
        int i, n = 0, across;

        clean(a->filter, wanted);
        without_prefix(wanted, "vulkuiicon");
        bar = (VulkUIRect){ r.x, r.y + f->inset_top + gap, r.w,
                            vulkui_dp(ui, 56) };
        r.h -= bar.y + bar.h + gap - r.y;
        r.y = bar.y + bar.h + gap;
        list = vulkui_scroll_begin(ui, ID_ICONS, r, gap);
        across = (int)((r.w + gap) / (vulkui_dp(ui, 88) + gap));
        across = across < 1 ? 1 : across;
        for (i = 0; i < docs_icon_count; ++i) {
                const Named *icon = &docs_icons[i];
                VulkUIID id = ID_ICON + (VulkUIID)i;

                clean(icon->label, key);
                if (!strstr(key, wanted))
                        continue;
                if (n % across == 0)
                        cell = vulkui_next(&list, vulkui_dp(ui, 88));
                r = vulkui_split(cell, n++ % across, across, gap);
                if (r.y + r.h < area.y || r.y > f->height)
                        continue;
                vulkui_draw_state(ui, id, r, vulkui_dp(ui, 12), t->on_surface);
                vulkui_icon(ui,
                            icon->icon | (a->filled ? VULKUI_ICON_FILLED : 0),
                            (VulkUIRect){ r.x, r.y + vulkui_dp(ui, 16), r.w,
                                          vulkui_dp(ui, 28) },
                            t->on_surface);
                r.y += vulkui_dp(ui, 54);
                vulkui_label(ui, VULKUI_LABEL_SMALL,
                             (VulkUIRect){ r.x + vulkui_dp(ui, 4), r.y,
                                           r.w - gap, vulkui_dp(ui, 20) },
                             VULKUI_CENTER, t->on_surface_variant, icon->label,
                             false);
                r.y -= vulkui_dp(ui, 54);
                if (vulkui_clicked(ui, id, r)) {
                        vulkui_copy(a->app, icon->name);
                        say(a, icon->name, " was copied");
                }
        }
        list.y += gap;
        vulkui_scroll_end(ui, ID_ICONS, &list);

        chip = m3_chip_width(ui, ID_FILLED, "Filled", &look);
        r = bar;
        r.w -= chip + gap;
        if (m3_text_field(ui, ID_FILTER, r, a->filter, sizeof a->filter,
                          &(M3TextField){ .placeholder = "Filter the icons",
                                          .icon = VULKUI_ICON_SEARCH,
                                          .input = VULKUI_INPUT_CODE }))
                vulkui_scroll_to(ui, ID_ICONS, 0);
        r.x += r.w + gap;
        r.w = chip;
        r.h = vulkui_dp(ui, 32);
        r.y += (bar.h - r.h) / 2;
        if (m3_chip(ui, ID_FILLED, r, "Filled", &look))
                a->filled = !a->filled;
}

/* ---- search ---- */

static void find(App *a)
{
        char wanted[sizeof a->query];
        int pass, i;

        clean(a->query, wanted);
        without_prefix(wanted, "vulkuiicon");
        without_prefix(wanted, "vulkui");
        without_prefix(wanted, "m3");
        a->found_count = 0;
        /* first what is it, or starts as it was typed, then what starts with it, and then what has it */
        for (pass = 0; wanted[0] && pass < 3; ++pass)
                for (i = 0; i < docs_entry_count; ++i) {
                        const Entry *e = &docs_entries[i];
                        const char *key = e->key;
                        const char *at = strstr(key, wanted);
                        int kind = !at                      ? 3 :
                                   at != key                ? 2 :
                                   strcmp(key, wanted) == 0 ? 0 :
                                   strncmp(e->name, a->query,
                                           strlen(a->query)) != 0;

                        if (kind == pass && a->found_count < MAX_FOUND)
                                a->found[a->found_count++] = i;
                }
}

static void draw_search(App *a, VulkUIRect area)
{
        VulkUI *ui = a->ui;
        const VulkUIFrame *f = vulkui_current_frame(ui);
        VulkUIRect r = margins(ui, area, 760), bar;
        float gap = vulkui_dp(ui, 8);
        VulkUIColumn list;
        int i, chosen = -1;

        bar = (VulkUIRect){ r.x, r.y + f->inset_top + gap, r.w,
                            vulkui_dp(ui, 56) };
        r.h -= bar.y + bar.h + gap - r.y;
        r.y = bar.y + bar.h + gap;
        list = vulkui_scroll_begin(ui, ID_RESULTS, r, 0);
        for (i = 0; i < a->found_count; ++i) {
                const Entry *e = &docs_entries[a->found[i]];
                M3ListItem look = { .supporting = e->where,
                                    .icon = e->page < 0 ?
                                                    docs_icons[e->block].icon :
                                                    tabs[docs_pages[e->page]
                                                                 .tab]
                                                            .icon };
                VulkUIRect item = vulkui_next(&list, vulkui_dp(ui, 72));

                if (item.y + item.h > area.y && item.y < f->height &&
                    m3_list_item(ui, ID_RESULT + (VulkUIID)i, item, e->name,
                                 &look))
                        chosen = a->found[i];
        }
        vulkui_scroll_end(ui, ID_RESULTS, &list);
        if (a->found_count == 0)
                vulkui_label(ui, VULKUI_BODY_LARGE,
                             (VulkUIRect){ r.x, r.y, r.w, vulkui_dp(ui, 96) },
                             VULKUI_CENTER, vulkui_theme(ui)->on_surface_variant,
                             a->query[0] ?
                                     "Nothing with that name" :
                                     "Functions, types, icons and pages",
                             false);
        if (m3_text_field(ui, ID_QUERY, bar, a->query, sizeof a->query,
                          &(M3TextField){ .placeholder = "Search the docs",
                                          .icon = VULKUI_ICON_SEARCH,
                                          .input = VULKUI_INPUT_CODE })) {
                find(a);
                vulkui_scroll_to(ui, ID_RESULTS, 0);
        }
        if (chosen < 0)
                return;
        if (docs_entries[chosen].page >= 0) {
                a->history_count = 0;
                open_page(a, docs_entries[chosen].page,
                          docs_entries[chosen].block);
                a->from_search = true;
        } else {
                vulkui_copy(a->app, docs_entries[chosen].name);
                say(a, docs_entries[chosen].name, " was copied");
        }
}

/* ---- the address ---- */

static const char *const tab_names[TAB_COUNT] = { "guide", "examples",
                                                  "reference", "icons",
                                                  "search" };

/* of a page, of a tab, or a name of the library */
static void go_to(App *a, const char *address)
{
        const char *name = strrchr(address, '/');
        int i;

        a->history_count = 0;
        a->from_search = false;
        for (i = 0; i < docs_page_count; ++i)
                if (strcmp(docs_pages[i].address, address) == 0) {
                        open_page(a, i, 0);
                        return;
                }
        for (i = 0; i < TAB_COUNT; ++i)
                if (strcmp(tab_names[i], address) == 0) {
                        a->tab = (Tab)i;
                        a->reading = false;
                        a->fresh = 2;
                        return;
                }
        name = name ? name + 1 : address;
        for (i = 0; i < docs_entry_count; ++i)
                if (docs_entries[i].page >= 0 &&
                    strcmp(docs_entries[i].name, name) == 0) {
                        open_page(a, docs_entries[i].page,
                                  docs_entries[i].block);
                        return;
                }
}

/* follows the browser, before a frame */
static void read_address(App *a)
{
        char now[sizeof a->address];

        address_read(now, sizeof now);
        if (strcmp(now, a->address) == 0)
                return;
        strcpy(a->address, now);
        go_to(a, now[0] ? now : tab_names[TAB_GUIDE]);
}

/* and the browser follows this, after it */
static void show_address(App *a)
{
        const char *now = tab_names[a->tab];

        if (a->tab < TAB_ICONS && (a->reading || a->wide))
                now = docs_pages[a->page[a->tab]].address;
        if (strcmp(now, a->address) == 0)
                return;
        address_show(now, !a->address[0]);
        snprintf(a->address, sizeof a->address, "%s", now);
}

/* ---- all of it ---- */

static void draw(App *a)
{
        VulkUI *ui = a->ui;
        const VulkUIFrame *f = vulkui_current_frame(ui);
        bool rail = f->width >= vulkui_dp(ui, 600);
        bool typing = f->inset_keyboard > f->inset_bottom;
        float bottom = typing ? f->inset_keyboard : f->inset_bottom;
        VulkUIRect whole = { 0, 0, f->width, f->height }, area = whole;
        VulkUITextStyle code = vulkui_text_style(ui, VULKUI_CODE);
        VulkUITheme theme;
        int hit = -1;

        if (!a->dark_chosen)
                a->dark = f->dark;
        theme = example_theme(a->dark);
        vulkui_set_theme(ui, &theme);
        if (a->fresh > 0)
                --a->fresh;

        if (rail)
                area.x = m3_navigation_rail_width(ui, ID_NAVIGATION, tabs,
                                                  TAB_COUNT, NULL);
        else if (!typing)
                bottom = m3_navigation_bar_height(ui, NULL);
        area.w -= area.x;
        area.h -= bottom;
        a->wide = area.w >= vulkui_dp(ui, 760);
        code.size = rail ? 13 : 12;
        code.line_height = rail ? 20 : 18;
        vulkui_set_text_style(ui, VULKUI_CODE, &code);

        if (a->tab == TAB_ICONS) {
                draw_icons(a, area);
        } else if (a->tab == TAB_SEARCH) {
                draw_search(a, area);
        } else if (a->wide) {
                VulkUIRect list = area;

                list.w = vulkui_dp(ui, 280);
                area.x += list.w;
                area.w -= list.w;
                draw_article(a, area);
                /* over what the code of the page draws at its side */
                if (a->tab < TAB_ICONS)
                        draw_list(a, list);
        } else if (a->reading) {
                draw_article(a, area);
        } else {
                draw_list(a, area);
        }

        if (a->message[0] &&
            m3_snackbar(ui, ID_SNACKBAR, area, a->message, NULL) != M3_WAITING)
                a->message[0] = '\0';
        if (rail)
                hit = m3_navigation_rail(ui, ID_NAVIGATION, whole, tabs,
                                         TAB_COUNT, (int)a->tab, NULL);
        else if (!typing)
                hit = m3_navigation_bar(ui, ID_NAVIGATION, whole, tabs,
                                        TAB_COUNT, (int)a->tab, NULL);
        choose_tab(a, hit);
        if (can_go_back(a) && vulkui_back_pressed(ui))
                go_back(a);
}

int vulkui_main(VulkUIApp *app)
{
        App a = { .app = app, .fresh = 2 };
        int i;

        a.ui = vulkui_open(
                app, &(VulkUIAppConfig){
                             .title = "VulkUI",
                             .width = 1100,
                             .height = 760,
                             .mono = { docs_mono, docs_mono_size } });
        a.heights = malloc((size_t)docs_block_count * sizeof *a.heights);
        if (!a.ui || !a.heights) {
                free(a.heights);
                return 1;
        }
        for (i = docs_page_count; i-- > 0;) /* the first one of each */
                a.page[docs_pages[i].tab] = i;
        while (vulkui_next_frame(app)) {
                read_address(&a);
                draw(&a);
                show_address(&a);
        }
        free(a.heights);
        return 0;
}
