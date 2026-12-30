/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef DOCS_H
#define DOCS_H

#include <vulkui/app.h>
#include <vulkui/material.h>

/* ---- what is shown: content.c, from what content.py writes ---- */

typedef enum Tab {
        TAB_GUIDE,
        TAB_COMPONENTS,
        TAB_WEB,
        TAB_REFERENCE,
        TAB_ICONS,
        TAB_COUNT, /* of the ones in the bar at the top */
        TAB_HOME = TAB_COUNT
} Tab;

typedef enum BlockKind {
        BLOCK_TITLE, /* of the page */
        BLOCK_SECTION, /* its title */
        BLOCK_HEADING,
        BLOCK_TEXT,
        BLOCK_ITEM, /* of a list */
        BLOCK_SMALL,
        BLOCK_CODE,
        BLOCK_ROW, /* of a table: text and more */
        BLOCK_SPLIT, /* until the next one, the code goes next to the rest; with
                      * a text, there is a line over it */
        BLOCK_EXAMPLE, /* the one with that number */
        BLOCK_TABS, /* the headers */
        BLOCK_DEMOS, /* what else there is in the site */
        BLOCK_ICONS
} BlockKind;

/* The texts are rich: see text.c. */
typedef struct Block {
        BlockKind kind;
        const char *text, *more;
        int number;
} Block;

typedef struct Page {
        Tab tab;
        const char *address, *title;
        int first, n; /* of the blocks */
} Page;

/* The blocks of these two are counted from the first one of the page. */
typedef struct Section {
        int page, block;
        const char *title, *address;
        bool inside; /* of the one before */
} Section;

/* What goes after the # in a browser: a page, a section or a name. */
typedef struct Place {
        const char *address;
        int page, block;
} Place;

typedef struct Entry {
        const char *key; /* what is searched: only small letters and digits */
        const char *name, *where, *address;
} Entry;

typedef struct Named {
        VulkUIIcon icon;
        const char *name, *label;
} Named;

/* the 256 colors, and pairs of how many pixels and which color */
typedef struct Picture {
        const unsigned char *data;
        size_t size;
        uint32_t width, height;
} Picture;

enum { PICTURE_COUNT = 6 }; /* five of the gallery and one of the windows */

extern const Block docs_blocks[];
extern const Page docs_pages[];
extern const Section docs_sections[];
extern const Place docs_places[];
extern const char *const docs_links[]; /* an address of here, or of another site */
extern const Entry docs_entries[];
extern const Named docs_icons[];
extern const Picture docs_pictures[];
extern const int docs_block_count, docs_section_count, docs_place_count;
extern const int docs_entry_count, docs_icon_count;
extern const unsigned char docs_mono[];
extern const size_t docs_mono_size;

/* ---- the program: main.c ---- */

#define MAX_HISTORY 64
#define MAX_FOUND 60

/* The examples use the numbers that example_draw() gives them. */
enum {
        ID_NAME = 1,
        ID_NAVIGATION,
        ID_SEARCH,
        ID_RESULTS,
        ID_SNACKBAR,
        ID_CONTENTS,
        ID_FILTER,
        ID_FILLED,
        ID_FOOTER = 100, /* and the links in it */
        ID_TAB = 200,
        ID_HEADER = 220,
        ID_BUTTON = 240,
        ID_PAGE = 300, /* + the page: how far it was scrolled */
        ID_SIDE = 400,
        ID_SECTION = 1000,
        ID_RESULT = 2000,
        ID_ICON = 3000,
        ID_EXAMPLE = 10000, /* + 100 for each one */
        ID_BLOCK = 1000000 /* + 10000 for each one */
};

/* The looks of the docs, in place of the ones of Material that they do not use.
 * example_draw() puts those back. */
