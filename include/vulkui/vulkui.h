/* SPDX-License-Identifier: GPL-3.0-only
 *
 * VulkUI: a small immediate-mode UI library in C, drawn with Vulkan.
 *
 * This is the core: frames, layout, text, shapes, animations and the simplest
 * widgets. The components of Material 3 are in material.h.
 *
 * Immediate mode means that there are no widget objects. For every frame the
 * program describes the whole interface again, and each widget function draws
 * it, looks at the touch and returns what happened:
 *
 *      vulkui_begin(ui, &frame);
 *      if (vulkui_button(ui, ID_SAVE, rect, "Save", VULKUI_PRIMARY, true))
 *              save();
 *      vulkui_end(ui);
 *      vulkui_present(ui);
 *
 * - Everything lives in a VulkUI; there are no global variables. Use each
 *   one from a single thread.
 * - Positions and sizes are in pixels, from the top left corner. vulkui_dp()
 *   converts from density-independent units.
 * - Texts are UTF-8. Characters that are not in the font are drawn as "?".
 *
 * This header needs neither Vulkan nor any system. app.h runs a program on
 * Android, Windows, Linux and macOS; vulkan.h is for who already has a window.
 */
#ifndef VULKUI_H
#define VULKUI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define VULKUI_VERSION_MAJOR 0
#define VULKUI_VERSION_MINOR 4

typedef struct VulkUI VulkUI;

/* Chosen by the program, one for each widget on the screen. Lists add their
 * index to a base value. 0 means no widget. */
typedef uint32_t VulkUIID;

/* Made by vulkui_rgb(). */
typedef uint32_t VulkUIColor;

typedef struct VulkUIRect {
        float x, y, w, h;
} VulkUIRect;

/* ---- life cycle ---- */

/* The styles of text. The first five are the ones of the simple widgets; the
 * others are the type scale of Material 3. */
typedef enum VulkUIFont {
        VULKUI_FONT_TITLE,
        VULKUI_FONT_HEADING,
        VULKUI_FONT_BUTTON,
        VULKUI_FONT_BODY,
        VULKUI_FONT_LABEL,
        VULKUI_FONT_COUNT, /* of the ones above */

        VULKUI_DISPLAY_LARGE = VULKUI_FONT_COUNT,
        VULKUI_DISPLAY_MEDIUM,
        VULKUI_DISPLAY_SMALL,
        VULKUI_HEADLINE_LARGE,
        VULKUI_HEADLINE_MEDIUM,
        VULKUI_HEADLINE_SMALL,
        VULKUI_TITLE_LARGE,
        VULKUI_TITLE_MEDIUM,
        VULKUI_TITLE_SMALL,
        VULKUI_BODY_LARGE,
        VULKUI_BODY_MEDIUM,
        VULKUI_BODY_SMALL,
        VULKUI_LABEL_LARGE,
        VULKUI_LABEL_MEDIUM,
        VULKUI_LABEL_SMALL,
        VULKUI_STYLE_COUNT
} VulkUIFont;

/* a file in memory; copied */
typedef struct VulkUIFile {
        const void *data;
        size_t size;
} VulkUIFile;

typedef struct VulkUIConfig {
        /* Contents of a TrueType file (.ttf). If it is a variable font, as the
         * Roboto of Android 12 and later, the other weights come from it. */
        const void *font;
        size_t font_size;
        /* pixels per dp: 1 is 160 dpi. 0 means 1. */
        float density;
        /* in dp; 0 keeps the default: 30, 24, 17, 15 and 13 */
        float text_sizes[VULKUI_FONT_COUNT];
        /* Optional: the same font with weights 500 and 700. Without them, and
         * without a variable font, bold text is made from the regular one. */
        VulkUIFile medium, bold;
        /* Optional: a font with other icons. Its code points can be used
         * wherever there is a VulkUIIcon. */
        VulkUIFile icons;
        /* Optional: a font with all the letters of the same width, for
         * vulkui_mono_text(), and the slanted one. */
        VulkUIFile mono, mono_italic;
} VulkUIConfig;

