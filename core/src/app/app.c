/* SPDX-License-Identifier: GPL-3.0-only */
/* The loop: turns what happens into frames, the same way in every system. */
#include "app_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../internal.h"

#define MAX_FAILURES 3

/* ---- events ---- */

static VulkUIEvent *last_event(VulkUIApp *app)
{
        return app->event_count > app->event_first ?
                       &app->events[app->event_count - 1] :
                       NULL;
}

static bool is_move(const VulkUIEvent *e)
{
        return e && e->kind == EVENT_TOUCH && e->touch.down &&
               !e->touch.pressed && !e->touch.cancelled && !e->touch.right;
}

/* of a mouse, without pressing */
static bool is_hover(const VulkUIEvent *e)
{
        return e && e->kind == EVENT_TOUCH && e->touch.hover &&
               !e->touch.released && !e->touch.right && e->touch.zoom == 0 &&
               e->touch.scroll == 0 && e->touch.scroll_x == 0;
}

/* of a drag, only where the finger is now matters */
bool vulkui_app_replaces(const VulkUIEvent *e, const VulkUIEvent *last)
{
        return (is_move(last) && is_move(e)) || (is_hover(last) && is_hover(e));
}

void vulkui_app_push(VulkUIApp *app, const VulkUIEvent *e)
{
        VulkUIEvent *last = last_event(app);

        if (vulkui_app_replaces(e, last)) {
                *last = *e;
                return;
        }
        if (app->event_first == app->event_count)
                app->event_first = app->event_count = 0;
        if (app->event_count == app->event_cap) {
                size_t cap = app->event_cap ? app->event_cap * 2 : 32;
                VulkUIEvent *more = realloc(app->events, cap * sizeof *more);

                if (!more) {
                        free(e->text);
                        return;
                }
                app->events = more;
                app->event_cap = cap;
        }
        app->events[app->event_count++] = *e;
}

void vulkui_app_event(VulkUIApp *app, VulkUIEventKind kind)
{
        vulkui_app_push(app, &(VulkUIEvent){ .kind = kind });
}

void vulkui_app_touch(VulkUIApp *app, const VulkUITouch *touch)
{
        vulkui_app_push(app,
                        &(VulkUIEvent){ .kind = EVENT_TOUCH, .touch = *touch });
        if (touch->released)
                vulkui_app_event(app, EVENT_NOTHING);
}

void vulkui_app_text(VulkUIApp *app, VulkUIEventKind kind, const char *text)
{
        VulkUIEvent e = { .kind = kind, .text = malloc(strlen(text) + 1) };

        if (!e.text)
                return;
        strcpy(e.text, text);
        vulkui_app_push(app, &e);
}

void vulkui_app_key(VulkUIApp *app, int key, unsigned mods)
{
        vulkui_app_push(app, &(VulkUIEvent){ .kind = EVENT_KEY,
                                             .key = key,
                                             .mods = mods });
}

/* ---- fonts ---- */

void *vulkui_app_read(const char *path, size_t *size)
{
        FILE *f = fopen(path, "rb");
        void *data = NULL;
        long n = 0;

        if (!f)
                return NULL;
        if (fseek(f, 0, SEEK_END) == 0 && (n = ftell(f)) > 0 &&
            fseek(f, 0, SEEK_SET) == 0 && (data = malloc((size_t)n)) != NULL &&
            fread(data, 1, (size_t)n, f) != (size_t)n) {
                free(data);
                data = NULL;
        }
        fclose(f);
        *size = data ? (size_t)n : 0;
        return data;
}

/* Something-Medium.ttf, next to Something-Regular.ttf */
static VulkUIFile read_weight(const char *regular, const char *weight)
{
        static const char suffix[] = "-Regular.ttf";
        size_t n = strlen(regular), end = sizeof suffix - 1;
        char path[MAX_PATH_SIZE + 16];
        VulkUIFile f = { NULL, 0 };

        if (n < end || strcmp(regular + n - end, suffix) != 0)
                return f;
        snprintf(path, sizeof path, "%.*s-%s.ttf", (int)(n - end), regular,
                 weight);
        f.data = vulkui_app_read(path, &f.size);
        return f;
}

