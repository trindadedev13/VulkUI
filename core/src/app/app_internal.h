/* SPDX-License-Identifier: GPL-3.0-only */
/* Shared by app.c and the part of each system: android/, desktop/ or web/. */
#ifndef VULKUI_APP_INTERNAL_H
#define VULKUI_APP_INTERNAL_H

#include <vulkui/app.h>
#ifdef __EMSCRIPTEN__
#include <vulkui/webgpu.h>
#else
#include <vulkui/vulkan.h>
#endif

#define MAX_PATH_SIZE 1024

typedef enum VulkUIEventKind {
        EVENT_NOTHING, /* a frame without news: see vulkui_begin() */
        EVENT_TOUCH,
        EVENT_BACK,
        EVENT_TEXT, /* the whole text of the field and the cursor */
        EVENT_INSERT, /* typed at the cursor */
        EVENT_KEY,
        EVENT_KEYBOARD_CLOSED,
        EVENT_DROP, /* text: the path */
        EVENT_SETTINGS,
        EVENT_LEAVE
} VulkUIEventKind;

typedef struct VulkUIEvent {
        VulkUIEventKind kind;
        VulkUITouch touch;
        char *text; /* allocated */
        size_t cursor;
        int key; /* VulkUIKey */
        unsigned mods; /* VulkUIMods */
} VulkUIEvent;

/* The system has one of these, with what it needs after it. */
struct VulkUIApp {
        VulkUI *ui;
        VulkUIAppConfig config;

        /* a queue: one frame for each */
        VulkUIEvent *events;
        size_t event_first, event_count, event_cap;
        VulkUIEvent current;

        bool dirty; /* what is on the screen is old */
        bool quit;
        bool drawing; /* between vulkui_begin() and vulkui_end() */
        bool presenting; /* the current frame goes to the screen */
        bool shown; /* at least one did */
        float wait; /* seconds for the next frame: see vulkui_wait() */
        bool left; /* EVENT_LEAVE was the last thing that happened */
        int failures;
        VulkUIID edited;
        bool own_text; /* what is edited was made with vulkui_typing() */
        uint32_t revision;
        enum { BARS_UNKNOWN, BARS_OVER_DARK, BARS_OVER_LIGHT } bars;
};

/* ---- app.c, for the system ---- */

/* the last event does not matter after this one */
bool vulkui_app_replaces(const VulkUIEvent *, const VulkUIEvent *last);
/* takes the ownership of the text */
void vulkui_app_push(VulkUIApp *, const VulkUIEvent *);
void vulkui_app_touch(VulkUIApp *, const VulkUITouch *);
void vulkui_app_event(VulkUIApp *, VulkUIEventKind);
/* copies the text */
void vulkui_app_text(VulkUIApp *, VulkUIEventKind, const char *text);
void vulkui_app_key(VulkUIApp *, int key, unsigned mods);
/* closes the current surface, if any, and opens another one */
void vulkui_app_attach(VulkUIApp *);
/* what the program has behind everything is dark, for what the system puts there */
bool vulkui_app_is_dark(const VulkUIApp *);
/* after vulkui_main() */
void vulkui_app_close(VulkUIApp *);
/* a whole file, to be freed, or NULL */
void *vulkui_app_read(const char *path, size_t *size);

/* ---- each system has these ---- */

/* density, if it asked for less movement, and the window if it makes one */
bool vulkui_os_open(VulkUIApp *, float *density, bool *still);
/* A TrueType font, to be freed, or NULL. Writes where it is. */
void *vulkui_os_font(size_t *size, char path[MAX_PATH_SIZE]);
/* Pushes what happened. Waits until something does, or these seconds; less than
 * 0: for as long as it takes. */
void vulkui_os_poll(VulkUIApp *, float wait);
/* there is somewhere to draw */
bool vulkui_os_is_visible(VulkUIApp *);
bool vulkui_os_surface(VulkUIApp *, VulkUISurface *);
/* everything but the size and the touch */
void vulkui_os_frame(VulkUIApp *, VulkUIFrame *);
/* what the keyboard has to show; NULL to close it */
void vulkui_os_keyboard(VulkUIApp *, const VulkUIEditing *);
/* what other programs copied, to be freed, or NULL; see vulkui_copy() */
char *vulkui_os_paste(VulkUIApp *);
/* The background of the program is light, or not: the clock and the icons that the
 * system draws over it have to be seen. Only when it changes. */
void vulkui_os_bars(VulkUIApp *, bool over_light);
/* the program did not use the back button */
void vulkui_os_back(VulkUIApp *);
void vulkui_os_log(VulkUIApp *, const char *);

#endif
