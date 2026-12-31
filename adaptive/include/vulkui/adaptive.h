/* SPDX-License-Identifier: GPL-3.0-only
 *
 * One program, with the look of each system: Liquid Glass on macOS and iOS, and
 * Material 3 everywhere else. A program that only uses what is called vulkui_ does
 * not have to know which one it is:
 *
 *      while (vulkui_next_frame(app)) {
 *              vulkui_adaptive(ui, NULL); // before any widget
 *              if (vulkui_button(ui, ID_SAVE, r, "Save", VULKUI_PRIMARY, true))
 *                      save();
 *      }
 *
 * The colors of vulkui_theme() change too, so what a program draws with them goes
 * with the rest. What is called m3_ or glass_ is always of that one. Without
 * vulkui_adaptive() all of them are of Material 3.
 *
 * It is a module, vulkui::adaptive, that brings both.
 */
#ifndef VULKUI_ADAPTIVE_H
#define VULKUI_ADAPTIVE_H

#include <vulkui/glass.h>
#include <vulkui/md3.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum VulkUILook {
        VULKUI_LOOK_SYSTEM, /* the one of the system */
        VULKUI_LOOK_MATERIAL,
        VULKUI_LOOK_GLASS
} VulkUILook;

typedef enum VulkUIAppearance {
        VULKUI_FOLLOW_SYSTEM, /* what the system is using, by VulkUIFrame.dark */
        VULKUI_ALWAYS_LIGHT,
        VULKUI_ALWAYS_DARK
} VulkUIAppearance;

/* All of it is optional. */
typedef struct VulkUIAdaptive {
        VulkUILook look; /* another one, to see it in any system */
        VulkUIAppearance appearance;
        uint32_t accent; /* 0xRRGGBB; 0: the usual one of each look */
} VulkUIAdaptive;

/* Chooses the look, its theme and the background. Call it in each frame, before
 * the widgets; the last parameter may be NULL. */
void vulkui_adaptive(VulkUI *, const VulkUIAdaptive *);

/* What it chose. Only for what a program draws by itself: the widgets know. */
bool vulkui_is_glass(const VulkUI *);

/* ---- the usual ones ---- */

#define VULKUI_BUTTON_HEIGHT 52 /* dp, a good one */

typedef enum VulkUIButtonKind {
        VULKUI_NORMAL,
        VULKUI_PRIMARY,
        VULKUI_DANGER
} VulkUIButtonKind;

/* true when clicked */
bool vulkui_button(VulkUI *, VulkUIID, VulkUIRect, const char *label,
                   VulkUIButtonKind, bool enabled);

/* A few options side by side. Returns the selected one, which is another if it
 * was clicked. */
int vulkui_segmented(VulkUI *, VulkUIID, VulkUIRect, const char *const *labels,
                     int n, int selected);

/* One option of a list where only one can be selected, with a description that
 * may be NULL. True when clicked. */
bool vulkui_option(VulkUI *, VulkUIID, VulkUIRect, const char *title,
                   const char *description, bool selected, bool enabled);
float vulkui_option_height(VulkUI *, float width, const char *description);

/* true when it changed */
bool vulkui_switch(VulkUI *, VulkUIID, VulkUIRect, const char *label, bool *on);
/* value goes from 0 to 1; true while it changes */
bool vulkui_slider(VulkUI *, VulkUIID, VulkUIRect, float *value);

#define VULKUI_TEXT_FIELD_HEIGHT 56 /* dp, a good one */

/* All of it is optional. */
typedef struct VulkUITextField {
        const char *label; /* goes to the top when there is a text */
        const char *hint; /* shown while there is no text */
        VulkUIInput input;
        bool error; /* what is there is not valid */
        VulkUIIcon icon; /* at the start */
        bool password; /* dots instead of letters */
        int lines; /* how many are seen, if there may be more than one: 24 dp
                    * more for each */
} VulkUITextField;

/* A line of text. A tap on it opens the keyboard of the system. The text is
 * changed in place; size is the one of the buffer, in bytes. True when it
 * changed. The last parameter may be NULL.
 *
 *      vulkui_text_field(ui, ID_NAME, r, name, sizeof name,
 *                        &(VulkUITextField){ .label = "Name" });
 */
bool vulkui_text_field(VulkUI *, VulkUIID, VulkUIRect, char *text, size_t size,
                       const VulkUITextField *);

/* A rounded box around what is drawn until vulkui_card_end(). Its height is the
 * one of the previous frame, so it does not have to be known. */
