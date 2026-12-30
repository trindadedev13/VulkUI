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
        return look.mark == BOLD;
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
                color = t->secondary;
        else if (p->look.mark == KEYWORD)
                color = t->tertiary;
        else if (p->look.link)
                color = t->primary;
        vulkui_text(ui, font_of(f, p->look), r.x, baseline, color, p->text,
                    is_bold(p->look));
        if (!p->look.link)
                return;
        if (vulkui_clicked(ui, id, r))
                *link = p->look.link;
        /* the names in the code would be too many lines */
        if ((f != VULKUI_CODE && p->look.mark != CODE) ||
            vulkui_is_hovered(ui, id) || vulkui_is_held(ui, id)) {
                r.y = baseline + vulkui_dp(ui, 3);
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
                /* not the space where a line ends */
                if (draw && (!new_word || at + w + word_width(ui, f, s, look) <=
                                                  width))
                        draw_piece(ui, id, f, (VulkUIRect){ x + at, y, w, line },
                                   y + up, color, &p, link);
                at += w;
        }
}

float rich_width(const VulkUI *ui, VulkUIFont f, const char *s)
{
        Look look = { PLAIN, 0 };
        float w = 0;
        Piece p;

        for (;;) {
                s = next_piece(s, &look, true, &p);
                if (p.n == 0)
                        return w;
                w += width_of(ui, f, &p);
        }
}

/* ---- code ----
 *
 * All the letters are as wide, so it is measured in columns. If there is room it
 * goes sideways; in a phone, the long lines continue under themselves. */

#define PADDING 18 /* dp */
#define BUTTON 36 /* dp */

typedef struct Code {
        VulkUIRect r; /* without the padding, and as if it was not moved */
        VulkUIID id; /* of the next link */
        float letter, line;
        int columns; /* 0: no limit */
        int row, column;
        int widest;
} Code;

static int letters(const char *s)
{
        int n = 0;

        for (; *s; ++s)
                n += (*s & 0xC0) != 0x80;
        return n;
}

static Code code_start(const VulkUI *ui, VulkUIRect r)
{
        float pad = vulkui_dp(ui, PADDING);
        Code c = { 0 };

        /* the width of a text is in whole pixels, and the one of a letter not */
        c.letter = vulkui_text_width(ui, VULKUI_CODE,
                                     "0000000000000000000000000000000000000000"
                                     "000000000000000000000000") /
                   64;
        c.line = vulkui_line_height(ui, VULKUI_CODE);
        c.r = (VulkUIRect){ r.x + pad, r.y + pad, r.w - 2 * pad, 0 };
        if (r.w < vulkui_dp(ui, 480)) {
                c.columns = (int)(c.r.w / c.letter);
                c.r.y += vulkui_dp(ui, BUTTON); /* the button is over it */
        }
        return c;
}

/* until the next space */
static int word_letters(const char *s, Look look)
{
        int n = 0;
        Piece p;

        for (;;) {
                s = next_piece(s, &look, false, &p);
                if (p.n == 0 || p.text[0] == ' ')
                        return n;
                n += letters(p.text);
        }
}

/* where a line continues */
static void code_continue(Code *c, int indent)
{
        indent += 4;
        ++c->row;
        c->column = indent < c->columns / 2 ? indent : c->columns / 2;
}

static void code_piece(VulkUI *ui, Code *c, const Piece *p, bool draw, int *link)
{
        const VulkUIFrame *f = vulkui_current_frame(ui);
        float up = (c->line + vulkui_text_size(ui, VULKUI_CODE) * 0.72f) / 2;
        int n = letters(p->text);
        VulkUIRect r = { c->r.x + (float)c->column * c->letter,
                         c->r.y + (float)c->row * c->line,
                         (float)n * c->letter, c->line };

        if (draw && r.y + r.h > 0 && r.y < f->height)
                draw_piece(ui, c->id, VULKUI_CODE, r, r.y + up,
                           vulkui_theme(ui)->on_surface, p, link);
        ++c->id;
        c->column += n;
        if (c->column > c->widest)
                c->widest = c->column;
}

