/* SPDX-License-Identifier: GPL-3.0-only
 *
 * Material 3: its theme, its shapes and its components, with the colors and the
 * animations of the ones of Jetpack Compose (Material 3 Expressive). It is a
 * module, vulkui::md3, for who wants it: vulkui.h works without it.
 *
 * - The last parameter of a component is a struct with what is optional. It may
 *   be NULL, and 0 in any of its fields is the usual value:
 *
 *      m3_button(ui, ID_SAVE, r, "Save", NULL); // the usual one
 *      m3_button(ui, ID_SAVE, r, "Save",
 *                &(M3Button){ .style = M3_TONAL, .icon = VULKUI_ICON_SAVE });
 *
 * - Where the size of a rectangle is 0 the component has its natural size, that
 *   the functions called m3_..._width() and m3_..._height() tell before.
 * - Rectangles are in pixels, as everywhere; the sizes in the structs are dp.
 * - Each component takes a single id, even the ones with many parts.
 * - The colors are the ones of the theme: vulkui_set_theme().
 */
#ifndef VULKUI_MD3_H
#define VULKUI_MD3_H

#include <vulkui/icons.h>
#include <vulkui/vulkui.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---- theme ---- */

/* The color roles of Material 3. "on" is what is drawn over the other one. */
typedef struct VulkUITheme {
        bool dark;
        /* motion without bounces: the "standard" scheme instead of the
         * "expressive" one */
        bool calm;

        VulkUIColor background, on_background; /* the whole window */
        VulkUIColor primary, on_primary;
        VulkUIColor primary_container, on_primary_container;
        VulkUIColor secondary, on_secondary;
        VulkUIColor secondary_container, on_secondary_container;
        VulkUIColor tertiary, on_tertiary;
        VulkUIColor tertiary_container, on_tertiary_container;
        VulkUIColor error, on_error;
        VulkUIColor error_container, on_error_container;

        VulkUIColor surface, on_surface;
        VulkUIColor surface_variant, on_surface_variant;
        VulkUIColor surface_dim, surface_bright;
        VulkUIColor surface_container_lowest, surface_container_low;
        VulkUIColor surface_container; /* cards, bars and menus */
        VulkUIColor surface_container_high, surface_container_highest;
        VulkUIColor inverse_surface, inverse_on_surface, inverse_primary;
        VulkUIColor outline, outline_variant;
        VulkUIColor scrim; /* behind sheets and dialogs */
        VulkUIColor shadow;

        /* the same in the light and in the dark theme */
        VulkUIColor primary_fixed, primary_fixed_dim;
        VulkUIColor on_primary_fixed, on_primary_fixed_variant;
        VulkUIColor secondary_fixed, secondary_fixed_dim;
        VulkUIColor on_secondary_fixed, on_secondary_fixed_variant;
        VulkUIColor tertiary_fixed, tertiary_fixed_dim;
        VulkUIColor on_tertiary_fixed, on_tertiary_fixed_variant;
} VulkUITheme;

/* How the palettes come out of one color, as in Material You. */
typedef enum VulkUIVariant {
        VULKUI_TONAL_SPOT, /* the usual one */
        VULKUI_NEUTRAL, /* almost gray */
        VULKUI_VIBRANT,
        VULKUI_EXPRESSIVE, /* the hue of the color is not the main one */
        VULKUI_RAINBOW,
        VULKUI_FRUIT_SALAD,
        VULKUI_MONOCHROME
} VulkUIVariant;

/* All the roles from one color, 0xRRGGBB. */
VulkUITheme vulkui_theme_from_color(bool dark, uint32_t color, VulkUIVariant);
/* vulkui_theme_from_color() with VULKUI_TONAL_SPOT */
VulkUITheme vulkui_default_theme(bool dark, uint32_t accent);
/* The purple one: lightColorScheme() and darkColorScheme() of Compose. */
VulkUITheme vulkui_baseline_theme(bool dark);
/* One tone, from 0 (black) to 100 (white), of the hue and chroma of a color:
 * what the palettes are made of. 0xRRGGBB. */