/* NULL if the font is not usable or there is no memory. */
VulkUI *vulkui_create(const VulkUIConfig *);
/* also accepts NULL */
void vulkui_destroy(VulkUI *);

/* Only while detached (see vulkan.h). If it fails, the old one is kept. */
bool vulkui_set_density(VulkUI *, float density);

/* what went wrong in the last function that failed */
const char *vulkui_error(const VulkUI *);

/* ---- frames ---- */

typedef struct VulkUITouch {
        float x, y;
        bool down; /* the finger is on the screen */
        bool pressed, released; /* it just happened */
        bool cancelled; /* the system took over the gesture */
        float scroll; /* pixels, from a mouse wheel; the finger is up */
        float scroll_x; /* the same, sideways */
        bool hover; /* a mouse is over x and y, without pressing */
        bool mouse; /* it is not a finger */
        bool right; /* the other button of the mouse was pressed */
        /* How many times larger two fingers, or the wheel with Ctrl, ask for;
         * 0 is the same as 1. The finger is up. */
        float zoom;
        unsigned mods; /* the keys held: VulkUIMods */
} VulkUITouch;

typedef struct VulkUIFrame {
        float width, height;
        float inset_top, inset_bottom; /* covered by system bars */
        float inset_keyboard; /* covered by the keyboard, from the bottom */
        bool dark; /* the system is using a dark theme */
        double time; /* seconds, from any monotonic clock */
        bool back; /* the back button, or Esc, was pressed */
        const VulkUITouch *touch; /* NULL: nothing new */
} VulkUIFrame;

/* Run one frame for each touch event, and one without touch after a finger was
 * lifted. Only the last one has to be presented. */
void vulkui_begin(VulkUI *, const VulkUIFrame *);
void vulkui_end(VulkUI *);

/* the one being drawn; touch is not available here */
const VulkUIFrame *vulkui_current_frame(const VulkUI *);

/* True if the back button was pressed and nobody used it yet: from now on it is
 * used. So ask only if there is something to close, from the front to the back.
 * Sheets and dialogs already do it. */
bool vulkui_back_pressed(VulkUI *);

/* Asks for another frame even if nothing is touched. */
void vulkui_animate(VulkUI *);
/* After vulkui_end(): true if the program, or a list still moving, asked. */
bool vulkui_is_animating(const VulkUI *);
/* After vulkui_end(): seconds until the next frame has to run even if nothing
 * is touched, for a cursor that blinks or a message that leaves by itself. 0 if
 * it is animating, and less than 0 if there is nothing to wait for. */
float vulkui_wait(const VulkUI *);
/* Asks for a frame after some seconds. */
void vulkui_animate_after(VulkUI *, float seconds);

/* ---- colors ---- */

VulkUIColor vulkui_rgb(uint32_t rgb); /* 0xRRGGBB */
VulkUIColor vulkui_with_alpha(VulkUIColor, float alpha);
/* t from 0 (a) to 1 (b); the result is opaque */
VulkUIColor vulkui_mix(VulkUIColor a, VulkUIColor b, float t);
/* true if black text reads better than white on it */
bool vulkui_is_light(VulkUIColor);

/* 0xRRGGBB; h, s and v go from 0 to 1. For grays h, and for black also s, are
 * left as they were. */
void vulkui_rgb_to_hsv(uint32_t rgb, float *h, float *s, float *v);
uint32_t vulkui_hsv_to_rgb(float h, float s, float v);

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

/* ---- layout ---- */

/* In whole pixels, as Compose does to the sizes of a layout: what is placed
 * with it has sharp edges and the same pixels as there. Less than one pixel
 * stays as it is. */
float vulkui_dp(const VulkUI *, float dp);
/* with a fraction, for what is only drawn: strokes and corners */
float vulkui_dp_exact(const VulkUI *, float dp);

