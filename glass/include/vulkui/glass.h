/* SPDX-License-Identifier: GPL-3.0-only
 *
 * Liquid Glass: widgets that look and move as the ones of iOS 26 and macOS 26.
 * Buttons, bars and menus are pieces of glass over the contents, which bend what
 * is behind them; the small ones, as the knob of a switch, become glass while a
 * finger holds them.
 *
 * It is apart from the core, and from md3.h: link vulkui::glass. Everything is
 * used as in vulkui.h, in immediate mode:
 *
 *      vulkui_set_background(ui, glass_theme(ui)->background);
 *      draw_photos(ui); // what is behind the glass comes before it
 *      if (glass_button(ui, ID_ADD, rect, VULKUI_ICON_ADD, "Add", GLASS_REGULAR))
 *              add();
 *
 * Rectangles are in pixels: see vulkui_dp(). As in the system of Apple, glass is
 * for what floats over the contents, and not for the contents. This is not made by
 * Apple nor uses anything of it.
 */
#ifndef VULKUI_GLASS_H
#define VULKUI_GLASS_H

#include <vulkui/icons.h>
#include <vulkui/vulkui.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---- the theme ---- */

/* the colors of the system, for light and dark */
typedef struct GlassTheme {
        bool dark;
        VulkUIColor accent, on_accent; /* what is on, and what is over it */
        VulkUIColor label, secondary, tertiary; /* texts, from the strongest */
        VulkUIColor separator, fill; /* fill: the back of a segmented control */
        VulkUIColor background, group; /* the page, and what groups the rows */
        VulkUIColor red, orange, yellow, green, mint, teal, cyan, blue, indigo,
                purple, pink, gray;
} GlassTheme;

typedef enum GlassMode {
        GLASS_SYSTEM, /* what the system is using, by VulkUIFrame.dark */
        GLASS_LIGHT,
        GLASS_DARK
} GlassMode;

const GlassTheme *glass_theme(VulkUI *);
/* accent: 0xRRGGBB, or 0 for the blue of the system */
void glass_set_theme(VulkUI *, GlassMode, uint32_t accent);

/* ---- the material ---- */

typedef enum GlassKind {
        GLASS_REGULAR, /* blurs what is behind; any text can be read on it */
        GLASS_CLEAR, /* only bends it: for photos, with large symbols */
        GLASS_PROMINENT /* with the accent color, for the main action */
} GlassKind;

/* A piece of glass. The larger it is, the thicker, as a real one. */
void glass_surface(VulkUI *, VulkUIRect, float radius, GlassKind);
/* Two pieces that melt together when they are near, as drops. */
void glass_drops(VulkUI *, VulkUIRect, float radius, VulkUIRect other,
                 float other_radius, GlassKind);
/* What is under a bar fades into the background: at_top says which side is the
 * strong one. */
void glass_edge(VulkUI *, VulkUIRect, bool at_top);

/* ---- buttons ---- */

/* The icon and the text are both optional; the ends are always round. It grows
 * under the finger, and stretches to where it goes. */
bool glass_button(VulkUI *, VulkUIID, VulkUIRect, VulkUIIcon, const char *text,
                  GlassKind);
/* what it needs for the text */
float glass_button_width(const VulkUI *, VulkUIIcon, const char *text);
/* without glass: only a text with the accent color */
bool glass_text_button(VulkUI *, VulkUIID, VulkUIRect, const char *text);

/* One of the things in a bar or in a menu. */
typedef struct GlassItem {
        const char *label;
        VulkUIIcon icon;
        bool on; /* with a check in a menu */
        bool disabled;
        bool destructive; /* red */
        bool divider; /* a line before it, in a menu */
        const char *badge; /* "" is only a dot; in the tab bar */
} GlassItem;

/* Several icons in the same piece of glass. Returns the one clicked, or -1. */
int glass_button_group(VulkUI *, VulkUIID, VulkUIRect, const GlassItem *,
                       int n);

/* ---- choosing ---- */

/* All of these change the value, and return true when they do. */

/* in the middle of the rectangle; it takes 67 x 29 dp */
bool glass_switch(VulkUI *, VulkUIID, VulkUIRect, bool *on);
/* value from 0 to 1 */
bool glass_slider(VulkUI *, VulkUIID, VulkUIRect, float *value);
bool glass_segments(VulkUI *, VulkUIID, VulkUIRect, const char *const *labels,
                    int n, int *selected);