static VulkUI *create(VulkUIConfig *c)
{
        char path[MAX_PATH_SIZE] = "";
        VulkUIFile medium = { NULL, 0 }, bold = { NULL, 0 };
        void *font = NULL;
        VulkUI *ui;

        if (!c->font) {
                c->font = font = vulkui_os_font(&c->font_size, path);
                if (!c->font) { /* better than nothing */
                        c->font = c->mono.data;
                        c->font_size = c->mono.size;
                }
                if (!c->font)
                        return NULL;
                if (!c->medium.data)
                        c->medium = medium = read_weight(path, "Medium");
                if (!c->bold.data)
                        c->bold = bold = read_weight(path, "Bold");
        }
        ui = vulkui_create(c); /* copies them */
        free(font);
        free((void *)medium.data);
        free((void *)bold.data);
        return ui;
}

/* ---- clipboard ---- */

static char *paste(void *app)
{
        return vulkui_os_paste(app);
}

static void copy(void *app, const char *text)
{
        vulkui_copy(app, text);
}

/* ---- life cycle ---- */

VulkUI *vulkui_open(VulkUIApp *app, const VulkUIAppConfig *config)
{
        VulkUIConfig c = { 0 };
        bool still = false;

        if (config)
                app->config = *config;
        if (!app->config.title)
                app->config.title = "VulkUI";
        if (!vulkui_os_open(app, &c.density, &still))
                return NULL;

        c.font = app->config.font;
        c.font_size = app->config.font_size;
        c.medium = app->config.medium;
        c.bold = app->config.bold;
        c.icons = app->config.icons;
        c.mono = app->config.mono;
        c.mono_italic = app->config.mono_italic;
        memcpy(c.text_sizes, app->config.text_sizes, sizeof c.text_sizes);
        app->ui = create(&c);
        app->config.font = NULL; /* they were copied */
        app->config.medium.data = app->config.bold.data = NULL;
        app->config.icons.data = app->config.mono.data = NULL;
        app->config.mono_italic.data = NULL;
        if (!app->ui) {
                vulkui_os_log(app, "No usable font");
                return NULL;
        }
        if (app->config.see_through)
                vulkui_show_behind(app->ui, false);
        vulkui_set_animations(app->ui, !still);
        vulkui_connect_clipboard(app->ui, &(VulkUIClipboard){ .get = paste,
                                                              .set = copy,
                                                              .arg = app });
        app->dirty = true;
        return app->ui;
}

bool vulkui_app_is_dark(const VulkUIApp *app)
{
        return !vulkui_is_light(app->ui->background);
}

void vulkui_app_close(VulkUIApp *app)
{
        for (; app->event_first < app->event_count; ++app->event_first)
                free(app->events[app->event_first].text);
        free(app->events);
        app->events = NULL;
        app->event_first = app->event_count = app->event_cap = 0;
        vulkui_destroy(app->ui);
        app->ui = NULL;
}

void vulkui_app_attach(VulkUIApp *app)
{
        VulkUISurface surface = { 0 };

        vulkui_detach(app->ui);
        if (!vulkui_os_surface(app, &surface))
                return;
        while (app->failures < MAX_FAILURES &&
               !vulkui_attach(app->ui, &surface)) {
                vulkui_os_log(app, vulkui_error(app->ui));
                ++app->failures;
        }
        if (!vulkui_is_attached(app->ui))
                app->quit = true;
        app->dirty = true;
}

/* ---- frames ---- */

/* the keyboard only has to know what it did not do itself */
static void update_keyboard(VulkUIApp *app)
{
        VulkUIEditing e = { 0 };
        bool editing = vulkui_editing(app->ui, &e);

        if (e.id == app->edited && e.revision == app->revision)
                return;
        if (editing || app->edited != 0)
                vulkui_os_keyboard(app, editing ? &e : NULL);
        app->edited = e.id;
        app->own_text = e.own_text;
        app->revision = e.revision;
}

static void update_bars(VulkUIApp *app)
{
        bool light = vulkui_is_over_light(app->ui);

        if (app->bars == (light ? BARS_OVER_LIGHT : BARS_OVER_DARK))
                return;
        app->bars = light ? BARS_OVER_LIGHT : BARS_OVER_DARK;
        vulkui_os_bars(app, light);
}

