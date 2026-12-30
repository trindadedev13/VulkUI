/* SPDX-License-Identifier: GPL-3.0-only */
/* The first page. */
#include <math.h>

#include "docs.h"

#define RED 0xBF0028
#define DARK_RED 0x92001C

/* clamp(low, part of the width, high), in dp */
static float between(const VulkUI *ui, float low, float part, float high)
{
        float w = vulkui_current_frame(ui)->width / vulkui_dp_exact(ui, 1);

        return vulkui_dp(ui, fminf(fmaxf(w * part, low), high));
}

/* A band as wide as the window, with the text in the middle. */
static VulkUIRect in_band(const VulkUI *ui, VulkUIRect band)
{
        float w = vulkui_dp(ui, 1240), side = band.w * 0.04f;

        side = fmaxf(side, vulkui_dp(ui, 16));
        if (band.w > w)
                side += (band.w - w) / 2;
        band.x += side;
        band.w -= 2 * side;
        return band;
}

static bool button(App *a, VulkUIID id, VulkUIRow *row, const char *text,
                   bool full)
{
        VulkUI *ui = a->ui;
        VulkUIColor white = vulkui_rgb(0xFFFFFF);
        VulkUIColor color = full ? vulkui_rgb(DARK_RED) : white;
        float w = vulkui_text_width(ui, FONT_BUTTON, text);
        VulkUIRect r = vulkui_next_in_row(row, w + 2 * vulkui_dp(ui, 26));

        if (full)
                vulkui_draw_rect(ui, r, r.h / 2, white);
        else
                vulkui_draw_outline(ui, r, r.h / 2, vulkui_dp(ui, 2), white);
        vulkui_draw_state(ui, id, r, r.h / 2, color);
        vulkui_text_center(ui, FONT_BUTTON, r, color, text, false);
        return vulkui_clicked(ui, id, r);
}

static void phones(App *a, VulkUIRect r)
{
        VulkUI *ui = a->ui;
        float w = between(ui, 180, 0.19f, 300), gap = between(ui, 12, 0.016f, 24);
        float x = r.x + (r.w - 5 * w - 4 * gap) / 2;
        int i;

        vulkui_push_clip(ui, r);
        for (i = 0; i < 5; ++i) {
                const Picture *p = &docs_pictures[i];
                VulkUIRect at = { x + (float)i * (w + gap), r.y, w,
                                  w * (float)p->height / (float)p->width };

                if (i % 2 == 1)
                        at.y += between(ui, 24, 0.03f, 48);
                vulkui_draw_image(ui, picture(a, i), at,
                                  between(ui, 20, 0.02f, 32));
        }
        vulkui_pop_clip(ui);
}

/* What is over the red is first measured, to know how much of it there is. */
static float hero(App *a, VulkUIRect band, bool draw)
{
        static const char title[] =
                "Material 3 interfaces in\302\240C, drawn with Vulkan or WebGPU";
        static const char text[] =
                "A small immediate-mode library. The same program runs on "
                "Android, Linux, Windows, macOS and in a browser.";
        VulkUI *ui = a->ui;
        VulkUIColor white = vulkui_rgb(0xFFFFFF);
        VulkUIRect r = in_band(ui, band);
        float y = band.y + between(ui, 40, 0.06f, 88), h;
        VulkUIRow row = { r.x, 0, vulkui_dp(ui, 52), vulkui_dp(ui, 12), r.w, 0 };
        int link = 0;

        h = vulkui_text_size(ui, FONT_HERO) * 13.8f;
        y += rich_text(ui, 0, FONT_HERO, r.x, y, fminf(r.w, h), white, title,
                       draw, &link);
        y += vulkui_dp(ui, 16);
        y += rich_text(ui, 0, FONT_LEAD, r.x, y,
                       fminf(r.w, vulkui_dp(ui, 780)), white, text, draw,
                       &link);
        row.y = y + vulkui_dp(ui, 26);
        if (draw) {
                if (button(a, ID_BUTTON, &row, "Read the guide", true))
                        go_to(a, "guide");
                if (button(a, ID_BUTTON + 1, &row, "See the components", false))
                        go_to(a, "components");
                if (button(a, ID_BUTTON + 2, &row, "Run it here", false))
                        go_to(a, "web");
        } else {
                static const char *const all[] = { "Read the guide",
                                                   "See the components",
                                                   "Run it here" };
                int i;

                for (i = 0; i < 3; ++i)
                        vulkui_next_in_row(
                                &row, vulkui_text_width(ui, FONT_BUTTON,
                                                        all[i]) +
                                              2 * vulkui_dp(ui, 26));
        }
        y = row.y + row.h + between(ui, 32, 0.04f, 56);
        h = between(ui, 300, 0.34f, 520);
        if (draw)
                phones(a, (VulkUIRect){ band.x, y, band.w, h });
        return y + h - band.y;
}