#define FONT_HERO VULKUI_DISPLAY_LARGE
#define FONT_TITLE VULKUI_DISPLAY_MEDIUM
#define FONT_BAND VULKUI_HEADLINE_LARGE
#define FONT_SECTION VULKUI_HEADLINE_MEDIUM
#define FONT_FEATURE VULKUI_HEADLINE_SMALL
#define FONT_HEADING VULKUI_TITLE_LARGE
#define FONT_LEAD VULKUI_TITLE_MEDIUM
#define FONT_BUTTON VULKUI_TITLE_SMALL
#define FONT_TEXT VULKUI_BODY_LARGE
#define FONT_SIDE VULKUI_BODY_MEDIUM
#define FONT_NAV VULKUI_LABEL_LARGE

typedef struct App {
        VulkUIApp *app;
        VulkUI *ui;
        VulkUITextStyle material[VULKUI_STYLE_COUNT], docs[VULKUI_STYLE_COUNT];
        VulkUIImage pictures[PICTURE_COUNT];

        int place; /* where it is, in docs_places */
        struct {
                int place;
                float offset;
        } history[MAX_HISTORY];
        int history_count;
        char address[128]; /* the last one of the browser */
        bool replace; /* that one, and not add another */
        int wait; /* frames until it can go there */
        float offset; /* less than 0: where the block of the place is */

        VulkUIRect *spots; /* of each block, in the page */
        int laid_out; /* the page that has them, or -1 */
        float width, wide; /* of the text and of the window, when it was done */
        float height; /* of all the blocks */
        bool contents; /* in a phone: what is in the page is open */
        int section; /* the one being read */
        int shown_section; /* the one that the list at the side went to */

        bool searching;
        char query[64], filter[64];
        int found[MAX_FOUND], found_count;
        bool filled;
        char message[160]; /* in the snackbar */
} App;

/* an address of here, or of another site */
void go_to(App *, const char *address);
/* what was copied, or not */
void copy_text(App *, const char *text, const char *name);
/* only small letters and digits, as the keys */
void clean(const char *, char *out);
VulkUIImage picture(App *, int);
/* a pill, that is on or not; its width without drawing it, if r.w is 0 */
float pill(App *, VulkUIID, VulkUIRect r, const char *text, bool on,
           bool *clicked);

/* ---- page.c ---- */

void draw_page(App *, VulkUIRect area);
/* Between the sides of the window. */
float side_of(const VulkUI *);

/* one of the n lines of a table, at the top of r; returns its height */
float draw_row(App *, const Block *rows, int n, int i, VulkUIRect, bool draw,
               int *link);

/* ---- home.c ---- */

/* from y on; returns where it ends */
float draw_home(App *, VulkUIRect area, float y);

/* ---- icons.c ---- */

/* the field, and the icons that have what is in it; returns the height */
float draw_icons(App *, VulkUIRect, bool draw);

/* ---- address.c ---- */

/* the one of the browser; "" in the other systems */
void address_read(char *out, size_t size);
/* replace: the one that is there, and not going forward */
void address_show(const char *, bool replace);
/* false if this system can not open one */
bool address_open(const char *url);

/* ---- examples.c: the ones of examples.h ---- */

float example_height(const VulkUI *, int example);
void example_draw(App *, VulkUIRect, int example);
VulkUITheme example_theme(bool dark);

/* ---- text.c ---- */

/* Breaks a rich text into lines. y is the top; returns the height. With draw,
 * writes in *link the one that was clicked, if any; the ids of the links start
 * at id. */
float rich_text(VulkUI *, VulkUIID id, VulkUIFont, float x, float y,
                float width, VulkUIColor, const char *, bool draw, int *link);
/* in a single line */
float rich_width(const VulkUI *, VulkUIFont, const char *);

/* All the lines of a program, that go sideways if they are long, or continue under
 * themselves in a phone. True if the button to copy it was clicked. */
bool rich_code(VulkUI *, VulkUIID id, VulkUIRect, const char *, int *link);
float rich_code_height(VulkUI *, float width, const char *);
/* without the marks; free() it */
char *rich_plain(const char *);

#endif