uint32_t vulkui_tone(uint32_t rgb, float tone);
/* from now on; may be called in the middle of a frame */
void vulkui_set_theme(VulkUI *, const VulkUITheme *);
const VulkUITheme *vulkui_theme(const VulkUI *);

/* ---- shapes ---- */

/* The shapes of Material 3 Expressive. */
typedef enum VulkUIShape {
        VULKUI_CIRCLE,
        VULKUI_SQUARE,
        VULKUI_SLANTED,
        VULKUI_ARCH,
        VULKUI_FAN,
        VULKUI_ARROW,
        VULKUI_SEMI_CIRCLE,
        VULKUI_OVAL,
        VULKUI_PILL,
        VULKUI_TRIANGLE,
        VULKUI_DIAMOND,
        VULKUI_CLAM_SHELL,
        VULKUI_PENTAGON,
        VULKUI_GEM,
        VULKUI_SUNNY,
        VULKUI_VERY_SUNNY,
        VULKUI_COOKIE_4,
        VULKUI_COOKIE_6,
        VULKUI_COOKIE_7,
        VULKUI_COOKIE_9,
        VULKUI_COOKIE_12,
        VULKUI_GHOSTISH,
        VULKUI_CLOVER_4,
        VULKUI_CLOVER_8,
        VULKUI_BURST,
        VULKUI_SOFT_BURST,
        VULKUI_BOOM,
        VULKUI_SOFT_BOOM,
        VULKUI_FLOWER,
        VULKUI_PUFFY,
        VULKUI_PUFFY_DIAMOND,
        VULKUI_PIXEL_CIRCLE,
        VULKUI_PIXEL_TRIANGLE,
        VULKUI_BUN,
        VULKUI_HEART,
        VULKUI_SHAPE_COUNT
} VulkUIShape;

/* t goes from 0 (the first shape) to 1 (the second one), and a bit beyond;
 * angle in radians */
void vulkui_draw_shape(VulkUI *, VulkUIRect, VulkUIShape, VulkUIShape, float t,
                       float angle, VulkUIColor);

/* ---- what is touched ---- */

/* How the widgets show that they are being touched: a layer of the color of
 * what is over them, stronger while a mouse is there, and the wave that starts
 * at the finger. After the background, before the text. */
void vulkui_draw_state(VulkUI *, VulkUIID, VulkUIRect, float radius,
                       VulkUIColor);

/* ---- sizes ---- */

typedef enum M3Size {
        M3_SMALL, /* the usual one: buttons of 40 dp */
        M3_XSMALL, /* 32 */
        M3_MEDIUM, /* 56 */
        M3_LARGE, /* 96 */
        M3_XLARGE /* 136 */
} M3Size;

/* ---- buttons ---- */

typedef enum M3ButtonStyle {
        M3_FILLED,
        M3_TONAL,
        M3_ELEVATED,
        M3_OUTLINED,
        M3_TEXT /* only the label */
} M3ButtonStyle;

typedef struct M3Button {
        M3ButtonStyle style;
        M3Size size;
        VulkUIIcon icon;
        bool square; /* instead of a pill */
        bool disabled;
        bool toggle, on; /* it can be on or off; the program changes it */
        VulkUIColor container, content; /* other colors */
} M3Button;

/* true when clicked */
bool m3_button(VulkUI *, VulkUIID, VulkUIRect, const char *label,
               const M3Button *);
float m3_button_width(const VulkUI *, const char *label, const M3Button *);
float m3_button_height(const VulkUI *, M3Size);

/* Buttons side by side, over the whole width, that push the others when they
 * are pressed. */
typedef struct M3ButtonGroup {
        const char *const *labels; /* these or the icons may be NULL */
        const VulkUIIcon *icons;
        int n;
        uint32_t on; /* bit i: button i is selected */
        M3Size size;
        M3ButtonStyle style;
        bool connected; /* no space between them: one choice, or a few */
        bool disabled;
} M3ButtonGroup;