/* ---- bars ---- */

/* The one that floats at the bottom of the screen. The finger can slide over it,
 * and takes a lens with it. */
typedef struct GlassTabBar {
        const GlassItem *items;
        int n;
        VulkUIIcon action; /* optional: a round button next to it */
        bool *action_clicked;
} GlassTabBar;

bool glass_tab_bar(VulkUI *, VulkUIID, const GlassTabBar *, int *selected);
/* how much of the bottom of the screen it takes, for the end of a list */
float glass_tab_bar_height(const VulkUI *);

typedef struct GlassTopBar {
        const char *title;
        VulkUIIcon back; /* 0: none. VULKUI_ICON_ARROW_BACK_IOS_NEW */
        const GlassItem *actions; /* on the right */
        int n;
        /* With the id of a list that starts with glass_large_title(): the title
         * only appears here after that one is gone. */
        VulkUIID list;
        float left; /* pixels of that side that something else covers */
} GlassTopBar;

#define GLASS_BACK (-2)

/* Returns the action that was clicked, GLASS_BACK or -1. */
int glass_top_bar(VulkUI *, VulkUIID, const GlassTopBar *);
float glass_top_bar_height(const VulkUI *);
void glass_large_title(VulkUI *, VulkUIColumn *, const char *);

/* ---- lists ---- */

typedef struct GlassRow {
        VulkUIIcon icon;
        VulkUIColor icon_back; /* the color of its square; 0: without one */
        const char *title;
        const char *detail; /* on the right */
        bool arrow; /* it opens something */
        bool destructive;
        VulkUIRect *end; /* gets the space on the right, for a switch */
} GlassRow;

/* The box for a number of rows. header is optional. */
VulkUIRect glass_group(VulkUI *, VulkUIColumn *, const char *header, int rows);
/* one of them, from 0 on; true if it was clicked */
bool glass_row(VulkUI *, VulkUIID, VulkUIRect group, int i, int rows,
               const GlassRow *);

/* The card of a person, the first one in the settings of iOS. */
typedef struct GlassAccount {
        const char *name, *text; /* text goes below, smaller */
        const char *initials; /* without an image */
        VulkUIImage image;
} GlassAccount;

bool glass_account(VulkUI *, VulkUIID, VulkUIColumn *, const GlassAccount *);

/* ---- typing ---- */

typedef struct GlassField {
        const char *placeholder;
        VulkUIIcon icon; /* VULKUI_ICON_SEARCH */
        bool password;
        bool flat; /* on something that is already glass */
        VulkUIIcon end; /* on the right while it is empty: VULKUI_ICON_MIC */
        bool *end_clicked;
        VulkUIInput input;
        bool error; /* what is there is not valid: a red line around it */
        int lines; /* there may be more than one: the text starts at the top */
} GlassField;

/* see vulkui_editor() */
bool glass_field(VulkUI *, VulkUIID, VulkUIRect, char *text, size_t size,
                 const GlassField *);

/* ---- over the rest ---- */

/* The button at anchor turns into the menu. Call it always, after drawing the
 * button. Returns the item clicked, or -1. */
int glass_menu(VulkUI *, VulkUIID, VulkUIRect anchor, const GlassItem *, int n,
               bool *open);

typedef struct GlassAlert {
        const char *title, *text;
        const char *confirm, *dismiss; /* dismiss is optional */
        bool destructive; /* what confirm does */
} GlassAlert;

typedef enum GlassAnswer {
        GLASS_WAITING,
        GLASS_CONFIRMED,
        GLASS_DISMISSED
} GlassAnswer;

/* Call it while it is open. */
GlassAnswer glass_alert(VulkUI *, VulkUIID, const GlassAlert *);

/* A sheet that floats at the bottom. Call it while it is open: if it returns
 * false it was closed, and glass_sheet_end() is not called. height is the one of
 * the contents. */
bool glass_sheet_begin(VulkUI *, VulkUIID, float height, VulkUIRect *content);
void glass_sheet_end(VulkUI *);

/* ---- waiting ---- */

void glass_progress(VulkUI *, VulkUIRect, float value);
void glass_spinner(VulkUI *, VulkUIRect);

#ifdef __cplusplus
}
#endif

#endif
