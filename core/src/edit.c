/* SPDX-License-Identifier: GPL-3.0-only */
/* The text being typed. Only one field at a time has it: the focus.
 *
 * What is typed goes to a copy, because the text of the program is only within
 * reach when the field is drawn. */
#include <math.h>
#include <string.h>

#include "internal.h"

#define BLINK 0.5 /* seconds */
#define BULLET "\xe2\x80\xa2"

/* length of the longest beginning of s that fits, without cutting a character */
static size_t fit(const char *s, size_t length, size_t max)
{
        if (length <= max)
                return length;
        while (max > 0 && ((unsigned char)s[max] & 0xC0) == 0x80)
                --max;
        return max;
}

static size_t previous(const char *s, size_t i)
{
        while (i > 0 && ((unsigned char)s[--i] & 0xC0) == 0x80)
                ;
        return i;
}

static size_t next(const char *s, size_t i)
{
        if (s[i] != '\0')
                ++i;
        while (((unsigned char)s[i] & 0xC0) == 0x80)
                ++i;
        return i;
}

static void set_text(VulkUIEdit *e, const char *text, size_t cursor)
{
        size_t n = fit(text, strlen(text), e->size - 1);

        memmove(e->text, text, n);
        e->text[n] = '\0';
        e->cursor = fit(e->text, cursor, n);
}

/* ---- for who has the keyboard ---- */

bool vulkui_editing(const VulkUI *ui, VulkUIEditing *out)
{
        const VulkUIEdit *e = &ui->edit;

        if (e->id == 0)
                return false;
        out->id = e->id;
        out->text = e->text;
        out->cursor = e->cursor;
        out->max_length = e->size - 1;
        out->kind = e->kind;
        out->lines = e->lines || e->own_text;
        out->revision = e->revision;
        out->own_text = e->own_text;
        return true;
}

void vulkui_edit_set(VulkUI *ui, const char *text, size_t cursor)
{
        VulkUIEdit *e = &ui->edit;

        if (e->id == 0)
                return;
        if (e->own_text) {
                vulkui_typing_set(ui, text, cursor);
                return;
        }
        if (strcmp(e->text, text) != 0)
                e->changed = true;
        set_text(e, text, cursor);
}

void vulkui_edit_insert(VulkUI *ui, const char *text)
{
        VulkUIEdit *e = &ui->edit;
        size_t length = strlen(e->text);
        size_t n = strcspn(text, e->lines ? "\r" : "\r\n");

        if (e->id != 0 && e->own_text)
                vulkui_typing_insert(ui, text);
        if (e->id == 0 || e->own_text || length >= e->size - 1)
                return;
        n = fit(text, n, e->size - 1 - length);
        if (n == 0)
                return;
        memmove(e->text + e->cursor + n, e->text + e->cursor,
                length - e->cursor + 1);
        memcpy(e->text + e->cursor, text, n);
        e->cursor += n;
        e->changed = true;
}

static void erase(VulkUIEdit *e, size_t from, size_t to)
{
        if (from == to)
                return;
        memmove(e->text + from, e->text + to, strlen(e->text + to) + 1);
        e->cursor = from;
        e->changed = true;
}

void vulkui_edit_key(VulkUI *ui, VulkUIKey key)
{
        VulkUIEdit *e = &ui->edit;

        if (e->id == 0)
                return;
        if (e->own_text) {
                vulkui_key(ui, key, 0);
                return;
        }
        switch (key) {
        case VULKUI_KEY_BACKSPACE:
                erase(e, previous(e->text, e->cursor), e->cursor);
                break;
        case VULKUI_KEY_DELETE:
                erase(e, e->cursor, next(e->text, e->cursor));
                break;
        case VULKUI_KEY_LEFT:
                e->cursor = previous(e->text, e->cursor);
                break;
        case VULKUI_KEY_RIGHT:
                e->cursor = next(e->text, e->cursor);
                break;
        case VULKUI_KEY_HOME:
                e->cursor = 0;
                break;
        case VULKUI_KEY_END:
                e->cursor = strlen(e->text);
                break;
        case VULKUI_KEY_ENTER:
                if (e->lines)
                        vulkui_edit_insert(ui, "\n");
                else
                        vulkui_focus(ui, 0);
                break;
        case VULKUI_KEY_UP:
                ++e->up;
                break;
        case VULKUI_KEY_DOWN:
                --e->up;
                break;
        default:
                break;
        }
}

/* ---- focus ---- */

void vulkui_focus(VulkUI *ui, VulkUIID id)
{
        ui->edit.wanted = id;
        if (id == 0)
                ui->edit.id = 0;
        else
                vulkui_animate(ui);
}

void vulkui_edit_begin(VulkUI *ui, bool moved)
{
        ui->edit.seen = ui->edit.taken = false;
        if (moved)
                ui->edit.reveal = true;
}

