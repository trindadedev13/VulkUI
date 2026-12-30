/* SPDX-License-Identifier: GPL-3.0-only */
/* The documentation of VulkUI, in a program made with it. What it says comes
 * from the README, the headers and examples.h: see content.py. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "docs.h"

static const char *const tab_names[TAB_COUNT] = { "Guide", "Components", "Web",
                                                  "Reference", "Icons" };

/* ---- going around ---- */

/* the place with that address, or that at least ends like it, or the first */
static int find_place(const char *address)
{
        static const char old[] = "reference/material"; /* it was md3.h */
        const char *end;
        char now[64];
        int i;

        if (strncmp(address, old, sizeof old - 1) == 0) {
                snprintf(now, sizeof now, "reference/md3%s",
                         address + sizeof old - 1);
                address = now;
        }
        end = strrchr(address, '/');
        for (i = 0; i < docs_place_count; ++i)
                if (strcmp(docs_places[i].address, address) == 0)
                        return i;
        for (i = 0; end && i < docs_place_count; ++i) {
                const char *other = strrchr(docs_places[i].address, '/');

                if (strcmp(other ? other : docs_places[i].address,
                           other ? end : end + 1) == 0)
                        return i;
        }
        return 0;
}

/* offset < 0: to where the place is */
static void open_place(App *a, int place, float offset)
{
        const char *icon = "VULKUI_ICON_";
        const Place *p = &docs_places[place];

        if (strncmp(p->address, icon, strlen(icon)) == 0) {
                snprintf(a->filter, sizeof a->filter, "%s",
                         p->address + strlen(icon));
                a->laid_out = -1;
        }
        a->place = place;
        a->offset = offset;
        a->wait = 2;
        a->contents = false;
        vulkui_focus(a->ui, 0);
        vulkui_animate(a->ui);
}

/* so that it can go back to here */
static void remember(App *a)
{
        VulkUIID id = ID_PAGE + (VulkUIID)docs_places[a->place].page;

        if (a->history_count == MAX_HISTORY)
                memmove(a->history, a->history + 1,
                        (size_t)--a->history_count * sizeof *a->history);
        a->history[a->history_count].place = a->place;
        a->history[a->history_count++].offset =
                vulkui_scroll_offset(a->ui, id, NULL);
}

void go_to(App *a, const char *address)
{
        size_t n = strlen(address);

        /* another site, or something else of this one */
        if (strncmp(address, "http", 4) == 0 || address[n - 1] == '/') {
                const char *site = "https://trindadedev13.github.io/VulkUI/";
                char all[128];

                if (address_open(address))
                        return;
                snprintf(all, sizeof all, "%s%s",
                         address[n - 1] == '/' ? site : "", address);
                copy_text(a, all, all);
                return;
        }
        remember(a);
        open_place(a, find_place(address), -1);
}

static void go_back(App *a)
{
        int i = --a->history_count;

        open_place(a, a->history[i].place, a->history[i].offset);
}

/* follows the browser, before a frame */
static void read_address(App *a)
{
        char now[sizeof a->address];
        int i = a->history_count - 1;

        address_read(now, sizeof now);
        if (strcmp(now, a->address) == 0)
                return;
        strcpy(a->address, now);
        a->replace = true;
        if (i >= 0 && strcmp(docs_places[a->history[i].place].address, now) == 0) {
                go_back(a);
                return;
        }
        remember(a);
        open_place(a, find_place(now), -1);
}

/* and the browser follows this, after it */
static void show_address(App *a)
{
        const char *now = docs_places[a->place].address;

        if (strcmp(now, a->address) != 0 && (a->place > 0 || a->address[0])) {
                address_show(now, a->replace);
                snprintf(a->address, sizeof a->address, "%s", now);
        }
        a->replace = false;
}

/* ---- for all the pages ---- */

void copy_text(App *a, const char *text, const char *name)
{
        char *plain = rich_plain(text);

        if (plain)
                vulkui_copy(a->app, plain);
        free(plain);
        snprintf(a->message, sizeof a->message, "%s was copied", name);
        vulkui_animate(a->ui);
}

