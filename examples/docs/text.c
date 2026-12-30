/* SPDX-License-Identifier: GPL-3.0-only */
/* Texts with parts that look different from the rest. A byte from 1 to 8 is a
 * mark: it says how what comes after it looks. They are written by content.py.
 *
 * The library draws a text with a single look, so here each piece is drawn after
 * the previous one, and the lines are broken before a word that does not fit. */
#include <stdlib.h>
#include <string.h>

#include "docs.h"

enum {
        PLAIN = 1,
        CODE,
        BOLD,
        LINK, /* with its number and ";" */
        END_LINK,
        COMMENT,
        STRING,
        KEYWORD
};

typedef struct Look {
        int mark, link;
} Look;

/* a part with a single look, and no spaces unless it is only that */
typedef struct Piece {
        Look look;
        char text[128];
        size_t n;
} Piece;

static bool is_mark(char c)
{
        return c >= PLAIN && c <= KEYWORD;
}

static const char *skip_marks(const char *s, Look *look)
{
        while (is_mark(*s)) {
                if (*s == LINK) {
                        look->link = (int)strtol(s + 1, (char **)&s, 10);
                } else if (*s == END_LINK) {
                        look->link = 0;
                } else {
                        look->mark = *s;
                }
                ++s;
        }
        return s;
}

/* returns what comes after it; spaces: they do not end the piece */
static const char *next_piece(const char *s, Look *look, bool spaces, Piece *p)
{
        s = skip_marks(s, look);
        p->look = *look;
        p->n = 0;
        while (*s && *s != '\n' && !is_mark(*s)) {
                /* not in the middle of a letter */
                if (p->n + 5 > sizeof p->text && (*s & 0xC0) != 0x80)
                        break;
                if (!spaces && p->n > 0 && (*s == ' ' || p->text[0] == ' '))
                        break;
                p->text[p->n++] = *s++;
        }
        p->text[p->n] = '\0';
        return s;
}

static VulkUIFont font_of(VulkUIFont f, Look look)
{
        return look.mark == CODE ? VULKUI_CODE : f;
}

static bool is_bold(Look look)
{
        return look.mark == BOLD || look.mark == KEYWORD;
}

static float width_of(const VulkUI *ui, VulkUIFont f, const Piece *p)
{
        f = font_of(f, p->look);
        return is_bold(p->look) ? vulkui_bold_width(ui, f, p->text) :
                                  vulkui_text_width(ui, f, p->text);
}

static void draw_piece(VulkUI *ui, VulkUIID id, VulkUIFont f, VulkUIRect r,
                       float baseline, VulkUIColor color, const Piece *p,
                       int *link)
{
        const VulkUITheme *t = vulkui_theme(ui);

        if (p->look.mark == COMMENT)
                color = t->on_surface_variant;
        else if (p->look.mark == STRING)
                color = t->tertiary;
        else if (p->look.mark == KEYWORD || p->look.link)
                color = t->primary;
        if (p->look.mark == CODE && p->text[0] != ' ')
                vulkui_draw_rect(ui,
                                 (VulkUIRect){ r.x - vulkui_dp(ui, 2),
                                               r.y + vulkui_dp(ui, 1),
                                               r.w + vulkui_dp(ui, 4),
                                               r.h - vulkui_dp(ui, 2) },
                                 vulkui_dp(ui, 4), t->surface_container_high);
        vulkui_text(ui, font_of(f, p->look), r.x, baseline, color, p->text,
                    is_bold(p->look));
        if (!p->look.link)
                return;
        if (vulkui_clicked(ui, id, r))
                *link = p->look.link;
        if (vulkui_is_hovered(ui, id) || vulkui_is_held(ui, id)) {
                r.y = baseline + vulkui_dp(ui, 2);
                r.h = vulkui_dp(ui, 1);
                vulkui_draw_rect(ui, r, 0, color);
        }
}

/* until the next space */
static float word_width(const VulkUI *ui, VulkUIFont f, const char *s,
                        Look look)
{
        float width = 0;
        Piece p;

        for (;;) {
                s = next_piece(s, &look, false, &p);
                if (p.n == 0 || p.text[0] == ' ')
                        return width;
                width += width_of(ui, f, &p);
        }
}

