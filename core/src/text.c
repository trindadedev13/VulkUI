/* SPDX-License-Identifier: GPL-3.0-only */
/* Text: each letter is drawn once into a texture, the atlas, in each size and
 * weight, when it is needed for the first time. */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "font.h"
#include "icons_data.h"
#include "internal.h"

#define ATLAS_WIDTH 2048
#define ATLAS_FIRST_HEIGHT 256
#define ATLAS_MAX_HEIGHT 4096
/* larger letters are scaled up, instead of taking half of the atlas */
#define MAX_SIZE 320 /* pixels */
#define SMALL_SIZE 26 /* pixels; these also go between two pixels */
#define KERN_CACHE 1024
#define FAKE_BOLD 0.022f /* of the size, for 200 units of weight */

static const VulkUITextStyle default_styles[VULKUI_STYLE_COUNT] = {
        [VULKUI_FONT_TITLE] = { 30, 40, 0, 400, 500 },
        [VULKUI_FONT_HEADING] = { 24, 32, 0, 400, 500 },
        [VULKUI_FONT_BUTTON] = { 17, 24, 0, 400, 500 },
        [VULKUI_FONT_BODY] = { 15, 20, 0, 400, 500 },
        [VULKUI_FONT_LABEL] = { 13, 18, 0, 400, 500 },
        [VULKUI_DISPLAY_LARGE] = { 57, 64, -0.2f, 400, 500 },
        [VULKUI_DISPLAY_MEDIUM] = { 45, 52, 0, 400, 500 },
        [VULKUI_DISPLAY_SMALL] = { 36, 44, 0, 400, 500 },
        [VULKUI_HEADLINE_LARGE] = { 32, 40, 0, 400, 500 },
        [VULKUI_HEADLINE_MEDIUM] = { 28, 36, 0, 400, 500 },
        [VULKUI_HEADLINE_SMALL] = { 24, 32, 0, 400, 500 },
        [VULKUI_TITLE_LARGE] = { 22, 28, 0, 400, 500 },
        [VULKUI_TITLE_MEDIUM] = { 16, 24, 0.2f, 500, 700 },
        [VULKUI_TITLE_SMALL] = { 14, 20, 0.1f, 500, 700 },
        [VULKUI_BODY_LARGE] = { 16, 24, 0.5f, 400, 500 },
        [VULKUI_BODY_MEDIUM] = { 14, 20, 0.2f, 400, 500 },
        [VULKUI_BODY_SMALL] = { 12, 16, 0.4f, 400, 500 },
        [VULKUI_LABEL_LARGE] = { 14, 20, 0.1f, 500, 700 },
        [VULKUI_LABEL_MEDIUM] = { 12, 16, 0.5f, 500, 700 },
        [VULKUI_LABEL_SMALL] = { 11, 16, 0.5f, 500, 700 },
        [VULKUI_CODE] = { 13, 20, 0, 400, 700 },
        [VULKUI_GLASS_LARGE_TITLE] = { 34, 41, 0, 400, 700 },
        [VULKUI_GLASS_TITLE] = { 28, 34, 0, 400, 700 },
        [VULKUI_GLASS_TITLE_2] = { 22, 28, 0, 400, 700 },
        [VULKUI_GLASS_TITLE_3] = { 20, 25, 0, 400, 600 },
        [VULKUI_GLASS_BODY] = { 17, 22, 0, 400, 600 },
        [VULKUI_GLASS_CALLOUT] = { 16, 21, 0, 400, 600 },
        [VULKUI_GLASS_SUBHEADLINE] = { 15, 20, 0, 400, 600 },
        [VULKUI_GLASS_FOOTNOTE] = { 13, 18, 0, 400, 600 },
        [VULKUI_GLASS_CAPTION] = { 12, 16, 0, 400, 600 },
        [VULKUI_GLASS_CAPTION_2] = { 11, 13, 0, 500, 600 },
};

enum {
        FACE_REGULAR,
        FACE_MEDIUM,
        FACE_BOLD,
        FACE_ICONS,
        FACE_MORE_ICONS, /* of the program */
        FACE_MONO,
        FACE_MONO_ITALIC, /* 7 at most: see get_glyph() */
        FACE_COUNT
};

/* what is in the atlas */
typedef struct Glyph {
        uint64_t key; /* 0: free */
        uint16_t x, y, w, h;
        int16_t left, top; /* from the origin of the letter */
} Glyph;

typedef struct Shelf {
        uint32_t y, h, x; /* x: where the next one goes */
} Shelf;