void vulkui_edit_end(VulkUI *ui)
{
        VulkUIEdit *e = &ui->edit;
        /* the tap may be what gave it the focus */
        bool tap = ui->real.released && !e->taken && ui->held != e->id &&
                   fabsf(ui->real.y - ui->press_y) < vulkui_dp(ui, 10);

        /* a tap somewhere else, or the field is gone */
        if ((tap && !e->own_text) || !e->seen)
                e->id = 0;
        e->typed = false;
}

static void take_focus(VulkUIEdit *e, VulkUIID id, const char *text,
                       size_t size, const VulkUIEditor *o)
{
        e->id = id;
        e->own_text = false;
        e->wanted = 0;
        e->taken = true;
        e->kind = o->kind;
        e->lines = o->lines;
        e->up = 0;
        e->size = size < sizeof e->text ? size : sizeof e->text;
        e->changed = false;
        e->reveal = true;
        e->scroll = 0;
        set_text(e, text, strlen(text));
        ++e->revision;
}

/* text and what is being edited become the same; true if text changed */
static bool sync(VulkUIEdit *e, char *text, size_t size)
{
        if (e->changed) {
                e->changed = false;
                if (strcmp(text, e->text) == 0)
                        return false;
                memcpy(text, e->text, fit(e->text, strlen(e->text), size - 1));
                text[fit(e->text, strlen(e->text), size - 1)] = '\0';
                return true;
        }
        if (strcmp(text, e->text) != 0) { /* the program changed it */
                set_text(e, text, strlen(text));
                ++e->revision;
        }
        return false;
}

/* ---- the field ---- */

/* what is seen, and where each part of it is */
typedef struct Shown {
        char dots[VULKUI_TEXT_MAX * 3 + 1]; /* of a password */
        const char *text;
        size_t cursor; /* in the text above */
        VulkUIFont font;
        float width, height; /* of a line */
        bool password, lines;
} Shown;

static size_t to_dots(const char *s, size_t bytes)
{
        size_t i, n = 0;

        for (i = 0; i < bytes; i = next(s, i))
                n += sizeof BULLET - 1;
        return n;
}

static size_t from_dots(const char *s, size_t bytes)
{
        size_t i = 0;

        for (; bytes > 0 && s[i]; bytes -= sizeof BULLET - 1)
                i = next(s, i);
        return i;
}

static void show(const VulkUI *ui, Shown *w, const char *text, size_t cursor,
                 float width, const VulkUIEditor *o)
{
        w->text = text;
        w->cursor = cursor;
        w->font = o->font;
        w->width = width;
        w->height = vulkui_line_height(ui, o->font);
        w->password = o->password;
        w->lines = o->lines;
        if (o->password && strlen(text) < VULKUI_TEXT_MAX) {
                size_t i, n = to_dots(text, strlen(text));

                for (i = 0; i < n; i += sizeof BULLET - 1)
                        memcpy(w->dots + i, BULLET, sizeof BULLET - 1);
                w->dots[n] = '\0';
                w->text = w->dots;
                w->cursor = to_dots(text, cursor);
        }
}

/* the end of the line that starts at start, and the start of the next one */
static size_t line_end(const VulkUI *ui, const Shown *w, size_t start,
                       size_t *next_start)
{
        const char *s = w->text + start;
        size_t n;

        if (!w->lines) {
                *next_start = strlen(w->text);
                return *next_start;
        }
        n = vulkui_next_line(ui, w->font, w->width, &s, false);
        *next_start = (size_t)(s - w->text);
        return start + n;
}

/* the line of the cursor and where that line starts */
static int cursor_line(const VulkUI *ui, const Shown *w, size_t *start)
{
        size_t at = 0, after, length = strlen(w->text);
        int line = 0;

        for (*start = 0; at < length || line == 0; ++line) {
                line_end(ui, w, at, &after);
                *start = at;
                if (w->cursor < after || after >= length)
                        break;
                at = after;
        }
        /* a line break at the end starts one more */
        if (w->lines && length > 0 && w->text[length - 1] == '\n' &&
            w->cursor == length) {
                *start = length;
                ++line;
        }
        return line;
}

/* the position in a line that is closest to x */
static size_t closest(const VulkUI *ui, const Shown *w, int line, float x)
{
        size_t start = 0, after, end, i, length = strlen(w->text);

        for (end = line_end(ui, w, 0, &after); line > 0 && after < length;
             --line) {
                start = after;
                end = line_end(ui, w, start, &after);
        }
        if (line > 0) /* under the last one, that ends with a line break */
                return length;
        for (i = start; i < end;) {
                size_t j = next(w->text, i);
                float middle = (vulkui_width_n(ui, w->font, w->text + start,
                                               i - start, false) +
                                vulkui_width_n(ui, w->font, w->text + start,
                                               j - start, false)) /
                               2;

                if (x < middle)
                        break;
                i = j;
        }
        return i;
}