VulkUIRect vulkui_inset(VulkUIRect, float by);
/* splits r into n equal parts, side by side, and returns part i */
VulkUIRect vulkui_split(VulkUIRect r, int i, int n, float gap);
/* a rectangle with this size in the middle of r */
VulkUIRect vulkui_middle(VulkUIRect r, float width, float height);

/* Hands out rectangles from top to bottom. It is just a value: copy it or
 * change y at will. */
typedef struct VulkUIColumn {
        float x, y, w;
        float gap; /* between the rectangles */
} VulkUIColumn;

VulkUIRect vulkui_next(VulkUIColumn *, float height);

/* The same from left to right. With a width, what does not fit goes to another
 * line; with 0 it goes on forever. y ends as the top of the last line. */
typedef struct VulkUIRow {
        float x, y, h;
        float gap; /* also between the lines */
        float w;
        float used; /* of the current line; starts as 0 */
} VulkUIRow;

VulkUIRect vulkui_next_in_row(VulkUIRow *, float width);

/* A rounded box around what is drawn until vulkui_card_end(). Its height is the
 * one of the previous frame, so it does not have to be known. */
VulkUIColumn vulkui_card_begin(VulkUI *, VulkUIID, VulkUIColumn *parent,
                               float gap);
void vulkui_card_end(VulkUI *, VulkUIID, VulkUIColumn *parent,
                     const VulkUIColumn *card);

/* A list that scrolls inside area. The next frames remember its position.
 *
 *      VulkUIColumn list = vulkui_scroll_begin(ui, ID_LIST, area, gap);
 *      ... vulkui_next(&list, height) ...
 *      vulkui_scroll_end(ui, ID_LIST, &list);
 */
VulkUIColumn vulkui_scroll_begin(VulkUI *, VulkUIID, VulkUIRect area,
                                 float gap);
void vulkui_scroll_end(VulkUI *, VulkUIID, const VulkUIColumn *list);
void vulkui_scroll_to(VulkUI *, VulkUIID, float offset);
/* how far it is, and how far it can go (0: everything fits) */
float vulkui_scroll_offset(VulkUI *, VulkUIID, float *limit);
/* A bar that tells which part of a list is seen, and that moves it. Call it
 * after the list, with a rectangle at its right or under it: the longest side
 * tells the direction. Not drawn if everything fits. True while it is moved. */
bool vulkui_scrollbar(VulkUI *, VulkUIID, VulkUIRect, VulkUIID list);

/* The same, sideways. */
VulkUIRow vulkui_scroll_row_begin(VulkUI *, VulkUIID, VulkUIRect area,
                                  float gap);
void vulkui_scroll_row_end(VulkUI *, VulkUIID, const VulkUIRow *);

/* Until the matching pop, nothing is drawn or touched outside of the rectangle
 * (nor outside of the ones already pushed). */
void vulkui_push_clip(VulkUI *, VulkUIRect);
/* Also cuts the corners of what is drawn. One inside of another only cuts the
 * corners of the last one. */
void vulkui_push_round_clip(VulkUI *, VulkUIRect, float radius);
void vulkui_pop_clip(VulkUI *);

/* ---- animations ---- */

/* Springs, with the values of the motion schemes of Material 3. The first ones
 * are for what moves, and may pass the target a bit; the FLAT ones never do, and
 * are for colors and transparency. */
typedef enum VulkUISpring {
        VULKUI_SPRING, /* for what crosses part of the screen */
        VULKUI_SPRING_FAST, /* for small things */
        VULKUI_SPRING_FLAT,
        VULKUI_SPRING_SLOW, /* for what crosses the whole screen */
        VULKUI_SPRING_FLAT_FAST,
        VULKUI_SPRING_FLAT_SLOW
} VulkUISpring;

/* A value that goes to target by itself, frame after frame. Each one is known
 * by the widget and by part, a number from 0 on for the ones of the same widget.
 * It starts at the first target:
 *
 *      size = vulkui_spring(ui, ID_HEART, 0, liked ? 32 : 24, VULKUI_SPRING_FAST);
 */