/* a row of letters is drawn with this */
typedef struct Pen {
        int face, weight;
        float bold; /* how much a letter without that weight has to grow */
        float size, spacing; /* pixels */
} Pen;

struct VulkUITextState {
        VulkUIFace *faces[FACE_COUNT];
        VulkUITextStyle styles[VULKUI_STYLE_COUNT];
        float ascent, descent;
        int unknown; /* the glyph of "?" */

        Glyph *glyphs; /* a hash table */
        size_t glyph_count, glyph_cap;
        Shelf *shelves;
        size_t shelf_count, shelf_cap;
        bool full; /* start again in the next frame */

        float *advances[10]; /* by weight / 100; for a size of 1 */
        struct {
                uint32_t pair;
                float value;
        } kerns[KERN_CACHE];
};

/* ---- life cycle ---- */

bool vulkui_text_create(VulkUI *ui, const VulkUIConfig *config)
{
        VulkUITextState *t = calloc(1, sizeof *t);
        int i;

        ui->text = t;
        if (!t)
                return false;
        t->faces[FACE_REGULAR] =
                vulkui_face_open(config->font, config->font_size);
        if (!t->faces[FACE_REGULAR])
                return false;
        t->faces[FACE_MEDIUM] =
                vulkui_face_open(config->medium.data, config->medium.size);
        t->faces[FACE_BOLD] =
                vulkui_face_open(config->bold.data, config->bold.size);
        t->faces[FACE_ICONS] =
                vulkui_face_open(vulkui_icons_ttf, sizeof vulkui_icons_ttf);
        t->faces[FACE_MORE_ICONS] =
                vulkui_face_open(config->icons.data, config->icons.size);
        t->faces[FACE_MONO] =
                vulkui_face_open(config->mono.data, config->mono.size);
        t->faces[FACE_MONO_ITALIC] = vulkui_face_open(config->mono_italic.data,
                                                      config->mono_italic.size);
        vulkui_face_metrics(t->faces[FACE_REGULAR], &t->ascent, &t->descent);
        t->unknown = vulkui_face_glyph(t->faces[FACE_REGULAR], '?');

        memcpy(t->styles, default_styles, sizeof t->styles);
        for (i = 0; i < VULKUI_FONT_COUNT; ++i) {
                float size = config->text_sizes[i];

                if (size <= 0)
                        continue;
                t->styles[i].line_height *= size / t->styles[i].size;
                t->styles[i].size = size;
        }
        return true;
}

void vulkui_text_destroy(VulkUI *ui)
{
        VulkUITextState *t = ui->text;
        int i;

        for (i = 0; t && i < FACE_COUNT; ++i)
                vulkui_face_close(t->faces[i]);
        for (i = 0; t && i < 10; ++i)
                free(t->advances[i]);
        if (t) {
                free(t->glyphs);
                free(t->shelves);
        }
        free(t);
        free(ui->atlas.pixels);
}

bool vulkui_text_reset(VulkUI *ui)
{
        VulkUITextState *t = ui->text;
        VulkUIAtlas *a = &ui->atlas;
        int i;

        /* what is not drawn again loses its letters */
        for (i = 0; i < ui->layer_count; ++i)
                if (ui->layers[i]->closing)
                        vulkui_list_clear(&ui->layers[i]->list);
        t->full = false;
        t->glyph_count = t->shelf_count = 0;
        if (t->glyphs)
                memset(t->glyphs, 0, t->glyph_cap * sizeof *t->glyphs);
        if (!a->pixels) {
                a->width = ATLAS_WIDTH;
                a->height = ATLAS_FIRST_HEIGHT;
                a->pixels = malloc((size_t)a->width * a->height);
                if (!a->pixels)
                        return false;
        }
        memset(a->pixels, 0, (size_t)a->width * a->height);
        a->dirty_top = 0;
        a->dirty_bottom = a->height;
        return true;
}

void vulkui_text_begin(VulkUI *ui)
{
        if (ui->text->full)
                vulkui_text_reset(ui);
}

VulkUITextStyle vulkui_text_style(const VulkUI *ui, VulkUIFont f)
{
        return ui->text->styles[f];
}

void vulkui_set_text_style(VulkUI *ui, VulkUIFont f, const VulkUITextStyle *s)
{
        ui->text->styles[f] = *s;
}

/* ---- atlas ---- */