void clean(const char *s, char *out)
{
        for (; *s; ++s) {
                if (*s >= 'A' && *s <= 'Z')
                        *out++ = (char)(*s - 'A' + 'a');
                else if ((*s >= 'a' && *s <= 'z') || (*s >= '0' && *s <= '9'))
                        *out++ = *s;
        }
        *out = '\0';
}

VulkUIImage picture(App *a, int i)
{
        const Picture *p = &docs_pictures[i];
        size_t n = (size_t)p->width * p->height, at = 0, k;
        unsigned char *pixels;

        if (a->pictures[i])
                return a->pictures[i];
        pixels = malloc(n * 4);
        if (!pixels)
                return 0;
        for (k = 256 * 3; k + 1 < p->size; k += 2) {
                const unsigned char *color = p->data + 3 * p->data[k + 1];
                int times = p->data[k];

                for (; times > 0 && at < n; --times, ++at) {
                        memcpy(pixels + 4 * at, color, 3);
                        pixels[4 * at + 3] = 255;
                }
        }
        a->pictures[i] = vulkui_image_create(a->ui, pixels, p->width, p->height);
        free(pixels);
        return a->pictures[i];
}

float pill(App *a, VulkUIID id, VulkUIRect r, const char *text, bool on,
           bool *clicked)
{
        VulkUI *ui = a->ui;
        const VulkUITheme *t = vulkui_theme(ui);
        VulkUIColor color = on ? t->on_secondary_container :
                                 t->on_surface_variant;
        bool phone = vulkui_current_frame(ui)->width <= vulkui_dp(ui, 480);

        if (r.w <= 0)
                return vulkui_text_width(ui, FONT_NAV, text) +
                       2 * vulkui_dp(ui, phone ? 10 : 14);
        if (on)
                vulkui_draw_rect(ui, r, r.h / 2, t->secondary_container);
        vulkui_draw_state(ui, id, r, r.h / 2, color);
        vulkui_text_center(ui, FONT_NAV, r, color, text, false);
        *clicked = vulkui_clicked(ui, id, r);
        return r.w;
}

/* ---- search ---- */

static void without_prefix(char *key, const char *prefix)
{
        size_t n = strlen(prefix);

        if (strncmp(key, prefix, n) == 0 && key[n])
                memmove(key, key + n, strlen(key + n) + 1);
}

/* First what is it, then what starts with it, and then what has it. */
static void find(App *a)
{
        char wanted[sizeof a->query];
        int pass, i;

        clean(a->query, wanted);
        without_prefix(wanted, "vulkuiicon");
        without_prefix(wanted, "vulkui");
        without_prefix(wanted, "m3");
        a->found_count = 0;
        for (pass = 0; wanted[0] && pass < 3; ++pass)
                for (i = 0; i < docs_entry_count; ++i) {
                        const Entry *e = &docs_entries[i];
                        const char *at = strstr(e->key, wanted);
                        int kind = !at                         ? 3 :
                                   at != e->key                ? 2 :
                                   strcmp(e->key, wanted) == 0 ? 0 :
                                                                 1;

                        if (kind == pass && a->found_count < MAX_FOUND)
                                a->found[a->found_count++] = i;
                }
}

static void draw_results(App *a, VulkUIRect r)
{
        VulkUI *ui = a->ui;
        const VulkUITheme *t = vulkui_theme(ui);
        float pad = vulkui_dp(ui, 8);
        VulkUIColumn list = vulkui_scroll_begin(ui, ID_RESULTS, r, 0);
        const char *chosen = NULL;
        int i;

        list.x += pad;
        list.w -= 2 * pad;
        vulkui_next(&list, pad);
        if (a->found_count == 0)
                vulkui_label(ui, FONT_TEXT, vulkui_next(&list, vulkui_dp(ui, 72)),
                             VULKUI_CENTER, t->on_surface_variant,
                             a->query[0] ? "Nothing with that name" :
                                           "Functions, types, icons, pages",
                             false);
        for (i = 0; i < a->found_count; ++i) {
                const Entry *e = &docs_entries[a->found[i]];
                VulkUIID id = ID_RESULT + (VulkUIID)i;
                VulkUIRect item = vulkui_next(&list, vulkui_dp(ui, 60)), line;

                if (item.y + item.h < r.y || item.y > r.y + r.h)
                        continue;
                vulkui_draw_state(ui, id, item, vulkui_dp(ui, 10),
                                  t->on_surface);
                line = (VulkUIRect){ item.x + pad * 1.5f,
                                     item.y + vulkui_dp(ui, 8),
                                     item.w - 3 * pad, vulkui_dp(ui, 24) };
                vulkui_label(ui, FONT_TEXT, line, VULKUI_LEFT, t->on_surface,
                             e->name, false);
                line.y += line.h;
                line.h = vulkui_dp(ui, 20);
                vulkui_label(ui, VULKUI_BODY_SMALL, line, VULKUI_LEFT,
                             t->on_surface_variant, e->where, false);
                if (vulkui_clicked(ui, id, item))
                        chosen = e->address;
        }
        vulkui_next(&list, pad);
        vulkui_scroll_end(ui, ID_RESULTS, &list);
        if (chosen) {
                a->searching = false;
                a->query[0] = '\0';
                a->found_count = 0;
                go_to(a, chosen);
        }
}