/* What it does and a program, next to each other if there is room. */
static float program(App *a, VulkUIRect band, const Block *text, int n,
                     const Block *code, int *link)
{
        VulkUI *ui = a->ui;
        const VulkUITheme *t = vulkui_theme(ui);
        VulkUIRect r = in_band(ui, band), left = r;
        bool two = band.w > vulkui_dp(ui, 860);
        float gap = vulkui_dp(ui, 56), y = band.y;
        VulkUIID id = ID_BLOCK + 10000 * (VulkUIID)(code - docs_blocks);
        int i;

        if (two) {
                left.w = (r.w - gap) * 2 / 5;
                r.x += left.w + gap;
                r.w -= left.w + gap;
        }
        y += rich_text(ui, 0, FONT_BAND, left.x, y, left.w, t->on_background,
                       "A whole program", true, link) +
             vulkui_dp(ui, 20);
        for (i = 0; i < n; ++i)
                y += rich_text(ui, id + 5000 + 100 * (VulkUIID)i, FONT_TEXT,
                               left.x, y, left.w, t->on_background,
                               text[i].text, true, link) +
                     vulkui_dp(ui, 14);
        r.y = two ? band.y : y + vulkui_dp(ui, 14);
        r.h = rich_code_height(ui, r.w, code->text);
        if (rich_code(ui, id, r, code->text, link))
                copy_text(a, code->text, "The code");
        return fmaxf(y, r.y + r.h) - band.y;
}

static float features(App *a, VulkUIRect band, const Block *b, int n, bool draw)
{
        VulkUI *ui = a->ui;
        const VulkUITheme *t = vulkui_theme(ui);
        VulkUIRect r = in_band(ui, band);
        float gap = vulkui_dp(ui, 48), y = band.y, line = 0;
        int across = (int)((r.w + gap) / (vulkui_dp(ui, 300) + gap)), i, link = 0;

        across = across < 1 ? 1 : across;
        y += rich_text(ui, 0, FONT_BAND, r.x, y, r.w, t->on_background,
                       "What it has", draw, &link) +
             vulkui_dp(ui, 20);
        for (i = 0; i < n; ++i) {
                VulkUIRect cell = vulkui_split(r, i % across, across, gap);

                if (i > 0 && i % across == 0) {
                        y += line + vulkui_dp(ui, 26);
                        line = 0;
                }
                line = fmaxf(line, rich_text(ui, 0, FONT_FEATURE, cell.x, y,
                                             cell.w, t->on_background, b[i].text,
                                             draw, &link));
        }
        return y + line - band.y;
}

float draw_home(App *a, VulkUIRect area, float y)
{
        VulkUI *ui = a->ui;
        const VulkUITheme *t = vulkui_theme(ui);
        const Page *p = &docs_pages[docs_places[a->place].page];
        const Block *b = &docs_blocks[p->first];
        float pad = between(ui, 36, 0.05f, 72);
        VulkUIRect band = { area.x, y, area.w, 0 }, r;
        int counts[4] = { 0 }, i, link = 0;

        /* the texts, a program, what it has and where it runs, in this order */
        for (i = 0; i < p->n; ++i)
                ++counts[b[i].kind == BLOCK_TEXT ? 0 :
                         b[i].kind == BLOCK_CODE ? 1 :
                         b[i].kind == BLOCK_ITEM ? 2 :
                                                   3];

        band.h = hero(a, band, false);
        vulkui_draw_rect(ui, band, 0, vulkui_rgb(t->dark ? DARK_RED : RED));
        hero(a, band, true);

        band.y += band.h + pad;
        band.y += program(a, band, b, counts[0], b + counts[0], &link) + pad;
        b += counts[0] + counts[1];

        r = band;
        r.y += pad;
        band.h = features(a, r, b, counts[2], false) + 2 * pad;
        vulkui_draw_rect(ui, band, 0, t->surface_container);
        features(a, r, b, counts[2], true);
        band.y += band.h + pad;
        b += counts[2];

        r = in_band(ui, band);
        band.y += rich_text(ui, 0, FONT_BAND, r.x, band.y, r.w,
                            t->on_background, "Where it runs", true, &link) +
                  vulkui_dp(ui, 20);
        for (i = 0; i < counts[3]; ++i) {
                VulkUIRect at = { r.x, band.y, r.w, 0 };

                band.y += draw_row(a, b, counts[3], i, at, true, &link);
        }
        if (link)
                go_to(a, docs_links[link]);
        return band.y + pad;
}