/* twice as high, keeping what is there */
static bool grow_atlas(VulkUIAtlas *a)
{
        size_t size = (size_t)a->width * a->height;
        uint8_t *more;

        if (a->height * 2 > ATLAS_MAX_HEIGHT)
                return false;
        more = realloc(a->pixels, size * 2);
        if (!more)
                return false;
        memset(more + size, 0, size);
        a->pixels = more;
        a->height *= 2;
        /* the texture has to be another one */
        a->dirty_top = 0;
        a->dirty_bottom = a->height;
        return true;
}

/* The atlas is made of shelves: rows of things with about the same height. */
static bool find_room(VulkUI *ui, uint32_t w, uint32_t h, uint32_t *x,
                      uint32_t *y)
{
        VulkUITextState *t = ui->text;
        VulkUIAtlas *a = &ui->atlas;
        Shelf *best = NULL, *last;
        uint32_t top;
        size_t i;

        for (i = 0; i < t->shelf_count; ++i) {
                Shelf *s = &t->shelves[i];

                if (s->h >= h && s->h <= h + h / 4 + 2 &&
                    s->x + w <= a->width && (!best || s->h < best->h))
                        best = s;
        }
        if (!best) {
                last = t->shelf_count ? &t->shelves[t->shelf_count - 1] : NULL;
                top = last ? last->y + last->h : 0;
                while (top + h > a->height)
                        if (w > a->width || !grow_atlas(a))
                                return false;
                if (!vulkui_grow((void **)&t->shelves, &t->shelf_cap,
                                 t->shelf_count, sizeof *t->shelves))
                        return false;
                best = &t->shelves[t->shelf_count++];
                best->y = top;
                best->h = h;
                best->x = 0;
        }
        *x = best->x;
        *y = best->y;
        best->x += w;
        return true;
}

static uint64_t hash(uint64_t k)
{
        k ^= k >> 31;
        k *= 0x9E3779B97F4A7C15u;
        return k ^ k >> 29;
}

/* where the key is, or where it would go */
static Glyph *slot(const VulkUITextState *t, uint64_t key)
{
        size_t i = (size_t)hash(key) & (t->glyph_cap - 1);

        while (t->glyphs[i].key && t->glyphs[i].key != key)
                i = (i + 1) & (t->glyph_cap - 1);
        return &t->glyphs[i];
}

static bool more_slots(VulkUITextState *t)
{
        VulkUITextState old = *t;
        size_t i;

        if (t->glyph_count * 2 < t->glyph_cap)
                return true;
        t->glyph_cap = t->glyph_cap ? t->glyph_cap * 2 : 1024;
        t->glyphs = calloc(t->glyph_cap, sizeof *t->glyphs);
        if (!t->glyphs) {
                *t = old;
                return false;
        }
        for (i = 0; i < old.glyph_cap; ++i)
                if (old.glyphs[i].key)
                        *slot(t, old.glyphs[i].key) = old.glyphs[i];
        free(old.glyphs);
        return true;
}

/* makes the lines of a letter wider, to the right */
static bool embolden(VulkUIBitmap *b, float by)
{
        int more = (int)ceilf(by), w = b->width + more, x, y;
        uint8_t *out = calloc((size_t)w, (size_t)b->height);
        float part = by - floorf(by);

        if (!out)
                return false;
        for (y = 0; y < b->height; ++y) {
                const uint8_t *from = b->pixels + y * b->width;

                for (x = 0; x < w; ++x) {
                        float value = 0;
                        int k;

                        /* the last one it reaches, only in part */
                        for (k = 0; k <= more; ++k) {
                                float full = k == more && part > 0 ? part : 1;

                                if (x - k >= 0 && x - k < b->width)
                                        value = fmaxf(value,
                                                      full * from[x - k]);
                        }
                        out[y * w + x] = (uint8_t)(value + 0.5f);
                }
        }
        free(b->pixels);
        b->pixels = out;
        b->width = w;
        return true;
}