float rich_text(VulkUI *ui, VulkUIID id, VulkUIFont f, float x, float y,
                float width, VulkUIColor color, const char *s, bool draw,
                int *link)
{
        float line = vulkui_line_height(ui, f), at = 0, top = y;
        float up = (line + vulkui_text_size(ui, f) * 0.72f) / 2;
        Look look = { PLAIN, 0 };
        bool new_word = true;
        Piece p;

        for (;; ++id) {
                Look before;
                float w;

                s = skip_marks(s, &look);
                before = look;
                if (new_word && at > 0 && *s != ' ' &&
                    at + word_width(ui, f, s, before) > width) {
                        y += line;
                        at = 0;
                }
                s = next_piece(s, &look, false, &p);
                if (p.n == 0 && *s == '\n') {
                        ++s;
                        y += line;
                        at = 0;
                        new_word = true;
                        continue;
                }
                if (p.n == 0)
                        return y + line - top;
                new_word = p.text[0] == ' ';
                w = width_of(ui, f, &p);
                /* a word longer than a line is cut anywhere */
                while (at == 0 && w > width && p.n > 1) {
                        do {
                                --s;
                                --p.n;
                        } while ((*s & 0xC0) == 0x80);
                        p.text[p.n] = '\0';
                        w = width_of(ui, f, &p);
                }
                if (at > 0 && !new_word && at + w > width + 1) {
                        s -= p.n; /* again, in another line */
                        y += line;
                        at = 0;
                        continue;
                }
                if (draw)
                        draw_piece(ui, id, f, (VulkUIRect){ x + at, y, w, line },
                                   y + up, color, &p, link);
                at += w;
        }
}

/* ---- code ---- */

#define PADDING 16 /* dp */

float rich_code_height(const VulkUI *ui, const char *s)
{
        int lines = 1;

        for (; *s; ++s)
                lines += *s == '\n';
        return (float)lines * vulkui_line_height(ui, VULKUI_CODE) +
               2 * vulkui_dp(ui, PADDING);
}

/* they all have the same width */
static float longest_line(const VulkUI *ui, const char *s)
{
        Look look = { PLAIN, 0 };
        int n = 0, longest = 0;

        while (*(s = skip_marks(s, &look))) {
                if (*s == '\n')
                        n = 0;
                else if ((*s & 0xC0) != 0x80)
                        ++n;
                if (n > longest)
                        longest = n;
                ++s;
        }
        return (float)longest * vulkui_text_width(ui, VULKUI_CODE, "0");
}

bool rich_code(VulkUI *ui, VulkUIID id, VulkUIRect r, const char *s, int *link)
{
        const VulkUITheme *t = vulkui_theme(ui);
        const VulkUIFrame *f = vulkui_current_frame(ui);
        float line = vulkui_line_height(ui, VULKUI_CODE), x, y, width;
        float up = (line + vulkui_text_size(ui, VULKUI_CODE) * 0.72f) / 2;
        float pad = vulkui_dp(ui, PADDING), button = vulkui_dp(ui, 40);
        VulkUIID piece = vulkui_sub_id(id, 1);
        Look look = { PLAIN, 0 };
        VulkUIRow row;
        VulkUIRect all;
        bool copy;
        Piece p;

        vulkui_draw_rect(ui, r, vulkui_dp(ui, 12), t->surface_container);
        vulkui_push_round_clip(ui, r, vulkui_dp(ui, 12));
        row = vulkui_scroll_row_begin(ui, id, r, 0);
        width = longest_line(ui, s) + 2 * pad;
        all = vulkui_next_in_row(&row, width > r.w ? width : r.w);
        x = all.x + pad;
        for (y = r.y + pad; *s && y < f->height; y += line) {
                const char *end = strchr(s, '\n');

                x = all.x + pad;
                while (*s && *s != '\n') {
                        float w;

                        s = next_piece(s, &look, true, &p);
                        w = width_of(ui, VULKUI_CODE, &p);
                        if (y + line > 0 && p.n > 0)
                                draw_piece(ui, piece, VULKUI_CODE,
                                           (VulkUIRect){ x, y, w, line },
                                           y + up, t->on_surface, &p, link);
                        ++piece;
                        x += w;
                }
                if (!end)
                        break;
                s = end + 1;
        }
        vulkui_scroll_row_end(ui, id, &row);
        r.x += r.w - button - vulkui_dp(ui, 4);
        r.y += vulkui_dp(ui, 4);
        r.w = r.h = button;
        /* the code may go under it */
        vulkui_draw_rect(ui, r, button / 2, t->surface_container);
        copy = m3_icon_button(ui, vulkui_sub_id(id, 0), r,
                              VULKUI_ICON_CONTENT_COPY, NULL);
        vulkui_pop_clip(ui);
        return copy;
}

char *rich_plain(const char *s)
{
        char *out = malloc(strlen(s) + 1), *to = out;
        Look look;

        while (out && *(s = skip_marks(s, &look)))
                *to++ = *s++;
        if (out)
                *to = '\0';
        return out;
}