VulkUIColumn vulkui_card_begin(VulkUI *, VulkUIID, VulkUIColumn *parent,
                               float gap);
void vulkui_card_end(VulkUI *, VulkUIID, VulkUIColumn *parent,
                     const VulkUIColumn *card);

typedef enum VulkUIModal {
        VULKUI_SHEET, /* comes from the bottom of the screen */
        VULKUI_DIALOG /* in the center */
} VulkUIModal;

/* Something that has to be answered before going on: while it is there, what is
 * behind does not react. It goes over the rest of the frame wherever it is
 * called, and one may be opened from another.
 *
 * height is the one of the contents, and content receives where to put them.
 * Returns false when there was a tap outside, the back button, or the sheet was
 * dragged down: then stop showing it, and do not call vulkui_modal_end(). */
bool vulkui_modal_begin(VulkUI *, VulkUIID, VulkUIModal, float max_width,
                        float height, VulkUIRect *content);
void vulkui_modal_end(VulkUI *);

/* A bar that tells which part of a list is seen, and that moves it. Call it
 * after the list, with a rectangle at its right or under it: the longest side
 * tells the direction. Not drawn if everything fits. True while it is moved. */
bool vulkui_scrollbar(VulkUI *, VulkUIID, VulkUIRect, VulkUIID list);

#define VULKUI_COLOR_PICKER_HEIGHT M3_COLOR_PICKER_HEIGHT /* dp */
typedef M3ColorPicker VulkUIColorPicker;

/* Call before the first vulkui_color_picker(), or to change its color. */
void vulkui_color_picker_set(VulkUIColorPicker *, uint32_t rgb);
/* Takes 3 ids. True when the color changed. */
bool vulkui_color_picker(VulkUI *, VulkUIID first, VulkUIRect,
                         VulkUIColorPicker *);

/* ---- a page ---- */

/* One of the things in a bar, in a menu or in a drawer. */
typedef struct VulkUIItem {
        const char *label;
        VulkUIIcon icon;
        const char *badge; /* "" is only a dot; in bars and drawers */
        bool on, disabled;
        bool destructive; /* red, where there is a color for it */
        bool divider; /* a line before it, in a menu */
} VulkUIItem;

/* A whole screen: a bar with a title, that gets smaller, and a list under it. */
typedef struct VulkUIPage {
        const char *title;
        bool back; /* has an arrow to go back */
        const VulkUIItem *actions; /* icons at the end of the bar; up to 3 */
        int n;
        bool navigation; /* there is a vulkui_navigation_bar() too */
} VulkUIPage;

#define VULKUI_BACK (-2)

/* id is the one of the list. The contents go in the column, and the page ends with
 * the same options: it returns the action that was clicked, VULKUI_BACK or -1.
 *
 *      VulkUIPage page = { .title = "Settings", .navigation = true };
 *      VulkUIColumn c = vulkui_page_begin(ui, ID_PAGE, &page);
 *
 *      vulkui_button(ui, ID_SAVE, vulkui_next(&c, h), ...);
 *      vulkui_page_end(ui, ID_PAGE, &c, &page);
 *      vulkui_navigation_bar(ui, ID_BAR, places, 3, &place);
 */
VulkUIColumn vulkui_page_begin(VulkUI *, VulkUIID, const VulkUIPage *);
int vulkui_page_end(VulkUI *, VulkUIID, VulkUIColumn *, const VulkUIPage *);

/* The places of a program: at the bottom of the screen or, where it is wide, on the
 * left. True when *selected changed. */
bool vulkui_navigation_bar(VulkUI *, VulkUIID, const VulkUIItem *, int n,
                           int *selected);
/* with what the system bars cover */
float vulkui_navigation_bar_height(const VulkUI *);
/* 0 while it is at the bottom */
float vulkui_navigation_bar_width(const VulkUI *);
/* What neither it nor the system covers: the area for a message or for a floating
 * button. */
VulkUIRect vulkui_page_area(const VulkUI *, bool navigation);

/* A panel that comes from the left while *open is true; changes it when it is
 * closed. If it returns true draw what goes in it, and call vulkui_drawer_end(). */
bool vulkui_drawer_begin(VulkUI *, VulkUIID, bool *open, VulkUIColumn *);
void vulkui_drawer_end(VulkUI *);
/* a place to go, 56 dp high; true when clicked */
bool vulkui_drawer_item(VulkUI *, VulkUIID, VulkUIRect, const VulkUIItem *);