/* NULL if it does not fit. quarter: how far it is from a pixel, from 0 to 3. */
static const Glyph *get_glyph(VulkUI *ui, const Pen *pen, float size, int glyph,
                              int quarter)
{
        VulkUITextState *t = ui->text;
        uint64_t key = (uint64_t)1 << 63 | (uint64_t)pen->face << 60 |
                       (uint64_t)(pen->bold > 0) << 59 |
                       (uint64_t)(pen->weight / 100) << 54 |
                       (uint64_t)quarter << 52 |
                       (uint64_t)(size * 8 + 0.5f) << 32 | (uint32_t)glyph;
        VulkUIAtlas *a = &ui->atlas;
        VulkUIBitmap b;
        uint32_t x = 0, y = 0;
        Glyph *g;
        int row;

        if (!more_slots(t))
                return NULL;
        g = slot(t, key);
        if (g->key)
                return g;
        if (!vulkui_face_draw(t->faces[pen->face], glyph, pen->weight, size,
                              (float)quarter / 4, &b))
                return NULL;
        if (b.pixels && ((pen->bold > 0 && !embolden(&b, pen->bold * size)) ||
                         /* one pixel around it, for when it is scaled */
                         !find_room(ui, (uint32_t)b.width + 2,
                                    (uint32_t)b.height + 2, &x, &y))) {
                free(b.pixels);
                t->full = true;
                vulkui_animate(ui);
                return NULL;
        }
        for (row = 0; b.pixels && row < b.height; ++row)
                memcpy(a->pixels + (y + 1 + (uint32_t)row) * a->width + x + 1,
                       b.pixels + row * b.width, (size_t)b.width);
        if (b.pixels) {
                if (a->dirty_top >= a->dirty_bottom) {
                        a->dirty_top = y;
                        a->dirty_bottom = y + (uint32_t)b.height + 2;
                }
                a->dirty_top = y < a->dirty_top ? y : a->dirty_top;
                if (y + (uint32_t)b.height + 2 > a->dirty_bottom)
                        a->dirty_bottom = y + (uint32_t)b.height + 2;
        }
        g->key = key;
        g->x = (uint16_t)x;
        g->y = (uint16_t)y;
        g->w = (uint16_t)(b.pixels ? b.width + 2 : 0);
        g->h = (uint16_t)(b.pixels ? b.height + 2 : 0);
        g->left = (int16_t)(b.x - 1);
        g->top = (int16_t)(b.y - 1);
        ++t->glyph_count;
        free(b.pixels);
        return g;
}

/* ---- letters ---- */

static Pen choose_pen(const VulkUI *ui, VulkUIFont f, bool bold)
{
        const VulkUITextState *t = ui->text;
        const VulkUITextStyle *s = &t->styles[f];
        int weight = bold ? s->bold_weight : s->weight;
        Pen pen = { .face = FACE_REGULAR };

        pen.size = vulkui_dp_exact(ui, s->size);
        pen.spacing = vulkui_dp_exact(ui, s->spacing);
        if (f == VULKUI_CODE && t->faces[FACE_MONO]) {
                pen.face = FACE_MONO;
                if (vulkui_face_is_variable(t->faces[FACE_MONO]))
                        pen.weight = weight;
                else if (weight >= 500)
                        pen.bold = FAKE_BOLD * (float)(weight - 400) / 200;
                return pen;
        }
        if (weight >= 600 && t->faces[FACE_BOLD])
                pen.face = FACE_BOLD;
        else if (weight >= 500 && t->faces[FACE_MEDIUM])
                pen.face = FACE_MEDIUM;
        else if (vulkui_face_is_variable(t->faces[FACE_REGULAR]))
                pen.weight = weight < 100 ? 100 : weight > 900 ? 900 : weight;
        else if (weight >= 500)
                pen.bold = FAKE_BOLD * (float)(weight - 400) / 200;
        return pen;
}

/* reads one UTF-8 character */
static uint32_t next_char(const char **s)
{
        const unsigned char *p = (const unsigned char *)*s;
        uint32_t c = *p++;

        if (c >= 0xc0) {
                int extra = c >= 0xf0 ? 3 : c >= 0xe0 ? 2 : 1;

                c &= 0x3fu >> extra;
                while (extra-- > 0 && (*p & 0xc0) == 0x80)
                        c = c << 6 | (*p++ & 0x3f);
        }
        *s = (const char *)p;
        return c;
}

/* length in bytes of the character that starts at s */
static size_t char_length(const char *s)
{
        size_t n = 1;

        while ((s[n] & 0xc0) == 0x80)
                ++n;
        return n;
}

/* The pen changes if only the font of code has the character. */
static int glyph_of(const VulkUITextState *t, Pen *pen, uint32_t c)
{
        int g = vulkui_face_glyph(t->faces[pen->face], c < 32 ? '?' : c);

        if (g != 0)
                return g;
        if (pen->face < FACE_ICONS && t->faces[FACE_MONO]) {
                g = vulkui_face_glyph(t->faces[FACE_MONO], c);
                if (g != 0) {
                        pen->face = FACE_MONO;
                        pen->weight = 0;
                        return g;
                }
        }
        return pen->face == FACE_REGULAR ?
                       t->unknown :
                       vulkui_face_glyph(t->faces[pen->face], '?');
}