/* ---- the top ---- */

static bool is_narrow(const VulkUI *ui)
{
        return vulkui_current_frame(ui)->width <= vulkui_dp(ui, 860);
}

static float top_height(const VulkUI *ui)
{
        return vulkui_current_frame(ui)->inset_top +
               vulkui_dp(ui, is_narrow(ui) ? 112 : 64);
}

static void draw_top(App *a)
{
        VulkUI *ui = a->ui;
        const VulkUITheme *t = vulkui_theme(ui);
        const VulkUIFrame *f = vulkui_current_frame(ui);
        const Tab now = docs_pages[docs_places[a->place].page].tab;
        bool narrow = is_narrow(ui), clicked;
        float side = side_of(ui), pad = vulkui_dp(ui, 10), typed = 0;
        VulkUIRect all = { 0, 0, f->width, top_height(ui) }, r = all, results;
        VulkUIRow row;
        M3Search look = { .placeholder = "Search", .docked = !narrow };
        char before[sizeof a->query];
        int i;

        vulkui_draw_rect(ui, all, 0, t->background);
        /* what is under it is not touched */
        vulkui_clicked(ui, vulkui_sub_id(ID_NAME, 1), all);
        r.y = all.h - vulkui_dp(ui, 1);
        r.h = vulkui_dp(ui, 1);
        vulkui_draw_rect(ui, r, 0, t->outline_variant);

        r = (VulkUIRect){ side, f->inset_top + pad,
                          vulkui_bold_width(ui, FONT_HEADING, "VulkUI"),
                          vulkui_dp(ui, 44) };
        vulkui_label(ui, FONT_HEADING, r, VULKUI_LEFT, t->on_background, "VulkUI",
                     true);
        if (vulkui_clicked(ui, ID_NAME, r))
                go_to(a, "home");

        /* in a phone they are in a line of their own, that may go sideways */
        row = (VulkUIRow){ r.x + r.w + vulkui_dp(ui, 20),
                           r.y + vulkui_dp(ui, 2), vulkui_dp(ui, 40),
                           vulkui_dp(ui, 4), 0, 0 };
        if (narrow) {
                VulkUIRect line = { 0, r.y + r.h + vulkui_dp(ui, 8), f->width,
                                    row.h };

                row = vulkui_scroll_row_begin(ui, ID_NAVIGATION, line,
                                              vulkui_dp(ui, 2));
                row.x += vulkui_dp(ui, 8);
        }
        for (i = 0; i < TAB_COUNT; ++i) {
                VulkUIRect at = { 0 };
                VulkUIID id = ID_TAB + (VulkUIID)i;
                int page = 0;

                at = vulkui_next_in_row(
                        &row, pill(a, id, at, tab_names[i], false, NULL));
                pill(a, id, at, tab_names[i], now == (Tab)i, &clicked);
                while (docs_pages[page].tab != (Tab)i)
                        ++page;
                if (clicked)
                        go_to(a, docs_pages[page].address);
        }
        if (narrow) {
                row.x += pad;
                vulkui_scroll_row_end(ui, ID_NAVIGATION, &row);
        }

        /* the results need more room than the field */
        typed = a->searching ? 1 : 0;
        typed = vulkui_spring(ui, ID_SEARCH, 20, typed, VULKUI_SPRING_FLAT);
        r.w = narrow ? f->width * 0.55f :
                       vulkui_dp(ui, 280) + typed * vulkui_dp(ui, 140);
        r.x = f->width - side - r.w;
        strcpy(before, a->query);
        if (m3_search_begin(ui, ID_SEARCH, r, a->query, sizeof a->query,
                            &a->searching, &look, &results)) {
                if (strcmp(before, a->query) != 0) {
                        find(a);
                        vulkui_scroll_to(ui, ID_RESULTS, 0);
                }
                draw_results(a, results);
                m3_search_end(ui);
        }
}