/* the one that was clicked, or -1 */
int m3_button_group(VulkUI *, VulkUIID, VulkUIRect, const M3ButtonGroup *);

/* A button with another one next to it that opens a menu: changes *open. True
 * when the first one is clicked. */
bool m3_split_button(VulkUI *, VulkUIID, VulkUIRect, const char *label,
                     bool *open, const M3Button *);
float m3_split_button_width(const VulkUI *, const char *label,
                            const M3Button *);

typedef enum M3IconStyle {
        M3_ICON_STANDARD, /* no background */
        M3_ICON_FILLED,
        M3_ICON_TONAL,
        M3_ICON_OUTLINED
} M3IconStyle;

typedef enum M3Width { M3_UNIFORM, M3_NARROW, M3_WIDE } M3Width;

typedef struct M3IconButton {
        M3IconStyle style;
        M3Size size;
        M3Width width;
        bool square;
        bool disabled;
        bool toggle, on; /* the icon is filled when it is on */
        VulkUIColor content; /* another color */
} M3IconButton;

bool m3_icon_button(VulkUI *, VulkUIID, VulkUIRect, VulkUIIcon,
                    const M3IconButton *);
float m3_icon_button_width(const VulkUI *, const M3IconButton *);

/* Segments with a common border: M3ButtonGroup with .connected is the newer
 * version. Returns the one that was clicked, or -1. */
int m3_segmented_buttons(VulkUI *, VulkUIID, VulkUIRect,
                         const char *const *labels, int n, uint32_t on);

/* ---- floating action buttons ---- */

typedef enum M3FabSize {
        M3_FAB_REGULAR, /* 56 dp */
        M3_FAB_SMALL, /* 40 */
        M3_FAB_MEDIUM, /* 80 */
        M3_FAB_LARGE /* 96 */
} M3FabSize;

typedef enum M3Accent {
        M3_PRIMARY_CONTAINER,
        M3_SECONDARY_CONTAINER,
        M3_TERTIARY_CONTAINER,
        M3_PRIMARY,
        M3_SECONDARY,
        M3_TERTIARY
} M3Accent;

typedef struct M3Fab {
        M3FabSize size;
        M3Accent color;
        const char *label; /* makes it an extended one */
        bool collapsed; /* hides the label, while a list goes down */
        bool hidden; /* it leaves; go on calling it */
        float margin; /* dp from the corner of the area; 0: 16 */
} M3Fab;

/* in the bottom right corner of an area */
bool m3_fab(VulkUI *, VulkUIID, VulkUIRect area, VulkUIIcon, const M3Fab *);

/* What lists of things are made of. */
typedef struct M3Item {
        const char *label;
        const char *supporting; /* a smaller text under it */
        VulkUIIcon icon;
        const char *trailing; /* a text at the end */
        VulkUIIcon trailing_icon;
        const char *badge; /* "" is only a dot */
        bool on, disabled;
        bool divider; /* a line, or a space, before it */
} M3Item;

/* A button that opens a few others. Changes *open; returns the item that was
 * clicked, or -1. */
int m3_fab_menu(VulkUI *, VulkUIID, VulkUIRect area, VulkUIIcon, const M3Item *,
                int n, bool *open);

/* ---- checkboxes, radio buttons and switches ---- */

/* In the middle of the rectangle; the natural size is 48 x 48 dp, and 52 x 48
 * for a switch. */
typedef struct M3Toggle {
        bool disabled;
        bool error; /* checkbox: it is required */
        VulkUIIcon icon, off_icon; /* inside of the switch */
        VulkUIRect row; /* a tap in any place of it counts too */
} M3Toggle;

/* true when it changed */
bool m3_checkbox(VulkUI *, VulkUIID, VulkUIRect, bool *on, const M3Toggle *);
bool m3_switch(VulkUI *, VulkUIID, VulkUIRect, bool *on, const M3Toggle *);

typedef enum M3Check { M3_OFF, M3_ON, M3_MIXED } M3Check;

/* true when clicked */
bool m3_tristate_checkbox(VulkUI *, VulkUIID, VulkUIRect, M3Check,
                          const M3Toggle *);