/* only what takes long is remembered */
static float advance_of(VulkUITextState *t, const Pen *pen, int glyph)
{
        const VulkUIFace *f = t->faces[pen->face];
        float **known = &t->advances[pen->weight / 100];
        int i, n = vulkui_face_glyph_count(f);

        /* those tables are of the regular one */
        if (pen->weight == 0 || pen->face == FACE_MONO)
                return vulkui_face_advance(f, glyph, pen->weight);
        if (!*known) {
                *known = malloc((size_t)n * sizeof **known);
                for (i = 0; *known && i < n; ++i)
                        (*known)[i] = -1;
        }
        if (!*known || glyph >= n)
                return vulkui_face_advance(f, glyph, pen->weight);
        if ((*known)[glyph] < 0)
                (*known)[glyph] = vulkui_face_advance(f, glyph, pen->weight);
        return (*known)[glyph];
}

static float kern_of(VulkUITextState *t, const Pen *pen, int a, int b)
{
        uint32_t pair = (uint32_t)pen->face << 30 ^ (uint32_t)a << 15 ^
                        (uint32_t)b;
        size_t i = (size_t)hash(pair) % KERN_CACHE;

        if (a == 0 || pen->face == FACE_MONO)
                return 0;
        if (t->kerns[i].pair != pair) {
                t->kerns[i].pair = pair;
                t->kerns[i].value = vulkui_face_kern(t->faces[pen->face], a, b);
        }
        return t->kerns[i].value;
}

/* what a character takes; last: the glyph before it, or 0 */
static float step_of(VulkUITextState *t, const Pen *pen, uint32_t c, int *last)
{
        Pen own = *pen;
        int g = glyph_of(t, &own, c), before = *last;

        if (own.face != pen->face) {
                *last = 0;
                return advance_of(t, &own, g) * pen->size + pen->spacing;
        }
        *last = g;
        return (advance_of(t, pen, g) + kern_of(t, pen, before, g)) *
                       pen->size +
               pen->spacing;
}

float vulkui_width_n(const VulkUI *ui, VulkUIFont f, const char *s, size_t n,
                     bool bold)
{
        const Pen pen = choose_pen(ui, f, bold);
        const char *end = s + n;
        float w = 0;
        int last = 0;

        while (s < end)
                w += step_of(ui->text, &pen, next_char(&s), &last);
        return w;
}

float vulkui_text_width_n(const VulkUI *ui, VulkUIFont f, const char *s,
                          size_t n)
{
        return vulkui_width_n(ui, f, s, n, false);
}

/* returns whether something was drawn */
static bool draw_glyph(VulkUI *ui, const Pen *pen, int glyph, float x, float y,
                       VulkUIColor color)
{
        float size = fminf(pen->size, MAX_SIZE), k = pen->size / size;
        int quarter = 0;
        const Glyph *g;
        VulkUIRect r;
        size_t before = ui->out->vertex_count;
        float uv[4];

        if (pen->size < SMALL_SIZE) {
                float at = floorf(x * 4 + 0.5f);

                quarter = (int)(at - 4 * floorf(at / 4));
                x = floorf(at / 4);
        } else {
                x = floorf(x + 0.5f);
        }
        g = get_glyph(ui, pen, size, glyph, quarter);
        if (!g || g->w == 0)
                return false;
        r.x = x + (float)g->left * k;
        r.y = y + (float)g->top * k;
        r.w = (float)g->w * k;
        r.h = (float)g->h * k;
        uv[0] = g->x;
        uv[1] = g->y;
        uv[2] = (float)(g->x + g->w);
        uv[3] = (float)(g->y + g->h);
        vulkui_draw_glyph(ui, r, uv, color);
        return ui->out->vertex_count != before;
}

/* so that vulkui_find_text() can find it */
static void remember(VulkUI *ui, const char *s, size_t n, size_t vertex,
                     size_t glyphs)
{
        VulkUIList *l = ui->out;
        VulkUIWritten *w;

        if (glyphs == 0 ||
            !vulkui_grow((void **)&l->written, &l->written_cap,
                         l->written_count, sizeof *l->written) ||
            !vulkui_reserve((void **)&l->letters, &l->letter_cap,
                            l->letter_count + n + 1, 1))
                return;
        w = &l->written[l->written_count++];
        w->text = l->letter_count;
        w->vertex = vertex;
        w->glyphs = glyphs;
        memcpy(l->letters + l->letter_count, s, n);
        l->letters[l->letter_count + n] = '\0';
        l->letter_count += n + 1;
}