static void present(VulkUIApp *app)
{
        switch (vulkui_present(app->ui)) {
        case VULKUI_OK:
                app->dirty = vulkui_is_animating(app->ui);
                app->wait = vulkui_wait(app->ui);
                app->shown = true;
                app->failures = 0;
                break;
        case VULKUI_RETRY:
                app->dirty = true;
                break;
        case VULKUI_FAILED: /* the GPU may be lost: start again */
                vulkui_os_log(app, vulkui_error(app->ui));
                ++app->failures;
                vulkui_app_attach(app);
                break;
        }
}

static void end_frame(VulkUIApp *app)
{
        app->drawing = false;
        vulkui_end(app->ui);
        if (vulkui_back_is_unused(app->ui))
                vulkui_os_back(app);
        update_keyboard(app);
        update_bars(app);
        if (app->presenting)
                present(app);
        else
                app->dirty = true;
        free(app->current.text);
        app->current.text = NULL;
}

static void begin_frame(VulkUIApp *app, const VulkUIEvent *e, bool presenting)
{
        VulkUIFrame frame = { 0 };
        uint32_t width, height;

        app->current = *e;
        app->presenting = presenting;
        app->drawing = true;
        if (e->kind != EVENT_NOTHING)
                app->left = e->kind == EVENT_LEAVE;

        switch (e->kind) {
        case EVENT_TEXT:
                vulkui_edit_set(app->ui, e->text, e->cursor);
                break;
        case EVENT_INSERT:
                vulkui_edit_insert(app->ui, e->text);
                break;
        case EVENT_KEY:
                vulkui_key(app->ui, e->key, e->mods);
                break;
        case EVENT_KEYBOARD_CLOSED:
                vulkui_focus(app->ui, 0);
                break;
        default:
                break;
        }

        if (vulkui_is_attached(app->ui)) {
                vulkui_surface_size(app->ui, &width, &height);
                frame.width = (float)width;
                frame.height = (float)height;
        } else { /* leaving */
                frame = *vulkui_current_frame(app->ui);
        }
        vulkui_os_frame(app, &frame);
        frame.touch = e->kind == EVENT_TOUCH ? &app->current.touch : NULL;
        /* Esc, if what is being typed does not use it */
        frame.back = e->kind == EVENT_BACK ||
                     (e->kind == EVENT_KEY && e->key == VULKUI_KEY_ESCAPE);
        vulkui_begin(app->ui, &frame);
}

bool vulkui_next_frame(VulkUIApp *app)
{
        static const VulkUIEvent nothing = { .kind = EVENT_NOTHING };

        if (!app->ui)
                return false;
        if (app->drawing)
                end_frame(app);
        for (;;) {
                bool visible = vulkui_os_is_visible(app);
                bool idle = app->event_first == app->event_count &&
                            !(app->dirty && visible) && !app->quit;

                vulkui_os_poll(app, !idle ? 0 : visible ? app->wait : -1);
                visible = vulkui_os_is_visible(app);
                if (app->event_first < app->event_count) {
                        VulkUIEvent e = app->events[app->event_first++];

                        /* before the first frame there is nothing to touch,
                         * nor to save */
                        if (app->shown && (visible || e.kind == EVENT_LEAVE ||
                                           e.kind == EVENT_SETTINGS)) {
                                begin_frame(app, &e, false);
                                return true;
                        }
                        free(e.text);
                } else if (app->quit) {
                        VulkUIEvent leave = { .kind = EVENT_LEAVE };

                        if (!app->shown || app->left)
                                return false;
                        begin_frame(app, &leave, false);
                        return true;
                } else if (app->dirty && visible) {
                        begin_frame(app, &nothing, true);
                        return true;
                }
        }
}

bool vulkui_is_leaving(const VulkUIApp *app)
{
        return app->current.kind == EVENT_LEAVE;
}

const char *vulkui_dropped(const VulkUIApp *app)
{
        return app->current.kind == EVENT_DROP ? app->current.text : NULL;
}

bool vulkui_settings_changed(const VulkUIApp *app)
{
        return app->current.kind == EVENT_SETTINGS;
}