static void draw_lines(VulkUI *ui, const Shown *w, VulkUIRect r,
                       VulkUIColor color)
{
        size_t at = 0, length = strlen(w->text);

        while (at < length) {
                size_t start = at, end = line_end(ui, w, at, &at);

                vulkui_text_n(ui, w->font, r.x,
                              vulkui_baseline(ui, w->font, r.y, w->height),
                              color, w->text + start, end - start, false);
                r.y += w->height;
        }
}

static void draw_cursor(VulkUI *ui, float x, float y, float height,
                        VulkUIColor color)
{
        VulkUIEdit *e = &ui->edit;
        double age;
        VulkUIRect r = { x, y, vulkui_dp(ui, 2), height };

        if (e->last_cursor != e->cursor || e->taken) {
                e->last_cursor = e->cursor;
                e->since = ui->frame.time;
        }
        age = fmod(ui->frame.time - e->since, 2 * BLINK);
        if (ui->still || age < BLINK)
                vulkui_draw_rect(ui, r, 0, color);
        if (!ui->still)
                vulkui_animate_after(
                        ui, (float)((age < BLINK ? BLINK : 2 * BLINK) - age));
}

/* long texts move, to keep the cursor in sight; the end of the text never
 * leaves the end of the field */
static float follow(float scroll, float from, float to, float size, float all)
{
        scroll = fminf(scroll, fmaxf(0, all - size));
        return fmaxf(0, fminf(fmaxf(scroll, to - size), from));
}

static void draw_focused(VulkUI *ui, Shown *w, VulkUIRect r, bool clicked,
                         const VulkUIEditor *o)
{
        VulkUIEdit *e = &ui->edit;
        float margin = vulkui_dp(ui, 2), at;
        VulkUIRect clip = { r.x - margin, r.y, r.w + 2 * margin, r.h };
        size_t start;
        int line = cursor_line(ui, w, &start), go = line - e->up;

        at = vulkui_width_n(ui, w->font, w->text + start, w->cursor - start,
                            false);
        if (clicked) {
                at = ui->touch.x - r.x + (w->lines ? 0 : e->scroll);
                go = w->lines ? (int)((ui->touch.y - r.y + e->scroll) /
                                      w->height) :
                                0;
        }
        if (go != line || clicked) {
                size_t to = go < 0 ? 0 : closest(ui, w, go, at);

                w->cursor = to;
                e->cursor = w->password ? from_dots(e->text, to) : to;
                ++e->revision;
                line = cursor_line(ui, w, &start);
                at = vulkui_width_n(ui, w->font, w->text + start,
                                    w->cursor - start, false);
        }
        e->up = 0;
        at = fminf(at, w->lines ? r.w : at);
        if (w->lines) {
                e->scroll = follow(e->scroll, (float)line * w->height,
                                   (float)(line + 1) * w->height, r.h,
                                   (float)(line + 1) * w->height);
                r.y -= e->scroll;
        } else {
                e->scroll = follow(e->scroll, at, at, r.w,
                                   vulkui_width_n(ui, w->font, w->text,
                                                  strlen(w->text), false));
                r.x -= e->scroll;
        }
        vulkui_push_clip(ui, clip);
        draw_lines(ui, w, r, o->color);
        draw_cursor(ui, r.x + at, r.y + (float)line * w->height, w->height,
                    o->cursor);
        vulkui_pop_clip(ui);
}

bool vulkui_editor(VulkUI *ui, VulkUIID id, VulkUIRect r, char *text,
                   size_t size, const VulkUIEditor *o)
{
        VulkUIEdit *e = &ui->edit;
        const VulkUIRect box = o->touch.w > 0 ? o->touch : r;
        bool clicked = vulkui_clicked(ui, id, box) && !o->disabled;
        bool changed = false;
        Shown w;

        if (size == 0)
                return false;
        if (o->disabled && e->id == id)
                e->id = 0;
        if (e->id != id && (clicked || (e->wanted == id && !o->disabled)))
                take_focus(e, id, text, size, o);
        else if (e->id == id)
                changed = sync(e, text, size);

        if (!o->lines) {
                float height = vulkui_line_height(ui, o->font);

                r.y += (r.h - height) / 2;
                r.h = height;
        }
        if (e->id != id) {
                show(ui, &w, text, 0, r.w, o);
                vulkui_push_clip(ui, r);
                draw_lines(ui, &w, r, o->color);
                vulkui_pop_clip(ui);
                return changed;
        }
        e->seen = true;
        if (e->reveal) {
                e->reveal = false;
                vulkui_reveal(ui, box);
        }
        show(ui, &w, e->text, e->cursor, r.w, o);
        draw_focused(ui, &w, r, clicked, o);
        return changed;
}