void vulkui_text_n(VulkUI *ui, VulkUIFont f, float x, float y,
                   VulkUIColor color, const char *s, size_t n, bool bold)
{
        const Pen pen = choose_pen(ui, f, bold);
        const char *at = s, *end = s + n;
        size_t vertex = ui->out->vertex_count, glyphs = 0;
        int last = 0;

        if (color >> 24 == 0)
                return;
        x = pen.size < SMALL_SIZE ? x : floorf(x + 0.5f);
        y = floorf(y + 0.5f);
        while (at < end) {
                Pen own = pen;
                int g = glyph_of(ui->text, &own, next_char(&at));

                if (own.face != pen.face)
                        last = 0;
                x += kern_of(ui->text, &own, last, g) * pen.size;
                glyphs += draw_glyph(ui, &own, g, x, y, color);
                x += advance_of(ui->text, &own, g) * pen.size + pen.spacing;
                last = own.face == pen.face ? g : 0;
        }
        remember(ui, s, n, vertex, glyphs);
}

/* ---- text in a grid ---- */

static int mono_face(const VulkUITextState *t, unsigned style)
{
        if ((style & VULKUI_MONO_ITALIC) && t->faces[FACE_MONO_ITALIC])
                return FACE_MONO_ITALIC;
        return t->faces[FACE_MONO] ? FACE_MONO : FACE_REGULAR;
}

float vulkui_mono_cell(const VulkUI *ui, float size)
{
        const VulkUIFace *f = ui->text->faces[mono_face(ui->text, 0)];
        float w = vulkui_face_advance(f, vulkui_face_glyph(f, '0'), 0) * size;

        return fmaxf(floorf(w + 0.5f), 1);
}

void vulkui_mono_metrics(const VulkUI *ui, float size, float *ascent,
                         float *descent)
{
        vulkui_face_metrics(ui->text->faces[mono_face(ui->text, 0)], ascent,
                            descent);
        *ascent *= size;
        *descent *= size;
}

void vulkui_mono_text(VulkUI *ui, float x, float y, float size,
                      VulkUIColor color, const char *s, size_t n,
                      unsigned style)
{
        VulkUITextState *t = ui->text;
        const Pen mono = { .face = mono_face(t, style),
                           .bold = style & VULKUI_MONO_BOLD ? FAKE_BOLD : 0,
                           .size = size };
        const float cell = vulkui_mono_cell(ui, size);
        const char *at = s, *end = s + n;
        size_t vertex = ui->out->vertex_count, glyphs = 0;

        if (color >> 24 == 0)
                return;
        x = floorf(x + 0.5f);
        y = floorf(y + 0.5f);
        for (; at < end; x += cell) {
                uint32_t c = next_char(&at);
                Pen pen = mono;
                float space = 0;
                int g;

                if (c == ' ')
                        continue;
                if (c >= 32 && !vulkui_face_glyph(t->faces[pen.face], c) &&
                    vulkui_face_glyph(t->faces[FACE_REGULAR], c))
                        pen.face = FACE_REGULAR;
                g = glyph_of(t, &pen, c);
                if (pen.face == FACE_REGULAR) /* in the middle of the cell */
                        space = cell - advance_of(t, &pen, g) * size;
                glyphs += draw_glyph(ui, &pen, g, x + space / 2, y, color);
        }
        remember(ui, s, n, vertex, glyphs);
}

/* ---- */

float vulkui_text_size(const VulkUI *ui, VulkUIFont f)
{
        return vulkui_dp_exact(ui, ui->text->styles[f].size);
}

/* the pixels that something needs; the floats are never exact */
static float whole(float size)
{
        return ceilf(size - 0.01f);
}

float vulkui_line_height(const VulkUI *ui, VulkUIFont f)
{
        return whole(vulkui_dp_exact(ui, ui->text->styles[f].line_height));
}

/* The same rounding as Android (FontMetricsInt and LineHeightStyleSpan), so
 * that a text is in the same pixels as there. */
float vulkui_baseline(const VulkUI *ui, VulkUIFont f, float y, float height)
{
        float size = vulkui_text_size(ui, f), line = vulkui_line_height(ui, f);
        float ascent = roundf(ui->text->ascent * size);
        float descent = roundf(ui->text->descent * size);

        y = floorf(y + (height - line) / 2 + 0.5f);
        return y + line - descent - ceilf((line - ascent - descent) / 2);
}