bool m3_radio_button(VulkUI *, VulkUIID, VulkUIRect, bool on, const M3Toggle *);

/* ---- sliders ---- */

typedef struct M3Slider {
        int steps; /* stops between the ends; 0: anywhere */
        bool centered; /* filled from the middle, not from the start */
        bool vertical; /* from the bottom to the top */
        bool disabled;
        float thickness; /* dp: 16 (the usual one), 24, 40, 56 or 96 */
        const char *label; /* over the handle while it moves */
} M3Slider;

/* value goes from 0 to 1; true while it changes */
bool m3_slider(VulkUI *, VulkUIID, VulkUIRect, float *value, const M3Slider *);
/* two of them, from *start to *end; .centered and .vertical do not matter */
bool m3_range_slider(VulkUI *, VulkUIID, VulkUIRect, float *start, float *end,
                     const M3Slider *);
/* from side to side, with the handle */
float m3_slider_height(const VulkUI *, const M3Slider *);

/* ---- progress ---- */

#define M3_INDETERMINATE (-1.f)

typedef struct M3Progress {
        bool wavy;
        float thickness; /* dp; 0: 4 */
        VulkUIColor color, track;
} M3Progress;

/* value goes from 0 to 1, or is M3_INDETERMINATE */
void m3_linear_progress(VulkUI *, VulkUIID, VulkUIRect, float value,
                        const M3Progress *);
/* 40 x 40 dp, or 48 x 48 if it is wavy */
void m3_circular_progress(VulkUI *, VulkUIID, VulkUIRect, float value,
                          const M3Progress *);

/* A shape that becomes another, for short waits. 48 x 48 dp; contained: over a
 * circle. With a value, it follows it instead: see m3_pull_to_refresh(). */
void m3_loading(VulkUI *, VulkUIID, VulkUIRect, float value, bool contained);

/* ---- text fields ---- */

typedef struct M3TextField {
        bool outlined; /* a border instead of a background */
        bool round; /* round ends and no line, as the one of a search */
        const char *label; /* goes to the top when there is a text */
        const char *placeholder; /* shown while there is no text */
        const char *prefix, *suffix;
        const char *supporting; /* under it */
        int limit; /* shows under it how many letters there are, of how many */
        VulkUIIcon icon, trailing_icon;
        bool *trailing_clicked; /* makes a button of that icon */
        int lines; /* how many are seen, if there may be more than one */
        VulkUIInput input;
        bool password; /* dots instead of letters */
        bool error, disabled;
} M3TextField;

/* A tap on it opens the keyboard. The text is changed in place; size is the one
 * of the buffer, in bytes. True when it changed. The rectangle includes what is
 * under it, and in an outlined one the space for the label over the border. */
bool m3_text_field(VulkUI *, VulkUIID, VulkUIRect, char *text, size_t size,
                   const M3TextField *);
float m3_text_field_height(const VulkUI *, float width, const M3TextField *);

/* ---- chips and badges ---- */

typedef enum M3ChipStyle {
        M3_CHIP_ASSIST, /* does something */
        M3_CHIP_FILTER, /* on or off */
        M3_CHIP_INPUT, /* something that was typed */
        M3_CHIP_SUGGESTION
} M3ChipStyle;

typedef struct M3Chip {
        M3ChipStyle style;
        bool elevated;
        bool on, disabled;
        VulkUIIcon icon; /* a filter has a mark instead while it is on */
        VulkUIImage avatar;
        VulkUIIcon trailing_icon;
        bool *trailing_clicked; /* makes a button of that icon */
} M3Chip;

bool m3_chip(VulkUI *, VulkUIID, VulkUIRect, const char *label, const M3Chip *);
/* it changes while a filter is turned on or off */
float m3_chip_width(VulkUI *, VulkUIID, const char *label, const M3Chip *);

/* On the top right corner of an icon. NULL or "": only a dot. */
void m3_badge(VulkUI *, VulkUIRect icon, const char *text);

/* ---- cards, dividers and lists ---- */

