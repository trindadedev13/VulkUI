/* SPDX-License-Identifier: GPL-3.0-only */
/* Shared by the files of the library. */
#ifndef VULKUI_INTERNAL_H
#define VULKUI_INTERNAL_H

#include <vulkui/vulkui.h>

#define VULKUI_PI 3.14159265358979f

/* must match shaders/ui.frag and ui.wgsl */
typedef enum VulkUIMode {
        MODE_SHAPE, /* params: border, or 0 to fill it; the exponent of
                       * smooth corners, or 0 */
        MODE_TEXT,
        MODE_SHADES,
        MODE_HUES,
        MODE_MESH, /* u: how much of the pixel is covered */
        MODE_SHADOW, /* params: how far it goes outside, and inside */
        MODE_RIPPLE, /* params: radius, center x and y, grain */
        MODE_IMAGE, /* params: the part of the image, from 0 to 1 */
        MODE_ARC, /* params: half thickness, start, sweep; radii[0]: radius */
        MODE_GLASS /* what it is made of is in VulkUIDraw.lens */
} VulkUIMode;

typedef struct VulkUIVertex {
        float x, y; /* pixels */
        float u, v; /* pixels of the atlas, or offset from the shape center */
        float hw, hh; /* half size */
        float radii[4]; /* clockwise from the top left corner */
        float params[4];
        uint32_t color; /* 0xAABBGGRR */
        uint32_t mode;
} VulkUIVertex;

/* what is outside of these is not drawn */
typedef struct VulkUIClip {
        VulkUIRect rect;
        VulkUIRect round; /* w < 0: no round corners */
        float radii[4];
} VulkUIClip;

/* the glass of a draw; goes to the shader as it is */
typedef struct VulkUILens {
        float first[4], second[4]; /* center and half size; pixels */
        float form[4]; /* radius of each one, how much they melt, bevel */
        float optics[4]; /* refraction, dispersion, blur, saturation */
        float light[4]; /* shine, size and alpha of the shadow, tint */
} VulkUILens;

/* consecutive triangles with the same clip and image */
typedef struct VulkUIDraw {
        uint32_t first, count; /* indices */
        VulkUIClip clip;
        VulkUIImage image;
        bool glass; /* has a lens, and what is behind it instead of an image */
        VulkUILens lens;
        float dim; /* see VulkUIGlass */
        /* What is behind the glass has to be copied before this draw: only this
         * part of it. No width: the last copy is still good. backdrop.c */
        VulkUIRect behind;
} VulkUIDraw;

/* a text that was drawn, for vulkui_find_text() */
typedef struct VulkUIWritten {
        size_t text; /* where it starts in letters */
        size_t vertex, glyphs;
} VulkUIWritten;

/* what gets drawn, in order */
typedef struct VulkUIList {
        VulkUIVertex *vertices;
        size_t vertex_count, vertex_cap;
        uint32_t *indices;
        size_t index_count, index_cap;
        VulkUIDraw *draws;
        size_t draw_count, draw_cap;
        VulkUIWritten *written;
        size_t written_count, written_cap;
        char *letters;
        size_t letter_count, letter_cap;
} VulkUIList;

typedef struct VulkUIAtlas {
        uint8_t *pixels; /* 1 byte per pixel */
        uint32_t width, height;
        uint32_t dirty_top, dirty_bottom; /* lines that the GPU has not got */
} VulkUIAtlas;

typedef struct VulkUIPicture {
        uint8_t *pixels; /* RGBA */
        uint32_t width, height;
        uint32_t revision; /* never the same for two pictures */
        bool flat; /* without smaller versions */
} VulkUIPicture;

typedef struct VulkUITextState VulkUITextState; /* text.c */
typedef struct VulkUIGPU VulkUIGPU; /* gpu.h */

/* something was drawn from here on */
typedef struct VulkUIMark {
        size_t vertex, draw;
} VulkUIMark;