float vulkui_spring(VulkUI *, VulkUIID, int part, float target, VulkUISpring);
/* the same, but it starts moving, from another value */
float vulkui_spring_from(VulkUI *, VulkUIID, int part, float from, float target,
                         VulkUISpring);

/* The curves of Material 3. */
typedef enum VulkUIEasing {
        VULKUI_LINEAR,
        VULKUI_EMPHASIZED,
        VULKUI_EMPHASIZED_DECELERATE, /* for what enters */
        VULKUI_EMPHASIZED_ACCELERATE, /* for what leaves */
        VULKUI_STANDARD,
        VULKUI_STANDARD_DECELERATE,
        VULKUI_STANDARD_ACCELERATE,
        VULKUI_FAST_OUT_SLOW_IN
} VulkUIEasing;

/* t from 0 to 1; so is the result */
float vulkui_ease(VulkUIEasing, float t);
/* Like vulkui_spring(), but takes a fixed time to get to a new target. */
float vulkui_tween(VulkUI *, VulkUIID, int part, float target, float seconds,
                   VulkUIEasing);

/* On by default. For who asked the system for less movement. */
void vulkui_set_animations(VulkUI *, bool on);

/* ---- sheets and dialogs ---- */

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

/* Something small over the rest, as the suggestions next to a cursor: only what
 * is under the rectangle stops reacting. It has nothing drawn, not even a
 * background. It is there while it is called; false: it cannot be drawn now. */
bool vulkui_popup_begin(VulkUI *, VulkUIID, VulkUIRect);
void vulkui_popup_end(VulkUI *);

/* ---- widgets ---- */

/* These are the short way to the most common ones. All the components of
 * Material 3, with all that they can do, are in <vulkui/material.h>. */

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

/* ---- typing ---- */

#define VULKUI_TEXT_FIELD_HEIGHT 56 /* dp, a good one */
#define VULKUI_TEXT_MAX 1024 /* bytes; the end of longer texts is lost */

/* which keyboard to ask for */
typedef enum VulkUIInput {
        VULKUI_INPUT_TEXT,
        VULKUI_INPUT_CODE, /* no suggestions nor corrections */
        VULKUI_INPUT_SOURCE /* the same, with lines and small letters */
} VulkUIInput;