/* one line of the program; returns what comes after it */
static const char *code_line(VulkUI *ui, Code *c, const char *s, Look *look,
                             bool draw, int *link)
{
        bool new_word = false; /* the first one goes where it is */
        int indent;
        Piece p;

        s = skip_marks(s, look);
        indent = (int)strspn(s, " ");
        s += indent;
        if (c->columns && indent >= 8) /* there is not that much room */
                indent /= 2;
        c->column = indent;
        for (;;) {
                s = skip_marks(s, look);
                if (!*s || *s == '\n')
                        return s;
                if (c->columns && new_word && *s != ' ' &&
                    c->column + word_letters(s, *look) > c->columns)
                        code_continue(c, indent);
                s = next_piece(s, look, !c->columns, &p);
                new_word = p.text[0] == ' ';
                /* a word that is too long is cut anywhere */
                while (c->columns && !new_word &&
                       c->column + letters(p.text) > c->columns) {
                        int fit = c->columns - c->column;
                        Piece first = p;

                        if (fit > 0) {
                                first.text[fit] = '\0';
                                code_piece(ui, c, &first, draw, link);
                                memmove(p.text, p.text + fit,
                                        strlen(p.text + fit) + 1);
                        }
                        code_continue(c, indent);
                }
                code_piece(ui, c, &p, draw, link);
        }
}

static void code_all(VulkUI *ui, Code *c, const char *s, bool draw, int *link)
{
        Look look = { PLAIN, 0 };

        while (*(s = code_line(ui, c, s, &look, draw, link))) {
                ++s;
                ++c->row;
        }
}

float rich_code_height(VulkUI *ui, float width, const char *s)
{
        Code c = code_start(ui, (VulkUIRect){ 0, 0, width, 0 });
        int link;

        code_all(ui, &c, s, false, &link);
        return c.r.y + (float)(c.row + 1) * c.line + vulkui_dp(ui, PADDING);
}

bool rich_code(VulkUI *ui, VulkUIID id, VulkUIRect r, const char *s, int *link)
{
        const VulkUITheme *t = vulkui_theme(ui);
        float radius = vulkui_dp(ui, 16), space = vulkui_dp(ui, 8);
        VulkUIID button = vulkui_sub_id(id, 0);
        Code c = code_start(ui, r);
        VulkUIID all = vulkui_sub_id(id, 1);
        bool copy = false, seen = c.columns > 0;

        vulkui_draw_rect(ui, r, radius, t->surface_container_low);
        vulkui_push_round_clip(ui, r, radius);
        vulkui_clicked(ui, all, r); /* only to know where the mouse is */
        seen |= vulkui_is_hovered(ui, all) || vulkui_is_hovered(ui, button);
        c.id = id + 1;
        if (c.columns) {
                code_all(ui, &c, s, true, link);
        } else {
                VulkUIRow row = vulkui_scroll_row_begin(ui, id, r, 0);
                float all;

                c.r.x += row.x - r.x;
                code_all(ui, &c, s, true, link);
                all = (float)c.widest * c.letter + 2 * vulkui_dp(ui, PADDING);
                vulkui_next_in_row(&row, all > r.w ? all : r.w);
                vulkui_scroll_row_end(ui, id, &row);
        }
        /* with a mouse, only while it is over the code */
        if (seen) {
                float w = vulkui_text_width(ui, FONT_SIDE, "Copy") +
                          2 * vulkui_dp(ui, 14);

                r = (VulkUIRect){ r.x + r.w - w - space, r.y + space, w,
                                  vulkui_dp(ui, BUTTON) };
                vulkui_draw_rect(ui, r, r.h / 2, t->secondary_container);
                vulkui_draw_state(ui, button, r, r.h / 2,
                                  t->on_secondary_container);
                vulkui_text_center(ui, FONT_SIDE, r, t->on_secondary_container,
                                   "Copy", false);
                copy = vulkui_clicked(ui, button, r);
        }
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