float vulkui_text_width(const VulkUI *ui, VulkUIFont f, const char *s)
{
        return whole(vulkui_width_n(ui, f, s, strlen(s), false));
}

float vulkui_bold_width(const VulkUI *ui, VulkUIFont f, const char *s)
{
        return whole(vulkui_width_n(ui, f, s, strlen(s), true));
}

void vulkui_text(VulkUI *ui, VulkUIFont f, float x, float y, VulkUIColor color,
                 const char *s, bool bold)
{
        vulkui_text_n(ui, f, x, y, color, s, strlen(s), bold);
}

#define DOTS "\xe2\x80\xa6" /* one character with the three of them */

/* n: length of s. Cuts it to max_width. */
static void fit_n(VulkUI *ui, VulkUIFont f, float x, float y, float max_width,
                  VulkUIColor color, const char *s, size_t n, bool bold)
{
        char cut[512];
        float dots;
        size_t fits = 0;

        if (vulkui_width_n(ui, f, s, n, bold) <= max_width + 0.5f) {
                vulkui_text_n(ui, f, x, y, color, s, n, bold);
                return;
        }
        dots = vulkui_width_n(ui, f, DOTS, sizeof DOTS - 1, bold);
        while (fits < n && fits + sizeof DOTS + 4 < sizeof cut &&
               vulkui_width_n(ui, f, s, fits + char_length(s + fits), bold) +
                               dots <=
                       max_width)
                fits += char_length(s + fits);
        while (fits > 0 && s[fits - 1] == ' ')
                --fits;
        if (fits == 0 && dots > max_width)
                return;
        memcpy(cut, s, fits);
        memcpy(cut + fits, DOTS, sizeof DOTS);
        vulkui_text(ui, f, x, y, color, cut, bold);
}

void vulkui_text_fit(VulkUI *ui, VulkUIFont f, float x, float y,
                     float max_width, VulkUIColor color, const char *s,
                     bool bold)
{
        fit_n(ui, f, x, y, max_width, color, s, strlen(s), bold);
}

void vulkui_text_center(VulkUI *ui, VulkUIFont f, VulkUIRect r,
                        VulkUIColor color, const char *s, bool bold)
{
        float w = whole(vulkui_width_n(ui, f, s, strlen(s), bold));

        vulkui_text(ui, f, floorf(r.x + (r.w - w) / 2 + 0.5f),
                    vulkui_baseline(ui, f, r.y, r.h), color, s, bold);
}

static float aligned(const VulkUI *ui, VulkUIFont f, VulkUIRect r,
                     VulkUIAlign align, const char *s, size_t n, bool bold)
{
        float rest;

        if (align == VULKUI_LEFT)
                return r.x;
        rest = fmaxf(0, r.w - whole(vulkui_width_n(ui, f, s, n, bold)));
        return floorf(r.x + (align == VULKUI_CENTER ? rest / 2 : rest) + 0.5f);
}

void vulkui_label(VulkUI *ui, VulkUIFont f, VulkUIRect r, VulkUIAlign align,
                  VulkUIColor color, const char *s, bool bold)
{
        size_t n = strlen(s);

        fit_n(ui, f, aligned(ui, f, r, align, s, n, bold),
              vulkui_baseline(ui, f, r.y, r.h), r.w, color, s, n, bold);
}

/* ---- paragraphs ---- */

/* how many bytes of s fit in one line */
static size_t line_length(const VulkUI *ui, VulkUIFont f, float width,
                          const char *s, bool bold)
{
        const Pen pen = choose_pen(ui, f, bold);
        const char *at = s;
        size_t space = 0;
        float w = 0;
        int last = 0;

        while (*at && *at != '\n') {
                const char *here = at;

                w += step_of(ui->text, &pen, next_char(&at), &last);
                if (*here == ' ')
                        space = (size_t)(here - s);
                else if (here > s && w > width + 0.02f)
                        /* no space: cut the word */
                        return space ? space : (size_t)(here - s);
        }
        return (size_t)(at - s);
}

size_t vulkui_next_line(const VulkUI *ui, VulkUIFont f, float width,
                        const char **s, bool bold)
{
        size_t n = line_length(ui, f, width, *s, bold);
        bool forced;

        *s += n;
        while (**s == ' ')
                ++*s;
        forced = **s == '\n';
        *s += forced;
        return n;
}

