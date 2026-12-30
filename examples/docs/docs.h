/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef DOCS_H
#define DOCS_H

#include <vulkui/material.h>

/* ---- what is shown: content.c, from what content.py writes ---- */

typedef enum Tab {
        TAB_GUIDE,
        TAB_EXAMPLES,
        TAB_REFERENCE,
        TAB_ICONS,
        TAB_SEARCH,
        TAB_COUNT
} Tab;

typedef enum BlockKind {
        BLOCK_TEXT,
        BLOCK_ITEM, /* of a list */
        BLOCK_HEADING,
        BLOCK_CODE,
        BLOCK_ROW, /* of a table: text and more */
        BLOCK_EXAMPLE /* the one with that number; with a text, there is a button
                       * to start it */
} BlockKind;

/* The texts are rich: see text.c. */
typedef struct Block {
        BlockKind kind;
        const char *text, *more;
        int example;
} Block;

typedef struct Page {
        Tab tab;
        const char *group; /* "" if there is none */
        const char *title;
        int first, n; /* of the blocks */
        const char *address; /* see address.c */
} Page;

typedef struct Link {
        const char *url; /* to something outside of here, or NULL */
        int page, block; /* page < 0: the icons */
} Link;

typedef struct Entry {
        const char *key; /* what is searched: only small letters and digits */
        const char *name, *where;
        int page, block; /* page < 0: an icon */
} Entry;

typedef struct Named {
        VulkUIIcon icon;
        const char *name, *label;
} Named;

extern const Block docs_blocks[];
extern const Page docs_pages[];
extern const Link docs_links[];
extern const Entry docs_entries[];
extern const Named docs_icons[];
extern const int docs_block_count, docs_page_count, docs_entry_count;
extern const int docs_icon_count;
extern const unsigned char docs_mono[];
extern const size_t docs_mono_size;

/* ---- address.c ---- */

/* the one of the browser; "" in the other systems */
void address_read(char *out, size_t size);
void address_show(const char *, bool first);
/* false if this system can not open one */
bool address_open(const char *url);

/* ---- examples.c: the ones of examples.h ---- */

float example_height(const VulkUI *, int example);
void example_draw(VulkUI *, VulkUIRect, int example);
VulkUITheme example_theme(bool dark);

/* ---- text.c ---- */

/* Breaks a rich text into lines. y is the top; returns the height. With draw,
 * writes in *link the one that was clicked, if any; the ids of the links start
 * at id. */
float rich_text(VulkUI *, VulkUIID id, VulkUIFont, float x, float y,
                float width, VulkUIColor, const char *, bool draw, int *link);

/* All the lines of a program, that go sideways if they are long, or continue under
 * themselves in a phone. True if the button to copy it was clicked. */
bool rich_code(VulkUI *, VulkUIID id, VulkUIRect, const char *, int *link);
float rich_code_height(VulkUI *, float width, const char *);
/* without the marks; free() it */
char *rich_plain(const char *);

#endif
