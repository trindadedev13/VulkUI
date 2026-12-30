/* SPDX-License-Identifier: GPL-3.0-only */
/* Keys, the clipboard, and what is typed in widgets that keep their own text.
 * Those only show the keyboard a part of it, that is copied to edit.text: what
 * comes back is compared with it to know what was typed. */
#include <stdlib.h>
#include <string.h>

#include "internal.h"

/* ---- keys ---- */

void vulkui_key(VulkUI *ui, int key, unsigned mods)
{
        const VulkUIEdit *e = &ui->edit;

        ui->key = key;
        ui->key_mods = mods;
        if (e->id == 0 || e->own_text)
                return;
        if (key == 'V' && mods == VULKUI_CTRL)
                vulkui_edit_insert(ui, vulkui_clipboard(ui));
        else if (key <= VULKUI_KEY_DOWN && !(mods & (VULKUI_CTRL | VULKUI_ALT)))
                vulkui_edit_key(ui, (VulkUIKey)key);
        else
                return;
        ui->key = -1;
}

static void use_key(VulkUI *ui)
{
        if (ui->key == VULKUI_KEY_ESCAPE)
                ui->back = false;
        ui->key = -1;
}

bool vulkui_shortcut(VulkUI *ui, int key, unsigned mods)
{
        if (ui->key != key || ui->key_mods != mods || ui->muted || key < 0)
                return false;
        use_key(ui);
        return true;
}

/* ---- clipboard ---- */

void vulkui_connect_clipboard(VulkUI *ui, const VulkUIClipboard *c)
{
        ui->clipboard = *c;
}

static bool keep(VulkUI *ui, const char *text)
{
        size_t size = strlen(text) + 1;
        char *copy = malloc(size);

        if (!copy)
                return false;
        memcpy(copy, text, size);
        free(ui->copied);
        ui->copied = copy;
        return true;
}

const char *vulkui_clipboard(VulkUI *ui)
{
        if (ui->clipboard.get) {
                free(ui->copied);
                ui->copied = ui->clipboard.get(ui->clipboard.arg);
        }
        return ui->copied ? ui->copied : "";
}

void vulkui_set_clipboard(VulkUI *ui, const char *text)
{
        if (keep(ui, text) && ui->clipboard.set)
                ui->clipboard.set(ui->clipboard.arg, ui->copied);
}

/* ---- typing ---- */

bool vulkui_typing(VulkUI *ui, VulkUIID id, VulkUIInput input)
{
        VulkUIEdit *e = &ui->edit;

        if (e->wanted == id && id != 0) {
                e->wanted = 0;
                e->taken = true;
                if (e->id != id) {
                        e->id = id;
                        e->own_text = true;
                        e->typed = e->changed = false;
                        e->size = sizeof e->text;
                        e->text[0] = '\0';
                        e->cursor = 0;
                        ++e->revision;
                }
        }
        if (e->id != id)
                return false;
        if (e->kind != input) {
                e->kind = input;
                ++e->revision;
        }
        e->seen = true;
        return true;
}

void vulkui_typing_near(VulkUI *ui, VulkUIID id, const char *text, size_t n,
                        size_t cursor)
{
        VulkUIEdit *e = &ui->edit;
        const char *zero = memchr(text, '\0', n);

        if (e->id != id || !e->own_text)
                return;
        if (zero)
                n = (size_t)(zero - text);
        if (n > sizeof e->text - 1)
                n = sizeof e->text - 1;
        while (n > 0 && n == sizeof e->text - 1 && (text[n] & 0xC0) == 0x80)
                --n;
        cursor = cursor < n ? cursor : n;
        if (e->cursor == cursor && strlen(e->text) == n &&
            memcmp(e->text, text, n) == 0)
                return;
        memcpy(e->text, text, n);
        e->text[n] = '\0';
        e->cursor = cursor;
        ++e->revision;
}

static bool set_news(VulkUIEdit *e, const char *text, size_t n)
{
        char *copy = malloc(n + 1);

        if (!copy)
                return false;
        memcpy(copy, text, n);
        copy[n] = '\0';
        free(e->news_text);
        e->news_text = copy;
        e->news = (VulkUITyped){ .text = copy, .key = -1 };
        e->typed = true;
        return true;
}

static bool is_inside(char c) /* of a character */
{
        return ((unsigned char)c & 0xC0) == 0x80;
}

static int count(const char *s, size_t n)
{
        int k = 0;

        while (n-- > 0)
                k += !is_inside(*s++);
        return k;
}

/* the keyboard changed the text near the cursor */
void vulkui_typing_set(VulkUI *ui, const char *text, size_t cursor)
{
        VulkUIEdit *e = &ui->edit;
        size_t old = strlen(e->text), n = strlen(text);
        size_t before = 0, after = 0, end;

        n = n < sizeof e->text - 1 ? n : sizeof e->text - 1;
        cursor = cursor < n ? cursor : n;
        /* what is the same at both ends was not touched */
        while (before < e->cursor && before < n &&
               e->text[before] == text[before])
                ++before;
        while (before > 0 &&
               (is_inside(e->text[before]) || is_inside(text[before])))
                --before;
        while (after < old - e->cursor && after < n - before &&
               e->text[old - 1 - after] == text[n - 1 - after])
                ++after;
        while (after > 0 && is_inside(text[n - after]))
                --after;
        end = n - after;
        if (!set_news(e, text + before, end - before))
                return;
        e->news.before = e->cursor - before;
        e->news.after = old - after - e->cursor;
        e->news.move = cursor < end ? -count(text + cursor, end - cursor) :
                                      count(text + end, cursor - end);
        memmove(e->text, text, n);
        e->text[n] = '\0';
        e->cursor = cursor;
        e->typed = e->news.before + e->news.after > 0 || end > before ||
                   e->news.move != 0;
}

void vulkui_typing_insert(VulkUI *ui, const char *text)
{
        if (*text)
                set_news(&ui->edit, text, strlen(text));
}

bool vulkui_typed(VulkUI *ui, VulkUIID id, VulkUITyped *out)
{
        VulkUIEdit *e = &ui->edit;

        if (e->id != id || !e->own_text || ui->muted)
                return false;
        if (e->typed) {
                e->typed = false;
                *out = e->news;
                return true;
        }
        if (ui->key < 0)
                return false;
        *out = (VulkUITyped){ .text = "",
                              .key = ui->key,
                              .mods = ui->key_mods };
        use_key(ui);
        return true;
}