typedef enum M3CardStyle {
        M3_CARD_FILLED,
        M3_CARD_ELEVATED,
        M3_CARD_OUTLINED
} M3CardStyle;

typedef struct M3Card {
        M3CardStyle style;
        bool disabled;
        float radius; /* dp; 0: 12 */
} M3Card;

/* Only the box: draw the contents over it. With an id of 0 it cannot be
 * clicked. */
bool m3_card(VulkUI *, VulkUIID, VulkUIRect, const M3Card *);

/* a line in the middle of the rectangle, along its longest side */
void m3_divider(VulkUI *, VulkUIRect);

typedef struct M3ListItem {
        const char *overline; /* over the text */
        const char *supporting; /* under it; up to 2 lines */
        const char *trailing; /* a small text at the end */
        VulkUIIcon icon, trailing_icon;
        VulkUIImage image; /* a square of 56 dp */
        const char *avatar; /* a letter or two in a circle */
        bool on, disabled;
        /* Expressive lists, of items with 2 dp between them: which one it is,
         * from 0 on, and how many there are. */
        int index, count;
        /* room at the end for something else, as a switch, and where it is */
        float space; /* dp */
        VulkUIRect *space_at;
} M3ListItem;

/* with an id of 0 it cannot be clicked */
bool m3_list_item(VulkUI *, VulkUIID, VulkUIRect, const char *text,
                  const M3ListItem *);
float m3_list_item_height(const VulkUI *, float width, const char *text,
                          const M3ListItem *);

/* A bar that tells which part of a list is seen, and that moves it. Call it
 * after the list, with a rectangle at its right or under it: the longest side
 * tells the direction. Not drawn if everything fits. True while it is moved. */
bool vulkui_scrollbar(VulkUI *, VulkUIID, VulkUIRect, VulkUIID list);

/* ---- menus ---- */

typedef struct M3Menu {
        bool expressive; /* rounder, with the parts apart from each other */
        bool vibrant; /* the same, with stronger colors */
        bool as_wide; /* as the anchor */
} M3Menu;

/* While *open is true, shows a list of things to do next to the anchor. Returns
 * the one that was clicked, or -1, and changes *open. */
int m3_menu(VulkUI *, VulkUIID, VulkUIRect anchor, const M3Item *, int n,
            bool *open, const M3Menu *);

/* A text field with a menu, to choose one of a few texts. True when *selected
 * changed; -1 is none of them. */
bool m3_select(VulkUI *, VulkUIID, VulkUIRect, const char *const *options,
               int n, int *selected, const M3TextField *);

/* ---- tooltips, snackbars and dialogs ---- */

/* A small text next to a widget, while a mouse is over it or after a long
 * press. Call it after the widget, with its id. */
void m3_tooltip(VulkUI *, VulkUIID widget, VulkUIRect anchor, const char *text);

typedef struct M3RichTooltip {
        const char *title, *text;
        const char *action; /* the label of a button */
} M3RichTooltip;

/* While *open is true. True when the action was clicked. */
bool m3_rich_tooltip(VulkUI *, VulkUIID, VulkUIRect anchor,
                     const M3RichTooltip *, bool *open);

/* Stop showing what gave any answer but the first one. */
typedef enum M3Answer { M3_WAITING, M3_CONFIRMED, M3_DISMISSED } M3Answer;

typedef struct M3Snackbar {
        const char *action; /* M3_CONFIRMED */
        bool close; /* has a button for it */
        float seconds; /* 0: 4 */
} M3Snackbar;

/* A message at the bottom of an area, that leaves by itself. */
M3Answer m3_snackbar(VulkUI *, VulkUIID, VulkUIRect area, const char *text,
                     const M3Snackbar *);

typedef struct M3Alert {
        VulkUIIcon icon;
        const char *title, *text;
        const char *confirm, *dismiss; /* buttons; the second one is optional */
} M3Alert;

M3Answer m3_alert(VulkUI *, VulkUIID, const M3Alert *);

/* ---- navigation ---- */