/* ---- all of it ---- */

static void set_style(App *a, int font, float size, float line, int weight,
                      float spacing)
{
        a->docs[font] = (VulkUITextStyle){ .size = size,
                                           .line_height = line,
                                           .spacing = spacing * size,
                                           .weight = weight,
                                           .bold_weight = 700 };
}

/* The big titles are smaller in a small window. */
static void set_styles(App *a)
{
        VulkUI *ui = a->ui;
        float w = vulkui_current_frame(ui)->width / vulkui_dp_exact(ui, 1);
        float hero = fminf(fmaxf(w * 0.06f, 36), 68);
        float title = fminf(fmaxf(w * 0.05f, 32), 48);
        float band = fminf(fmaxf(w * 0.034f, 28), 40);
        float lead = fminf(fmaxf(w * 0.02f, 17), 20);
        int i;

        memcpy(a->docs, a->material, sizeof a->docs);
        set_style(a, FONT_HERO, hero, hero * 1.08f, 600, -0.02f);
        set_style(a, FONT_TITLE, title, title * 1.08f, 600, -0.02f);
        set_style(a, FONT_BAND, band, band * 1.2f, 600, 0);
        set_style(a, FONT_SECTION, 28, 34, 600, 0);
        set_style(a, FONT_FEATURE, 18, 29, 400, 0);
        set_style(a, FONT_HEADING, 20, 26, 600, 0);
        set_style(a, FONT_LEAD, lead, lead * 1.6f, 400, 0);
        set_style(a, FONT_BUTTON, 16, 24, 600, 0);
        set_style(a, FONT_TEXT, 16, 25.6f, 400, 0);
        set_style(a, FONT_SIDE, 14.5f, 23, 400, 0);
        set_style(a, FONT_NAV, w <= 480 ? 14 : 15, 24, 500, 0);
        set_style(a, VULKUI_CODE, w <= 480 ? 13 : 13.5f, 21.6f, 400, 0);
        for (i = 0; i < VULKUI_STYLE_COUNT; ++i)
                vulkui_set_text_style(ui, (VulkUIFont)i, &a->docs[i]);
}

static void draw(App *a)
{
        VulkUI *ui = a->ui;
        const VulkUIFrame *f = vulkui_current_frame(ui);
        VulkUITheme theme = example_theme(f->dark);
        float top = top_height(ui);
        VulkUIRect whole = { 0, 0, f->width, f->height - f->inset_bottom };

        vulkui_set_theme(ui, &theme);
        set_styles(a);
        draw_page(a, (VulkUIRect){ 0, top, f->width, f->height - top });
        draw_top(a);
        if (a->message[0] &&
            m3_snackbar(ui, ID_SNACKBAR, whole, a->message, NULL) != M3_WAITING)
                a->message[0] = '\0';
        if (a->history_count > 0 && vulkui_back_pressed(ui))
                go_back(a);
}

int vulkui_main(VulkUIApp *app)
{
        App a = { .app = app, .laid_out = -1 };
        int i;

        a.ui = vulkui_open(
                app, &(VulkUIAppConfig){
                             .title = "VulkUI",
                             .width = 1280,
                             .height = 800,
                             .mono = { docs_mono, docs_mono_size } });
        a.spots = malloc((size_t)docs_block_count * sizeof *a.spots);
        if (!a.ui || !a.spots) {
                free(a.spots);
                return 1;
        }
        for (i = 0; i < VULKUI_STYLE_COUNT; ++i)
                a.material[i] = vulkui_text_style(a.ui, (VulkUIFont)i);
        while (vulkui_next_frame(app)) {
                read_address(&a);
                draw(&a);
                show_address(&a);
        }
        free(a.spots);
        return 0;
}