/* what is remembered about a widget from one frame to the next */
typedef struct VulkUIMemory {
        VulkUIID id;
        VulkUIID parent; /* the list it is in */
        float start, size; /* of its area */
        VulkUIMark mark;
        float height; /* of the contents; the width if they go sideways */
        float offset, velocity; /* scrolling */
        float limit; /* the largest offset */
        float fling, fling_time; /* the speed and the age of a fling */
        float fling_from;
        float over, over_speed; /* beyond the end; 1 is the size of the area */
        /* for what does not scroll: whatever it needs */
        float f[8];
        int i[8];
} VulkUIMemory;

/* see spring.c */
typedef struct VulkUIMotion {
        VulkUIID id;
        int part;
        float value, velocity;
        float from, target, age; /* only for the ones with a fixed time */
        bool seen; /* in this frame */
} VulkUIMotion;

/* parts of the widgets of the library; the ones of the program start at 0 */
enum {
        PART_PRESS = -100,
        PART_ON,
        PART_OPEN,
        PART_FADE,
        PART_BOTTOM,
        PART_LABEL,
        PART_HOVER,
        PART_FOCUS,
        PART_DRAG,
        PART_SIZE,
        PART_X,
        PART_Y,
        PART_W,
        PART_H,
        PART_COLOR,
        PART_MORE /* the ones after it are free too */
};

/* see edit.c */
typedef struct VulkUIEdit {
        VulkUIID id; /* 0: nothing is being edited */
        VulkUIID wanted; /* gets the focus when it is drawn */
        VulkUIInput kind;
        char text[VULKUI_TEXT_MAX];
        size_t size; /* of the text of the program */
        size_t cursor; /* bytes before it */
        float scroll; /* pixels */
        double since; /* when the cursor moved for the last time */
        size_t last_cursor;
        bool changed; /* the program does not know it yet */
        bool seen, taken; /* in this frame */
        bool reveal; /* has to be scrolled into sight */
        bool lines; /* Enter starts another line */
        bool own_text; /* text is only what is near the cursor of a widget */
        bool typed; /* there is something for vulkui_typed() */
        VulkUITyped news;
        char *news_text; /* allocated */
        int up; /* lines that the cursor still has to go up; or down */
        uint32_t revision;
} VulkUIEdit;

#define MAX_CLIPS 8
#define MAX_LAYERS 16
#define MAX_PICTURES 256
#define MAX_SAMPLES 8

/* where a layer goes, from the back to the front */
enum {
        LEVEL_SCREEN,
        LEVEL_POPUP = 5,
        LEVEL_SNACKBAR = 10,
        LEVEL_MODAL = 20,
        LEVEL_MENU = 30,
        LEVEL_TOOLTIP = 40
};

/* how a layer comes and goes */
typedef enum VulkUIEntrance {
        ENTER_FROM_BOTTOM, /* sheets */
        ENTER_FROM_LEFT, /* drawers */
        ENTER_DIALOG,
        ENTER_GROWING, /* menus, tooltips and snackbars: from the pivot */
        ENTER_FADING,
        ENTER_AT_ONCE /* without any animation */
} VulkUIEntrance;

/* What goes over the screen: it has a list of its own, that is put together
 * with the others at the end of the frame. The list is kept to draw the layer
 * while it closes, after the program stopped calling it. See layer.c. */
typedef struct VulkUILayer {
        VulkUIID id;
        VulkUIEntrance entrance;
        int level;
        bool modal; /* nothing behind it reacts */
        bool covers; /* what is under the panel does not */
        float scrim; /* alpha of what covers the rest */
        VulkUIRect panel;
        float pivot_x, pivot_y;
        float moved; /* how far a finger moved it: the way out starts there */

        VulkUIList list;
        uint32_t order; /* the later ones go on top */
        bool seen; /* in this frame */
        bool was; /* in the previous one */
        bool closing;

        /* what vulkui_layer_end() has to put back */
        int parent; /* -1: the screen */
        VulkUIClip clips[MAX_CLIPS];
        int clip_count;
        VulkUIID scrolling;
        bool muted;
} VulkUILayer;