typedef struct M3NavigationBar {
        bool compact; /* 64 dp instead of 80 */
        bool sideways; /* compact, with the labels next to the icons */
} M3NavigationBar;

/* At the bottom of an area. Returns the one that was clicked, or -1. */
int m3_navigation_bar(VulkUI *, VulkUIID, VulkUIRect area, const M3Item *,
                      int n, int selected, const M3NavigationBar *);
/* with what the system bars cover */
float m3_navigation_bar_height(const VulkUI *, const M3NavigationBar *);

typedef struct M3NavigationRail {
        bool wide; /* 96 dp instead of 80 */
        bool expanded; /* a wide one, with the labels next to the icons */
        VulkUIIcon menu; /* a button over the others */
        bool *menu_clicked;
} M3NavigationRail;

/* On the left of an area. Returns the one that was clicked, or -1. */
int m3_navigation_rail(VulkUI *, VulkUIID, VulkUIRect area, const M3Item *,
                       int n, int selected, const M3NavigationRail *);
/* it changes while it expands */
float m3_navigation_rail_width(VulkUI *, VulkUIID, const M3Item *, int n,
                               const M3NavigationRail *);

/* A panel that comes from the left while *open is true; changes it when it is
 * closed. If it returns true draw what goes in it, from the top of *content
 * down, and call m3_drawer_end(). */
bool m3_drawer_begin(VulkUI *, VulkUIID, bool *open, VulkUIColumn *content);
void m3_drawer_end(VulkUI *);
/* A place to go: in a drawer, or in a panel that is always there. 56 dp high.
 * True when clicked. */
bool m3_drawer_item(VulkUI *, VulkUIID, VulkUIRect, const M3Item *);
void m3_drawer_title(VulkUI *, VulkUIRect, const char *text);

typedef struct M3Tabs {
        bool secondary; /* the line is as wide as the tab */
        bool scrolls; /* each one as wide as it needs */
        bool sideways; /* the icons next to the labels */
        const float *position; /* the line is here, between two tabs: the one of
                                * vulkui_pager_position() */
} M3Tabs;

/* returns the one that was clicked, or -1 */
int m3_tabs(VulkUI *, VulkUIID, VulkUIRect, const M3Item *, int n, int selected,
            const M3Tabs *);
float m3_tabs_height(const VulkUI *, const M3Item *, int n, const M3Tabs *);

/* ---- app bars ---- */

typedef enum M3BarStyle {
        M3_BAR_SMALL,
        M3_BAR_CENTERED, /* a small one, with the title in the middle */
        M3_BAR_MEDIUM, /* these two get smaller as the list goes down */
        M3_BAR_LARGE
} M3BarStyle;

typedef struct M3AppBar {
        M3BarStyle style;
        const char *subtitle;
        bool flexible; /* the newer medium and large ones: larger titles */
        VulkUIID list; /* the vertical list under it: see below */
        bool hides; /* the small ones: leaves while the list goes down */
        VulkUIIcon icon; /* at the start: a menu, or an arrow */
        const M3Item *actions; /* icons at the end; no more than 3 */
        int n;
} M3AppBar;

/* what m3_app_bar() returns when its first icon is clicked */
#define M3_NAVIGATION (-2)

/* At the top of an area. Returns the action that was clicked, M3_NAVIGATION, or
 * -1. To make it follow a list, draw the list before the bar, like this:
 *
 *      M3AppBar bar = { .style = M3_BAR_LARGE, .list = ID_LIST };
 *      VulkUIRect page = m3_app_bar_page(ui, area, &bar);
 *      VulkUIColumn list = vulkui_scroll_begin(ui, ID_LIST, page, gap);
 *
 *      // the list starts under the bar, and goes behind it
 *      list.y += m3_app_bar_space(ui, &bar);
 *      ...
 *      vulkui_scroll_end(ui, ID_LIST, &list);
 *      m3_app_bar(ui, ID_BAR, area, "Title", &bar);
 */
int m3_app_bar(VulkUI *, VulkUIID, VulkUIRect area, const char *title,
               const M3AppBar *);
