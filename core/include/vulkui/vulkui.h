/* SPDX-License-Identifier: GPL-3.0-only
 *
 * VulkUI: a small immediate-mode UI library in C, drawn with Vulkan or WebGPU.
 *
 * This is the core: frames, touch, layout, text, drawing, animations and what
 * new widgets are made of. It has no widgets of its own, nor a theme: the ones of
 * Material 3 are another module, md3.h, for who wants them.
 *
 * Immediate mode means that there are no widget objects. For every frame the
 * program describes the whole interface again: it draws each thing, looks at the
 * touch and knows what happened:
 *
 *      vulkui_begin(ui, &frame); // the size, the touch and the time
 *      vulkui_draw_rect(ui, rect, 8, blue);
 *      vulkui_text_center(ui, VULKUI_FONT_BUTTON, rect, white, "Save", false);
 *      if (vulkui_clicked(ui, ID_SAVE, rect))
 *              save();
 *      vulkui_end(ui);
 *      vulkui_present(ui); // on the screen
 *
 * - Everything lives in a VulkUI; there are no global variables. Use each
 *   one from a single thread.
 * - Positions and sizes are in pixels, from the top left corner. vulkui_dp()
 *   converts from density-independent units.
 * - Texts are UTF-8. Characters that are not in the font are drawn as "?".
 *
 * This header needs neither Vulkan nor any system. app.h runs a program on
 * Android, iOS, Windows, Linux, macOS and in a browser; vulkan.h and webgpu.h are for
 * who already has a window.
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

/* The styles of text. The first five are for anything; the others have the sizes
 * of the type scale of Material 3, and then of the one of Apple.
 * vulkui_set_text_style() changes them. */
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

        VULKUI_CODE, /* with VulkUIConfig.mono, if there is one */

        VULKUI_GLASS_LARGE_TITLE,
        VULKUI_GLASS_TITLE,
        VULKUI_GLASS_TITLE_2,
        VULKUI_GLASS_TITLE_3,
        VULKUI_GLASS_BODY, /* the headline is the same, in bold */
        VULKUI_GLASS_CALLOUT,
        VULKUI_GLASS_SUBHEADLINE,
        VULKUI_GLASS_FOOTNOTE,
        VULKUI_GLASS_CAPTION,
        VULKUI_GLASS_CAPTION_2,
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
         * VULKUI_CODE and vulkui_mono_text(), and the slanted one. */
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

/* What is behind everything, from now on: white, if nobody says another. A theme
 * of md3.h also changes it. If a picture covers all of it, let it be the color of
 * the picture: see vulkui_is_over_light(). */
void vulkui_set_background(VulkUI *, VulkUIColor);
/* What a phone draws over the program, as the clock and the battery, has to be dark
 * to be seen: by the background, and what a dialog puts over it. After
 * vulkui_end(); app.h already tells the system. */
bool vulkui_is_over_light(const VulkUI *);

/* If the window can be seen through (VulkUIWindow.transparent, or
 * VulkUIAppConfig.see_through), whether what is not drawn shows what is behind it,
 * or the color of vulkui_set_background(). */
void vulkui_show_behind(VulkUI *, bool);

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
/* The same, sideways. */
VulkUIRow vulkui_scroll_row_begin(VulkUI *, VulkUIID, VulkUIRect area,
                                  float gap);
void vulkui_scroll_row_end(VulkUI *, VulkUIID, const VulkUIRow *);

typedef struct VulkUIPages {
        int i; /* which one to draw */
        VulkUIRect area; /* here */

        /* of the library: */
        VulkUIID id;
        VulkUIRect all;
        int n, *current;
        float offset;
} VulkUIPages;

/* Pages as wide as the area, side by side. A finger goes from one to the next,
 * and changes *current when it is lifted; if the program changes it, the pages
 * move there. Only the ones that are seen have to be drawn. Never leave the loop
 * before its end:
 *
 *      VulkUIPages p = vulkui_pager(ui, ID_PAGES, area, 3, &page);
 *
 *      // only the ones that are seen: one, or two while they move
 *      while (vulkui_next_page(ui, &p))
 *              draw_page(ui, p.i, p.area);
 *
 * Each page may have a list. What a finger moves sideways in a page, such as a
 * slider, does not move the pages. */
VulkUIPages vulkui_pager(VulkUI *, VulkUIID, VulkUIRect area, int n,
                         int *current);
bool vulkui_next_page(VulkUI *, VulkUIPages *);
/* Where it is, from 0 to n - 1: 0.5 is between the first two. For tabs, see
 * M3Tabs. */
float vulkui_pager_position(VulkUI *, VulkUIID);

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
 *      // 24, and little by little 32 after liked changes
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

/* ---- over the rest ---- */

/* Something small over the rest, as the suggestions next to a cursor: only what
 * is under the rectangle stops reacting. It has nothing drawn, not even a
 * background. It is there while it is called; false: it cannot be drawn now. */
bool vulkui_popup_begin(VulkUI *, VulkUIID, VulkUIRect);
void vulkui_popup_end(VulkUI *);

/* ---- typing ---- */

#define VULKUI_TEXT_MAX 1024 /* bytes; the end of longer texts is lost */

/* which keyboard to ask for */
typedef enum VulkUIInput {
        VULKUI_INPUT_TEXT,
        VULKUI_INPUT_CODE, /* no suggestions nor corrections */
        VULKUI_INPUT_SOURCE, /* the same, with lines and small letters */
        VULKUI_INPUT_PLAIN /* as it is typed, in one line: a user name, a password */
} VulkUIInput;