/* What a module of widgets, as md3/, wants to know. All of them are optional. */
typedef struct VulkUIModule {
        /* a widget looks pressed from now on */
        void (*pressed)(VulkUI *, VulkUIID, VulkUIRect);
        void (*end)(VulkUI *); /* of a frame */
        void (*free)(VulkUI *);
} VulkUIModule;

/* the ones of this library, that may be used at the same time */
enum { MODULE_MD3, MODULE_GLASS, MODULE_COUNT };

struct VulkUI {
        VulkUIFrame frame;
        VulkUIColor background, shadow;
        VulkUIColor scrim; /* what covers what is behind a dialog */
        float dimmed; /* how much of it, in this frame */
        bool has_background; /* somebody chose it */
        bool solid; /* even if the window is transparent */
        bool calm; /* springs without bounces */
        const VulkUIModule *modules[MODULE_COUNT]; /* NULL until it is used */
        void *module_data[MODULE_COUNT];
        float density;
        double last_time;
        float dt; /* seconds since the previous frame */
        bool animating;
        float wait; /* seconds until the next frame; less than 0: never */
        bool back; /* pressed, and nobody used it yet */
        char error[160];

        /* draw.c */
        VulkUIList screen; /* everything, after vulkui_end() */
        VulkUIList *out; /* the one being filled */
        VulkUIClip clips[MAX_CLIPS];
        int clip_count;

        /* layer.c */
        VulkUILayer *layers[MAX_LAYERS];
        int layer_count, layer; /* the one being drawn, or -1 */
        uint32_t order;
        int blocked_level; /* of the topmost modal layer of the last frame */
        uint32_t blocked_order;
        bool muted;
        bool covered; /* there is a popup where the touch is */

        /* input.c */
        VulkUITouch real; /* what happened */
        VulkUITouch touch; /* what the widgets see */
        VulkUIID held;
        int held_level;
        bool held_is_slider;
        bool panning; /* it is not a tap anymore */
        bool in_list; /* what is held is in one */
        bool waiting; /* it doesn't look pressed yet */
        VulkUIID hovered, hover_next;
        int hover_level;
        VulkUIID wheel[2], wheel_next[2]; /* by axis: who gets the wheel */
        VulkUIID long_pressed;
        VulkUIID pressed; /* what may get a ripple in this frame */
        VulkUIRect pressed_rect;
        VulkUIID under; /* the list that scrolls where the finger went down */
        double press_time;
        int clicks;
        float held_time; /* seconds */
        float press_x, press_y, last_x, last_y;
        struct {
                float x, y;
                double time;
        } samples[MAX_SAMPLES]; /* of the finger */
        int sample_count;

        /* layout.c */
        VulkUIMemory *memory;
        size_t memory_count, memory_cap, memory_hint;
        VulkUIID scrolling; /* the list being drawn */

        VulkUIMotion *motions;
        size_t motion_count, motion_cap, motion_hint;
        bool still; /* no animations */

        int key; /* pressed for this frame, or -1 */
        unsigned key_mods;
        VulkUIPointer pointer;
        VulkUIClipboard clipboard;
        char *copied; /* or pasted */

        VulkUIEdit edit;
        VulkUITextState *text;
        VulkUIAtlas atlas;
        VulkUIPicture pictures[MAX_PICTURES];
        uint32_t picture_revision;
        VulkUIGPU *gpu; /* NULL while detached */
};

float vulkui_clamp(float v, float min, float max);
float vulkui_lerp(float a, float b, float t);
/* makes room for more items; false without memory */
bool vulkui_reserve(void **items, size_t *cap, size_t count, size_t size);
/* the same for one more */
bool vulkui_grow(void **items, size_t *cap, size_t count, size_t size);