/* All of it is optional. */
typedef struct VulkUITextField {
        const char *label; /* goes to the top when there is a text */
        const char *hint; /* shown while there is no text */
        VulkUIInput input;
        bool error; /* what is there is not valid */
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

/* Starts typing in a field, as if it was tapped. 0 closes the keyboard. */
void vulkui_focus(VulkUI *, VulkUIID);

/* ---- text ---- */

/* How a VulkUIFont looks. The sizes are in dp and the weights go from 100 to
 * 900; the ones that the fonts do not have become the closest. */
typedef struct VulkUITextStyle {
        float size, line_height;
        float spacing; /* between the letters */
        int weight, bold_weight; /* the second one when bold is true */
} VulkUITextStyle;

VulkUITextStyle vulkui_text_style(const VulkUI *, VulkUIFont);
void vulkui_set_text_style(VulkUI *, VulkUIFont, const VulkUITextStyle *);

float vulkui_text_size(const VulkUI *, VulkUIFont);
float vulkui_text_width(const VulkUI *, VulkUIFont, const char *);
float vulkui_bold_width(const VulkUI *, VulkUIFont, const char *);
float vulkui_line_height(const VulkUI *, VulkUIFont);

/* where the baseline of a line is, when it is in the middle of a space */
float vulkui_baseline(const VulkUI *, VulkUIFont, float y, float height);

/* y is the baseline */
void vulkui_text(VulkUI *, VulkUIFont, float x, float y, VulkUIColor,
                 const char *, bool bold);
/* ends in "..." if it does not fit */
void vulkui_text_fit(VulkUI *, VulkUIFont, float x, float y, float max_width,
                     VulkUIColor, const char *, bool bold);
void vulkui_text_center(VulkUI *, VulkUIFont, VulkUIRect, VulkUIColor,
                        const char *, bool bold);

typedef enum VulkUIAlign {
        VULKUI_LEFT,
        VULKUI_CENTER,
        VULKUI_RIGHT
} VulkUIAlign;

/* One line in the middle of the height of a rectangle, cut if it does not fit
 * in the width. */
void vulkui_label(VulkUI *, VulkUIFont, VulkUIRect, VulkUIAlign, VulkUIColor,
                  const char *, bool bold);

/* Breaks the text into lines. y is the top; returns the height. */
float vulkui_paragraph(VulkUI *, VulkUIFont, float x, float y, float width,
                       VulkUIColor, const char *);
float vulkui_paragraph_height(const VulkUI *, VulkUIFont, float width,
                              const char *);

/* ---- icons ---- */

/* A code point of the icon font: see icons.h for the names of the ones that
 * come with the library, from Material Symbols. */
typedef uint32_t VulkUIIcon;
/* add to an icon to have it filled */
#define VULKUI_ICON_FILLED 0x1000000u

/* As big as fits in the rectangle, in the middle of it. */
void vulkui_icon(VulkUI *, VulkUIIcon, VulkUIRect, VulkUIColor);

/* ---- images ---- */

typedef uint32_t VulkUIImage; /* 0: none */

/* width x height pixels of 4 bytes: red, green, blue and alpha. Copied. 0
 * without memory. */
VulkUIImage vulkui_image_create(VulkUI *, const void *rgba, uint32_t width,
                                uint32_t height);
void vulkui_image_destroy(VulkUI *, VulkUIImage);
bool vulkui_image_size(const VulkUI *, VulkUIImage, uint32_t *width,
                       uint32_t *height);
/* fills the rectangle; what does not have the same proportions is cut */
void vulkui_draw_image(VulkUI *, VulkUIImage, VulkUIRect, float radius);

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

void vulkui_draw_rect(VulkUI *, VulkUIRect, float radius, VulkUIColor);
/* a radius for each corner, from the top left one, clockwise */
void vulkui_draw_corners(VulkUI *, VulkUIRect, const float radii[4],
                         VulkUIColor);
/* the shadow of something that is above the rest; elevation in pixels */
void vulkui_draw_shadow(VulkUI *, VulkUIRect, float radius, float elevation);
/* part of a circle, with round ends; angles in radians, clockwise, 0 to the
 * right */
void vulkui_draw_arc(VulkUI *, float x, float y, float radius, float thickness,
                     float start, float sweep, VulkUIColor);
/* a line with round ends; points has n pairs of x and y */
void vulkui_draw_line(VulkUI *, const float *points, size_t n, float thickness,
                      VulkUIColor);
void vulkui_draw_outline(VulkUI *, VulkUIRect, float radius, float thickness,
                         VulkUIColor);
void vulkui_draw_circle(VulkUI *, float x, float y, float radius, VulkUIColor);
void vulkui_draw_ring(VulkUI *, float x, float y, float radius, float thickness,
                      VulkUIColor);
/* the part of a circle inside a rectangle, which is relative to its center */
void vulkui_draw_circle_part(VulkUI *, float x, float y, float radius,
                             VulkUIRect part, VulkUIColor);
/* all colors with a certain hue, and all hues */
void vulkui_draw_shades(VulkUI *, VulkUIRect, float radius, float hue);
void vulkui_draw_hues(VulkUI *, VulkUIRect, float radius);

/* ---- text in a grid ---- */

/* For code: all the letters take the same space, a cell, and the size may be any
 * number of pixels, to follow a zoom. */
typedef enum VulkUIMono {
        VULKUI_MONO_NORMAL = 0,
        VULKUI_MONO_ITALIC = 1,
        VULKUI_MONO_BOLD = 2
} VulkUIMono;

/* the width of a cell, in whole pixels */
float vulkui_mono_cell(const VulkUI *, float size);
/* how far the letters go over and under the baseline */
void vulkui_mono_metrics(const VulkUI *, float size, float *ascent,
                         float *descent);
/* y is the baseline; n in bytes; style is made of VulkUIMono */
void vulkui_mono_text(VulkUI *, float x, float y, float size, VulkUIColor,
                      const char *, size_t n, unsigned style);

/* ---- to make new widgets ---- */

/* What the finger or the mouse is doing, for the widgets being drawn now. Far
 * away from everything if there is nothing for them. */
const VulkUITouch *vulkui_touch(const VulkUI *);
/* it is over this rectangle, in a part of it that can be seen */
bool vulkui_touches(const VulkUI *, VulkUIRect);
/* 1, 2, 3...: how many times in a row the same place was pressed */
int vulkui_clicks(const VulkUI *);
/* the right button of a mouse was pressed over it */
bool vulkui_right_clicked(VulkUI *, VulkUIRect);
/* How many times larger the contents of the rectangle should be from now on: 1
 * if nobody asked. The point that should not move is the one of the touch. */
float vulkui_zoomed(VulkUI *, VulkUIRect);

/* true when the finger is lifted over the widget it pressed */
bool vulkui_clicked(VulkUI *, VulkUIID, VulkUIRect);
/* True while the finger moves something, even if it leaves the rectangle; tx
 * and ty are the position inside of it, from 0 to 1. */
bool vulkui_dragged(VulkUI *, VulkUIID, VulkUIRect, float *tx, float *ty);
/* The finger is holding this widget. In a list it takes 0.1 s to be true, since
 * the finger may be about to scroll. */
bool vulkui_is_held(const VulkUI *, VulkUIID);
/* the mouse is over it */
bool vulkui_is_hovered(const VulkUI *, VulkUIID);
/* It was held for half a second; true only once. From then on no list takes the
 * finger from it. */
bool vulkui_long_pressed(VulkUI *, VulkUIID);

typedef enum VulkUIAxis { VULKUI_VERTICAL, VULKUI_HORIZONTAL } VulkUIAxis;

/* Follows a finger that slides over the rectangle in one direction, even if it
 * started on a button. While it moves returns true, with how much in *delta; when
 * it is lifted returns false, with the speed in *speed (pixels per second),
 * which is 0 at any other time. */
bool vulkui_panned(VulkUI *, VulkUIID, VulkUIRect, VulkUIAxis, float *delta,
                   float *speed);

/* How the widgets show that they are being touched: a layer of the color of
 * what is over them, stronger while a mouse is there, and the wave that starts
 * at the finger. After the background, before the text. */
void vulkui_draw_state(VulkUI *, VulkUIID, VulkUIRect, float radius,
                       VulkUIColor);

/* The shape of the mouse, for this frame. */
typedef enum VulkUIPointer {
        VULKUI_POINTER_ARROW,
        VULKUI_POINTER_TEXT,
        VULKUI_POINTER_HAND,
        VULKUI_POINTER_SIDES /* something can be moved to the sides */
} VulkUIPointer;

void vulkui_set_pointer(VulkUI *, VulkUIPointer);

/* An id for a part of a widget, made from the one of the widget. */
VulkUIID vulkui_sub_id(VulkUIID, uint32_t part);

/* ---- keys ---- */

/* The ones with a letter, a digit or a sign are that character, in upper case:
 * 'S', '1', '/'. */
typedef enum VulkUIKey {
        VULKUI_KEY_BACKSPACE,
        VULKUI_KEY_DELETE,
        VULKUI_KEY_LEFT,
        VULKUI_KEY_RIGHT,
        VULKUI_KEY_HOME,
        VULKUI_KEY_END,
        VULKUI_KEY_ENTER,
        VULKUI_KEY_UP,
        VULKUI_KEY_DOWN,
        VULKUI_KEY_TAB,
        VULKUI_KEY_ESCAPE,
        VULKUI_KEY_PAGE_UP,
        VULKUI_KEY_PAGE_DOWN,
        VULKUI_KEY_F1 = 128 /* and so on, up to 12 */
} VulkUIKey;

typedef enum VulkUIMods {
        VULKUI_SHIFT = 1,
        VULKUI_CTRL = 2, /* the command key, in macOS */
        VULKUI_ALT = 4
} VulkUIMods;

/* True if this key was pressed with exactly these mods, and nobody used it yet:
 * from now on it is used. So a widget drawn later does not get it. */
bool vulkui_shortcut(VulkUI *, int key, unsigned mods);

/* The clipboard of the system. What vulkui_paste() returns is valid until the
 * next call, and is never NULL. */
const char *vulkui_paste(VulkUI *);
void vulkui_copy(VulkUI *, const char *text);

/* ---- to make a widget where one types ---- */

/* For what keeps its own text, as an editor of code. In each frame: ask if it
 * has the focus, do what vulkui_typed() says, and tell what is around the
 * cursor.
 *
 *      if (vulkui_clicked(ui, ID_CODE, rect))
 *              vulkui_focus(ui, ID_CODE);
 *      if (vulkui_typing(ui, ID_CODE, VULKUI_INPUT_SOURCE)) {
 *              if (vulkui_typed(ui, ID_CODE, &t))
 *                      ...
 *              vulkui_typing_near(ui, ID_CODE, line, length, cursor);
 *      }
 *
 * Only vulkui_focus() and other fields take the focus from it, so buttons can be
 * used while typing. */
bool vulkui_typing(VulkUI *, VulkUIID, VulkUIInput);

typedef struct VulkUITyped {
        /* First remove these bytes from both sides of the cursor, then put the
         * text there, and then move the cursor by this many characters. */
        size_t before, after;
        const char *text; /* never NULL */
        int move;
        int key; /* a VulkUIKey, or -1: one of these things at a time */
        unsigned mods; /* held with the key */
} VulkUITyped;

/* true if something was typed since the last frame; only once */
bool vulkui_typed(VulkUI *, VulkUIID, VulkUITyped *);
/* What the keyboard of a phone can see and change: the text around the cursor,
 * that is after some of its bytes. */
void vulkui_typing_near(VulkUI *, VulkUIID, const char *text, size_t n,
                        size_t cursor);

/* ---- to connect a keyboard (app.h already does it) ---- */

typedef struct VulkUIEditing {
        VulkUIID id;
        const char *text;
        size_t cursor; /* bytes before it */
        size_t max_length; /* bytes */
        VulkUIInput kind;
        /* changes when text or cursor were changed by something other than the
         * functions below */
        uint32_t revision;
        bool own_text; /* a widget made with vulkui_typing() */
} VulkUIEditing;

/* After vulkui_end(): false if the keyboard should not be on the screen. */
bool vulkui_editing(const VulkUI *, VulkUIEditing *);

/* What was typed. Call before vulkui_begin(), and run a frame after each one. */
void vulkui_edit_set(VulkUI *, const char *text, size_t cursor); /* all of it */
void vulkui_edit_insert(VulkUI *, const char *text); /* at the cursor */
void vulkui_edit_key(VulkUI *, VulkUIKey);
/* Any key, also the ones for vulkui_shortcut(). Not for the ones that write
 * something, unless Ctrl or Alt are held: those are vulkui_edit_insert(). */
void vulkui_key(VulkUI *, int key, unsigned mods);

/* Without this, vulkui_copy() only works inside of the program. get returns a
 * text to be freed with free(), or NULL. */
typedef struct VulkUIClipboard {
        char *(*get)(void *arg);
        void (*set)(void *arg, const char *text);
        void *arg;
} VulkUIClipboard;

void vulkui_connect_clipboard(VulkUI *, const VulkUIClipboard *);

/* after vulkui_end(): the shape that the mouse should have */
VulkUIPointer vulkui_pointer(const VulkUI *);

/* After vulkui_end(): the back button was pressed and there was nothing to
 * close. */
bool vulkui_back_is_unused(const VulkUI *);

/* ---- for automated tests ---- */

/* Looks for a text in the last frame. Finds the topmost one, wherever it is, and
 * gives a point to touch. */
bool vulkui_find_text(VulkUI *, const char *, float *x, float *y);

#ifdef __cplusplus
}
#endif

#endif