/* where the list goes */
VulkUIRect m3_app_bar_page(const VulkUI *, VulkUIRect area, const M3AppBar *);
/* how much of the beginning of the list the bar covers at first */
float m3_app_bar_space(const VulkUI *, const M3AppBar *);

typedef struct M3BottomBar {
        bool flexible; /* 64 dp instead of 80, with the icons spread */
        VulkUIIcon fab; /* a floating action button at the end */
} M3BottomBar;

/* Icons at the bottom of an area. Returns the one that was clicked, n for the
 * floating action button, or -1. */
int m3_bottom_app_bar(VulkUI *, VulkUIID, VulkUIRect area, const M3Item *,
                      int n, const M3BottomBar *);
/* with what the system bars cover */
float m3_bottom_app_bar_height(const VulkUI *, const M3BottomBar *);

typedef struct M3Toolbar {
        bool vibrant; /* stronger colors */
        bool vertical; /* on the right, instead of at the bottom */
        VulkUIIcon fab; /* a button next to it */
        /* While a list goes down: only the items from first on stay, and only
         * this many. With a button next to it, only the button does. */
        bool collapsed;
        int first, count;
} M3Toolbar;

/* Icons that float over the end of an area; the ones with .on are selected.
 * Returns like m3_bottom_app_bar(). */
int m3_floating_toolbar(VulkUI *, VulkUIID, VulkUIRect area, const M3Item *,
                        int n, const M3Toolbar *);

/* ---- search ---- */

typedef struct M3Search {
        const char *placeholder;
        VulkUIIcon icon, trailing_icon;
        bool *trailing_clicked;
        bool docked; /* opens under the bar, not over the whole screen */
} M3Search;

/* A bar of 56 dp, that opens to search when it is tapped. If it returns true,
 * draw what was found in *results, and call m3_search_end(). To close it, make
 * *open false. */
bool m3_search_begin(VulkUI *, VulkUIID, VulkUIRect, char *text, size_t size,
                     bool *open, const M3Search *, VulkUIRect *results);
void m3_search_end(VulkUI *);

/* ---- carousels ---- */

typedef enum M3CarouselStyle {
        M3_MULTI_BROWSE, /* large items, and then smaller ones */
        M3_UNCONTAINED, /* all with the same size, cut at the end */
        M3_HERO, /* a large one and a small one */
        M3_CENTERED_HERO /* a small one at each side */
} M3CarouselStyle;

typedef struct M3Carousel {
        M3CarouselStyle style;
        float item; /* dp, how wide the large ones should be; 0: 186 */
        float gap; /* dp; 0: 8 */
        float radius; /* dp; 0: 28 */
} M3Carousel;

typedef struct M3Slides {
        int i; /* which one to draw */
        VulkUIRect whole; /* here */
        VulkUIRect seen; /* and what can be seen of it */
        int clicked; /* in the end, or -1 */

        /* of the library: */
        VulkUIID id;
        VulkUIRect area;
        int n, key_count;
        float offset, size, gap, radius;
        float keys[24][3];
} M3Slides;

/* Items side by side that change their size as they move. Never leave the loop
 * before its end:
 *
 *      M3Slides s = m3_carousel(ui, ID_PHOTOS, r, 10, NULL);
 *
 *      // only the ones that are seen: s.i is which one
 *      while (m3_next_slide(ui, &s))
 *              vulkui_draw_image(ui, photos[s.i], s.whole, 0);
 */
M3Slides m3_carousel(VulkUI *, VulkUIID, VulkUIRect, int n, const M3Carousel *);
bool m3_next_slide(VulkUI *, M3Slides *);

/* ---- gestures ---- */

typedef struct M3Pull {
        bool expressive; /* a shape, instead of an arrow */
} M3Pull;

/* Pulling down a list that is at its beginning. Call it after the list, that
 * fills the area. True when it has to be loaded again: then *refreshing is
 * true, until the program makes it false. */
bool m3_pull_to_refresh(VulkUI *, VulkUIID, VulkUIRect area, VulkUIID list,
                        bool *refreshing, const M3Pull *);