/* ---- draw.c ---- */

/* scales and turns around a point, moves and fades */
typedef struct VulkUIChange {
        float x, y; /* the point */
        float sx, sy, angle; /* 0 as a scale is 1 */
        float dx, dy;
        float fade; /* 0: as it is; 1: gone */
} VulkUIChange;

void vulkui_draw_begin(VulkUI *);
void vulkui_list_free(VulkUIList *);
void vulkui_list_clear(VulkUIList *);
/* puts a list at the end of the current one */
void vulkui_list_append(VulkUI *, const VulkUIList *);
/* what is drawn after this can be changed without touching what is before */
VulkUIMark vulkui_mark(VulkUI *);
void vulkui_change(VulkUI *, VulkUIMark, const VulkUIChange *);
void vulkui_draw_glyph(VulkUI *, VulkUIRect, const float uv[4], VulkUIColor);
void vulkui_draw_ripple(VulkUI *, VulkUIRect, const float radii[4], float x,
                        float y, float radius, float grain, VulkUIColor);
void vulkui_draw_border(VulkUI *, VulkUIRect, const float radii[4],
                        float border, VulkUIColor);
void vulkui_draw_corner_shadow(VulkUI *, VulkUIRect, const float radii[4],
                               float elevation);
void vulkui_push_corner_clip(VulkUI *, VulkUIRect, const float radii[4]);
VulkUIRect vulkui_clip(const VulkUI *);
/* Triangles with colors. cover: 1 inside and 0 outside, for smooth edges. */
bool vulkui_mesh(VulkUI *, size_t vertices, size_t indices,
                 VulkUIVertex **first, uint32_t **first_index, uint32_t *base);
void vulkui_mesh_vertex(VulkUIVertex *, float x, float y, float cover,
                        VulkUIColor);
VulkUIColor vulkui_faded(VulkUIColor, float alpha);
/* like vulkui_mix(), also for the transparency */
VulkUIColor vulkui_blend(VulkUIColor, VulkUIColor, float t);

/* ---- backdrop.c ---- */

/* Every smaller version of what is behind has half of the size of the previous
 * one; the copies start and end in a pixel of the last. */
#define BACKDROP_LEVELS 7

/* Chooses where what is behind the glasses has to be copied, after the list of
 * the frame is complete. Returns whether there is any glass. */
bool vulkui_plan_backdrops(VulkUI *);

/* ---- path.c ---- */

/* n points around a center from where all of them can be seen */
void vulkui_fill(VulkUI *, const float *points, size_t n, float cx, float cy,
                 VulkUIColor);
void vulkui_stroke(VulkUI *, const float *points, size_t n, float thickness,
                   bool round_ends, VulkUIColor);

/* ---- image.c ---- */

/* every GPU with Vulkan or WebGPU accepts at least this */
#define MAX_TEXTURE_SIZE 4096
#define MAX_LEVELS 13
/* of a side, in the next smaller version of a picture */
uint32_t vulkui_half(uint32_t size);
/* writes that version */
void vulkui_shrink(const uint8_t *from, uint32_t w, uint32_t h, uint8_t *to);
void vulkui_images_free(VulkUI *);

/* ---- input.c ---- */

void vulkui_input_begin(VulkUI *, const VulkUITouch *);
void vulkui_input_end(VulkUI *);
bool vulkui_is_inside(VulkUIRect, float x, float y);
/* while muted no widget reacts */
void vulkui_input_mute(VulkUI *, bool);
void vulkui_input_scroll(VulkUI *, VulkUIMemory *, VulkUIRect area, VulkUIAxis,
                         float limit);
/* The edges of what scrolls: moves it by d, and what is beyond the ends stretches
 * it. The offset still has to be clamped. */
void vulkui_edge_drag(VulkUI *, VulkUIMemory *, float d, float limit);
/* goes back, in each frame without the finger */
void vulkui_edge_release(VulkUI *, VulkUIMemory *);
/* pixels per second */
void vulkui_finger_speed(const VulkUI *, float *x, float *y);