/* How a text that can be typed looks. */
typedef struct VulkUIEditor {
        VulkUIFont font;
        VulkUIInput kind;
        VulkUIColor color, cursor;
        bool password, lines, disabled;
        VulkUIRect touch; /* where a tap starts it; without it, the rectangle */
} VulkUIEditor;

/* A text field without its box, to make one: only the text and the cursor, in
 * the middle of the rectangle, or from its top if it has many lines. A tap on it
 * opens the keyboard of the system. The text is changed in place; size is the one
 * of the buffer, in bytes. True when it changed. */
bool vulkui_editor(VulkUI *, VulkUIID, VulkUIRect, char *text, size_t size,
                   const VulkUIEditor *);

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
/* For a video, or for what is drawn with its own size: it makes no smaller
 * versions, so it costs less. Changes the contents of an image, or makes one if it
 * is 0; returns it, or 0 without memory. */
VulkUIImage vulkui_image_update(VulkUI *, VulkUIImage, const void *rgba,
                                uint32_t width, uint32_t height);
void vulkui_image_destroy(VulkUI *, VulkUIImage);
bool vulkui_image_size(const VulkUI *, VulkUIImage, uint32_t *width,
                       uint32_t *height);
/* fills the rectangle; what does not have the same proportions is cut */
void vulkui_draw_image(VulkUI *, VulkUIImage, VulkUIRect, float radius);
/* multiplied by a color: white with some alpha makes it fade */
void vulkui_draw_image_tinted(VulkUI *, VulkUIImage, VulkUIRect, float radius,
                              VulkUIColor);

/* ---- shapes ---- */

void vulkui_draw_rect(VulkUI *, VulkUIRect, float radius, VulkUIColor);
/* a radius for each corner, from the top left one, clockwise */
void vulkui_draw_corners(VulkUI *, VulkUIRect, const float radii[4],
                         VulkUIColor);
/* With the corners of iOS: the curve begins before, and joins the sides without
 * being noticed. The color goes from top to bottom. */
void vulkui_draw_smooth(VulkUI *, VulkUIRect, const float radii[4],
                        VulkUIColor top, VulkUIColor bottom);
/* With a color for each corner: top left, top right, bottom left and bottom
 * right. */
void vulkui_draw_gradient(VulkUI *, VulkUIRect, float radius,
                          const VulkUIColor colors[4]);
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

/* ---- glass ---- */

/* A piece of glass over what was already drawn, that is seen through it: blurred,
 * and bent near the edges as in a lens. All of it in pixels; 0 is nothing.
 * glass.h has widgets made of it. */
typedef struct VulkUIGlass {
        VulkUIColor tint; /* its alpha is how much of it: 1 covers all */
        float blur; /* how far the colors spread */
        float bevel; /* how far from the edge the glass is curved */
        float refraction; /* how far what is seen at the edge comes from */
        float dispersion; /* the colors separate there; from 0 to 1 */
        float saturation; /* of what is behind; 1, or 0, is how it was */
        float shine; /* the light on the edge; from 0 to 1 */
        /* How much darker it gets if what is behind is light, for a light text
         * to be read on it; from 0 to 1 */
        float dim;
        float shadow; /* how far it goes */
        float shadow_alpha;
        /* A second piece, optional: when it is closer than this to the first
         * one, they melt together, as two drops. */
        VulkUIRect other;
        float other_radius;
        float melt;
} VulkUIGlass;

/* Each piece only sees what is behind it, so what goes on it is drawn after.
 * Copying what is behind has a cost: the pieces that do not cover each other, with
 * nothing new under them, share a copy. */
void vulkui_draw_glass(VulkUI *, VulkUIRect, float radius, const VulkUIGlass *);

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

/* The shape of the mouse, for this frame. */
typedef enum VulkUIPointer {
        VULKUI_POINTER_ARROW,
        VULKUI_POINTER_TEXT,
        VULKUI_POINTER_HAND,
        VULKUI_POINTER_SIDES, /* something can be moved to the sides */
        VULKUI_POINTER_NONE /* as over a video that is playing */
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
        /* of a remote control, or of the headphones */
        VULKUI_KEY_PLAY_PAUSE,
        VULKUI_KEY_REWIND,
        VULKUI_KEY_FAST_FORWARD,
        VULKUI_KEY_NEXT,
        VULKUI_KEY_PREVIOUS,
        VULKUI_KEY_STOP,
        VULKUI_KEY_CHANNEL_UP,
        VULKUI_KEY_CHANNEL_DOWN,
        VULKUI_KEY_MENU,
        VULKUI_KEY_INFO,
        VULKUI_KEY_GUIDE,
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

/* The clipboard of the system. What it returns is valid until the next call, and
 * is never NULL. A browser does not tell what other programs copied: there, it
 * is typed when the user pastes it. */
const char *vulkui_clipboard(VulkUI *);
void vulkui_set_clipboard(VulkUI *, const char *text);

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
        bool lines; /* the Enter key starts another one, and does not close it */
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
 * something, unless Ctrl or Alt are held or nothing is being typed: those are
 * vulkui_edit_insert(). */
void vulkui_key(VulkUI *, int key, unsigned mods);

/* Without this, vulkui_clipboard() only has what this program copied. get returns
 * a text to be freed with free(), or NULL; without a get, it has the last one of
 * vulkui_set_clipboard(). */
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