typedef enum M3Swipe { M3_NO_SWIPE, M3_SWIPED_RIGHT, M3_SWIPED_LEFT } M3Swipe;

typedef struct M3SwipeOptions {
        bool only_left, only_right;
} M3SwipeOptions;

/* A row that a finger takes out of the screen. Draw what is behind it, call
 * this, that changes row->x, and then draw the row. When it returns something
 * else than M3_NO_SWIPE remove the row: if not, it comes back. */
M3Swipe m3_swipe(VulkUI *, VulkUIID, VulkUIRect *row, const M3SwipeOptions *);

/* ---- date and time ---- */

typedef struct M3Date {
        int year, month, day; /* from 1 on; year 0: none */
} M3Date;

/* The texts are in English if they are NULL. */
typedef struct M3DatePicker {
        const char *title; /* "Select date" */
        const char *headline; /* the date, as it should be written */
        const char *confirm, *cancel; /* "OK" and "Cancel", in a dialog */
        const char *const *months; /* 12 */
        const char *const *weekdays; /* 7, from Sunday on; a letter each */
        const char *label; /* "Date", over what is typed */
        const char *pattern; /* "MM/DD/YYYY": how it is typed */
        const char *error; /* "Invalid date" */
        int first_weekday; /* 0 is Sunday */
        M3Date today; /* has a circle around it */
        M3Date min, max; /* these too; the years go from 1900 to 2100 */
        bool input; /* starts by asking to type it */
        bool no_input; /* has no button for it */
} M3DatePicker;

/* A calendar of 360 x 512 dp. True when the date changed. */
bool m3_date_picker(VulkUI *, VulkUIID, VulkUIRect, M3Date *,
                    const M3DatePicker *);
/* In a dialog. *date only changes with M3_CONFIRMED. */
M3Answer m3_date_dialog(VulkUI *, VulkUIID, M3Date *, const M3DatePicker *);

/* The months are in a list, over the whole rectangle. The second tap chooses
 * *end; until then its year is 0. */
bool m3_date_range_picker(VulkUI *, VulkUIID, VulkUIRect, M3Date *start,
                          M3Date *end, const M3DatePicker *);

typedef struct M3Time {
        int hour, minute; /* 0 to 23, 0 to 59 */
} M3Time;

typedef struct M3TimePicker {
        const char *title; /* "Select time" */
        const char *confirm, *cancel;
        const char *am, *pm;
        const char *hour, *minute; /* under what is typed */
        bool hours24;
        bool input; /* starts by asking to type it */
} M3TimePicker;

/* A clock of 280 x 396 dp. True when the time changed. */
bool m3_time_picker(VulkUI *, VulkUIID, VulkUIRect, M3Time *,
                    const M3TimePicker *);
/* Two fields to type it, 280 x 95 dp. */
bool m3_time_input(VulkUI *, VulkUIID, VulkUIRect, M3Time *,
                   const M3TimePicker *);
/* In a dialog, with a button to go from one to the other. *time only changes
 * with M3_CONFIRMED. */
M3Answer m3_time_dialog(VulkUI *, VulkUIID, M3Time *, const M3TimePicker *);

/* ---- a box, sheets and dialogs of your own ---- */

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

/* ---- the short way ---- */

/* To the most common components, with fewer choices. With adaptive.h, these are
 * made of Liquid Glass on macOS and iOS. */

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

#define VULKUI_COLOR_PICKER_HEIGHT 272 /* dp */

typedef struct VulkUIColorPicker {
        float h, s, v;
        uint32_t color; /* 0xRRGGBB */
        char hex[12]; /* being typed */
} VulkUIColorPicker;

/* Call before the first vulkui_color_picker(), or to change its color. */
void vulkui_color_picker_set(VulkUIColorPicker *, uint32_t rgb);
/* Takes 3 ids. True when the color changed. */
bool vulkui_color_picker(VulkUI *, VulkUIID first, VulkUIRect,
                         VulkUIColorPicker *);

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

#ifdef __cplusplus
}
#endif

#endif