/* ---- layout.c ---- */

/* NULL without memory. Valid until the next call. */
VulkUIMemory *vulkui_remember(VulkUI *, VulkUIID);
/* stretches what was drawn since the mark; see vulkui_edge_drag() */
void vulkui_edge_stretch(VulkUI *, const VulkUIMemory *, VulkUIAxis);
/* scrolls the current list until the rectangle is inside of it */
void vulkui_reveal(VulkUI *, VulkUIRect);

/* ---- layer.c ---- */

/* The fields that say what it is come from the one given. The others are not
 * used. NULL if there are too many. */
VulkUILayer *vulkui_layer_begin(VulkUI *, const VulkUILayer *);
void vulkui_layer_end(VulkUI *);
/* it was already there in the previous frame */
bool vulkui_layer_is_old(const VulkUI *, VulkUIID);
void vulkui_layers_compose(VulkUI *);
void vulkui_layers_free(VulkUI *);

/* something that covers what is behind it was in this place */
bool vulkui_layers_cover(const VulkUI *, float x, float y);

/* ---- spring.c ---- */

void vulkui_spring_end(VulkUI *);
/* a curve from 0 to 1, by its control points: x1, y1, x2, y2 */
float vulkui_bezier(const float curve[4], float t);
/* moves a value for some time, as a spring that is still at 0 */
void vulkui_spring_step(float *value, float *velocity, float damping,
                        float stiffness, float dt);
float vulkui_tween_from(VulkUI *, VulkUIID, int part, float from, float target,
                        float seconds, VulkUIEasing);
/* puts a value somewhere, as if a finger took it there */
void vulkui_spring_put(VulkUI *, VulkUIID, int part, float value,
                       float velocity);

/* ---- edit.c ---- */

void vulkui_edit_begin(VulkUI *, bool moved); /* moved: the screen changed */
void vulkui_edit_end(VulkUI *);

/* ---- typing.c ---- */

/* vulkui_edit_set() and vulkui_edit_insert() when the text is not ours */
void vulkui_typing_set(VulkUI *, const char *text, size_t cursor);
void vulkui_typing_insert(VulkUI *, const char *text);

/* ---- text.c ---- */

bool vulkui_text_create(VulkUI *, const VulkUIConfig *);
void vulkui_text_destroy(VulkUI *);
void vulkui_text_begin(VulkUI *);
/* forgets the glyphs, because they have another size now */
bool vulkui_text_reset(VulkUI *);
float vulkui_text_width_n(const VulkUI *, VulkUIFont, const char *, size_t n);
float vulkui_width_n(const VulkUI *, VulkUIFont, const char *, size_t n,
                     bool bold);
void vulkui_text_n(VulkUI *, VulkUIFont, float x, float y, VulkUIColor,
                   const char *, size_t n, bool bold);
/* takes one line from *s and returns its length in bytes */
size_t vulkui_next_line(const VulkUI *, VulkUIFont, float width, const char **s,
                        bool bold);
/* the thickness of a border: Compose never leaves a part of a pixel in it */
float vulkui_border(const VulkUI *, float dp);
/* at most this many lines; 0: all of them */
float vulkui_lines(VulkUI *, VulkUIFont, VulkUIRect, VulkUIAlign, VulkUIColor,
                   const char *, bool bold, int max);
float vulkui_lines_height(const VulkUI *, VulkUIFont, float width, const char *,
                          bool bold, int max);
/* centered, turned, and faded */
void vulkui_icon_at(VulkUI *, VulkUIIcon, float x, float y, float size,
                    float angle, VulkUIColor);

/* gpu_frame.c */
/* What is not drawn shows what is behind. It may have been asked for, and not be
 * so: the driver decides. */
bool vulkui_is_transparent(const VulkUI *);

#endif