float vulkui_lines(VulkUI *ui, VulkUIFont f, VulkUIRect r, VulkUIAlign align,
                   VulkUIColor color, const char *s, bool bold, int max)
{
        float h = vulkui_line_height(ui, f), y = r.y;
        int i;

        for (i = 1; *s; ++i) {
                VulkUIRect line = { r.x, y, r.w, h };
                const char *start = s;
                size_t n = vulkui_next_line(ui, f, r.w, &s, bold);

                if (i == max && *s) /* the last one has all the rest */
                        n = strcspn(start, "\n");
                fit_n(ui, f, aligned(ui, f, line, align, start, n, bold),
                      vulkui_baseline(ui, f, y, h), r.w, color, start, n, bold);
                y += h;
                if (i == max)
                        break;
        }
        return y - r.y;
}

float vulkui_lines_height(const VulkUI *ui, VulkUIFont f, float width,
                          const char *s, bool bold, int max)
{
        float h = 0;
        int i;

        for (i = 1; *s; ++i) {
                vulkui_next_line(ui, f, width, &s, bold);
                h += vulkui_line_height(ui, f);
                if (i == max)
                        break;
        }
        return h;
}

float vulkui_paragraph(VulkUI *ui, VulkUIFont f, float x, float y, float width,
                       VulkUIColor color, const char *s)
{
        VulkUIRect r = { x, y, width, 0 };

        return vulkui_lines(ui, f, r, VULKUI_LEFT, color, s, false, 0);
}

float vulkui_paragraph_height(const VulkUI *ui, VulkUIFont f, float width,
                              const char *s)
{
        return vulkui_lines_height(ui, f, width, s, false, 0);
}

/* ---- icons ---- */

void vulkui_icon_at(VulkUI *ui, VulkUIIcon icon, float x, float y, float size,
                    float angle, VulkUIColor color)
{
        static const int faces[] = { FACE_MORE_ICONS, FACE_ICONS };
        VulkUIList *l = ui->out;
        size_t before = l->vertex_count, i;
        /* the filled ones are in the last plane of Unicode */
        uint32_t c = icon & VULKUI_ICON_FILLED ? (icon & 0xffffff) + 0x100000 :
                                                 icon;
        float cosine, sine;

        if (icon == 0 || size <= 0 || color >> 24 == 0)
                return;
        for (i = 0; i < 2; ++i) {
                const VulkUIFace *f = ui->text->faces[faces[i]];
                Pen pen = { .face = faces[i], .size = size };
                int g = f ? vulkui_face_glyph(f, c) : 0;

                if (g == 0 && f) /* there is only one version of it */
                        g = vulkui_face_glyph(f, icon & 0xffffff);
                if (g == 0)
                        continue;
                /* its box is a square over the baseline */
                draw_glyph(ui, &pen, g, floorf(x - size / 2 + 0.5f),
                           floorf(y + size / 2 + 0.5f), color);
                break;
        }
        if (angle == 0)
                return;
        cosine = cosf(angle);
        sine = sinf(angle);
        for (i = before; i < l->vertex_count; ++i) {
                VulkUIVertex *v = &l->vertices[i];
                float dx = v->x - x, dy = v->y - y;

                v->x = x + dx * cosine - dy * sine;
                v->y = y + dx * sine + dy * cosine;
        }
}

void vulkui_icon(VulkUI *ui, VulkUIIcon icon, VulkUIRect r, VulkUIColor color)
{
        vulkui_icon_at(ui, icon, r.x + r.w / 2, r.y + r.h / 2, fminf(r.w, r.h),
                       0, color);
}

/* ---- for tests ---- */

bool vulkui_find_text(VulkUI *ui, const char *s, float *x, float *y)
{
        const VulkUIList *l = &ui->screen;
        size_t i;

        /* the last one is the one on top */
        for (i = l->written_count; i-- > 0;) {
                const VulkUIWritten *w = &l->written[i];
                const char *text = l->letters + w->text;
                const char *found = strstr(text, s);
                const VulkUIVertex *v;
                size_t letter = 0;

                if (!found)
                        continue;
                while (text < found) /* spaces are not drawn */
                        letter += next_char(&text) != ' ';
                letter = letter < w->glyphs ? letter : w->glyphs - 1;
                v = &l->vertices[w->vertex + 4 * letter];
                *x = v->x + 4;
                *y = v->y + 4;
                return true;
        }
        return false;
}