/* Views of the same thing, side by side. Returns the selected one, which is another
 * if it was clicked. 48 dp high. */
int vulkui_tabs(VulkUI *, VulkUIID, VulkUIRect, const char *const *labels,
                int n, int selected);

/* ---- more buttons ---- */

bool vulkui_icon_button(VulkUI *, VulkUIID, VulkUIRect, VulkUIIcon,
                        VulkUIButtonKind, bool enabled);
/* With another one at its end that opens a menu: changes *open. True when the first
 * one is clicked. */
bool vulkui_split_button(VulkUI *, VulkUIID, VulkUIRect, const char *label,
                         VulkUIButtonKind, bool *open);
/* A few icons, or texts, side by side. The one that was clicked, or -1. */
int vulkui_button_group(VulkUI *, VulkUIID, VulkUIRect, const VulkUIItem *,
                        int n);
/* The same, floating at the bottom of an area. */
int vulkui_toolbar(VulkUI *, VulkUIID, VulkUIRect area, const VulkUIItem *,
                   int n);
/* The main action, in the bottom right corner of an area; the label is
 * optional. */
bool vulkui_floating_button(VulkUI *, VulkUIID, VulkUIRect area, VulkUIIcon,
                            const char *label);

/* ---- more to choose ---- */

/* The label is in the rectangle too, and may be NULL. True when it changed, or was
 * clicked. */
bool vulkui_checkbox(VulkUI *, VulkUIID, VulkUIRect, const char *label,
                     bool *on);
typedef enum VulkUICheck {
        VULKUI_UNCHECKED,
        VULKUI_CHECKED,
        VULKUI_MIXED /* only some of what it stands for */
} VulkUICheck;

/* true when clicked */
bool vulkui_mixed_checkbox(VulkUI *, VulkUIID, VulkUIRect, const char *label,
                           VulkUICheck);
bool vulkui_radio(VulkUI *, VulkUIID, VulkUIRect, const char *label,
                  bool selected);
/* Something that is on or off, in a line with others. True when clicked. 32 dp
 * high. */
bool vulkui_chip(VulkUI *, VulkUIID, VulkUIRect, const char *label, bool on);
/* it may change while it is turned on or off */
float vulkui_chip_width(VulkUI *, VulkUIID, const char *label, bool on);
/* two values, from 0 to 1; true while they change */
bool vulkui_range_slider(VulkUI *, VulkUIID, VulkUIRect, float *start,
                         float *end);
/* One of a few texts, that open in a menu. True when *selected changed; -1 is none
 * of them. 56 dp high. */
bool vulkui_select(VulkUI *, VulkUIID, VulkUIRect, const char *label,
                   const char *const *options, int n, int *selected);
/* A field to look for something. True when the text changed. */
bool vulkui_search(VulkUI *, VulkUIID, VulkUIRect, char *text, size_t size,
                   const char *placeholder);

/* The same, that opens over the page. If it returns true draw what was found in
 * *results, and call vulkui_search_end(). To close it, make *open false. */
bool vulkui_search_begin(VulkUI *, VulkUIID, VulkUIRect, char *text,
                         size_t size, bool *open, const char *placeholder,
                         VulkUIRect *results);
void vulkui_search_end(VulkUI *);

/* ---- lists ---- */

/* n rows that go together. All of them have to be drawn, in order:
 *
 *      VulkUIRows rows = vulkui_rows_begin(ui, &c, "Network", 2);
 *
 *      vulkui_row(ui, ID_WIFI, &rows,
 *                 &(VulkUIRowLook){ .title = "Wi-Fi", .toggle = &wifi });
 *      if (vulkui_row(ui, ID_VPN, &rows,
 *                     &(VulkUIRowLook){ .title = "VPN", .opens = true }))
 *              show_vpn();
 */
typedef struct VulkUIRows {
        VulkUIRect area;
        int n, i; /* i: the next one */
} VulkUIRows;

typedef struct VulkUIRowLook {
        const char *title;
        const char *detail; /* at the end */
        VulkUIIcon icon;
        VulkUIColor icon_color; /* 0: the one of the theme */
        bool opens; /* another page */
        bool *toggle; /* has a switch */
        bool destructive;
} VulkUIRowLook;

/* the header is optional */
VulkUIRows vulkui_rows_begin(VulkUI *, VulkUIColumn *, const char *header,
                             int n);
/* true if it was clicked, or if its switch changed */
bool vulkui_row(VulkUI *, VulkUIID, VulkUIRows *, const VulkUIRowLook *);

/* a line in the middle of the rectangle, along its longest side */
void vulkui_divider(VulkUI *, VulkUIRect);
/* On the top right corner of an icon. "": only a dot. */
void vulkui_badge(VulkUI *, VulkUIRect icon, const char *text);
/* A row that a finger takes out of the screen: it changes row->x, so draw it
 * after this. When it returns -1 (to the left) or 1, remove it. */
int vulkui_swipe(VulkUI *, VulkUIID, VulkUIRect *row);
/* Pulling down a list that is at its beginning. Call it after the list. True when
 * it has to be loaded again: *refreshing is true until the program changes it. */
bool vulkui_pull_to_refresh(VulkUI *, VulkUIID, VulkUIRect area, VulkUIID list,
                            bool *refreshing);

/* Items side by side, that a finger moves: see m3_carousel(). */
typedef M3Slides VulkUISlides;

VulkUISlides vulkui_carousel(VulkUI *, VulkUIID, VulkUIRect, int n);
bool vulkui_next_slide(VulkUI *, VulkUISlides *);

/* ---- over the rest ---- */

/* While *open is true, next to the anchor. Call it always, after what opens it.
 * Returns the one that was clicked, or -1, and changes *open. */
int vulkui_menu(VulkUI *, VulkUIID, VulkUIRect anchor, const VulkUIItem *,
                int n, bool *open);

/* Stop showing what gave any answer but the first one. */
typedef enum VulkUIAnswer {
        VULKUI_WAITING,
        VULKUI_CONFIRMED,
        VULKUI_DISMISSED
} VulkUIAnswer;

typedef struct VulkUIAlert {
        const char *title, *text;
        const char *confirm, *dismiss; /* the second one is optional */
        bool destructive; /* what confirm does */
} VulkUIAlert;

VulkUIAnswer vulkui_alert(VulkUI *, VulkUIID, const VulkUIAlert *);
/* A message at the bottom of an area, that leaves by itself. The action is
 * optional, and is VULKUI_CONFIRMED. */
VulkUIAnswer vulkui_message(VulkUI *, VulkUIID, VulkUIRect area,
                            const char *text, const char *action);
/* A small text next to a widget, while a mouse is over it or after a long press.
 * Call it after the widget, with its id. */
void vulkui_tooltip(VulkUI *, VulkUIID widget, VulkUIRect anchor,
                    const char *text);

typedef struct VulkUIRichTooltip {
        const char *title, *text;
        const char *action; /* the label of a button; optional, as the title */
} VulkUIRichTooltip;

/* While *open is true. True when the action was clicked. */
bool vulkui_rich_tooltip(VulkUI *, VulkUIID, VulkUIRect anchor,
                         const VulkUIRichTooltip *, bool *open);

/* ---- waiting ---- */

/* from 0 to 1, or less than 0 if it is not known */
void vulkui_progress(VulkUI *, VulkUIID, VulkUIRect, float value);
/* in the middle of the rectangle */
void vulkui_spinner(VulkUI *, VulkUIID, VulkUIRect);

/* ---- date and time ---- */

/* The same as in md3.h. All the texts in the options, that may be NULL, are used
 * where that look has a place for them. */
typedef M3Date VulkUIDate;
typedef M3Time VulkUITime;
typedef M3DatePicker VulkUIDatePicker;
typedef M3TimePicker VulkUITimePicker;

/* True when the date changed. No more than 360 dp are used of the width. */
bool vulkui_date_picker(VulkUI *, VulkUIID, VulkUIRect, VulkUIDate *,
                        const VulkUIDatePicker *);
float vulkui_date_picker_height(const VulkUI *);
/* The second tap chooses *end; until then its year is 0. */
bool vulkui_date_range_picker(VulkUI *, VulkUIID, VulkUIRect, VulkUIDate *start,
                              VulkUIDate *end, const VulkUIDatePicker *);
bool vulkui_time_picker(VulkUI *, VulkUIID, VulkUIRect, VulkUITime *,
                        const VulkUITimePicker *);
float vulkui_time_picker_height(const VulkUI *);
/* In a dialog. What is given only changes with VULKUI_CONFIRMED. */
VulkUIAnswer vulkui_date_dialog(VulkUI *, VulkUIID, VulkUIDate *,
                                const VulkUIDatePicker *);
VulkUIAnswer vulkui_time_dialog(VulkUI *, VulkUIID, VulkUITime *,
                                const VulkUITimePicker *);

#ifdef __cplusplus
}
#endif

#endif
