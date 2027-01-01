/* SPDX-License-Identifier: GPL-3.0-only */
/* A browser, through Emscripten. The page has a single thread that nobody may
 * block, and vulkui_next_frame() waits: so each window has a stack of its own, a
 * fiber, that is left when it waits and continues when there is a reason. What
 * the page does for them is in web.js. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <emscripten/emscripten.h>
#include <emscripten/fiber.h>

#include "../app_internal.h"

#define STACK_SIZE (512 << 10)
#define WAIT_STACK_SIZE (64 << 10) /* what a fiber saves when it is left */
#define MAX_LOST 3 /* devices */

typedef struct VulkUIWeb VulkUIWeb;
struct VulkUIWeb {
        VulkUIApp app; /* has to be the first */
        VulkUIWeb *next;
        VulkUIID id;
        VulkUIWindow config; /* without .run: it is the one of vulkui_main() */
        char selector[32]; /* of its canvas; empty before it has one */
        WGPUSurface surface;

        emscripten_fiber_t fiber;
        void *stack, *wait_stack;
        bool started, finished;

        /* why it waits */
        bool want_frame; /* the next one of the screen */
        double deadline; /* seconds, or less than 0 */
        /* news */
        bool woken, closing, resized, lost;

        uint32_t width, height; /* pixels */
        float density, used_density;
        float covered; /* pixels, by the keyboard */
        bool visible;
};

/* ---- in web.js ---- */

/* finds or makes the canvas, and writes its selector */
extern void vulkui_js_open(VulkUIWeb *, VulkUIID, bool is_main,
                           const char *title, float x, float y, float width,
                           float height, bool transparent, bool frameless,
                           bool on_top, char *selector, int size);
extern void vulkui_js_close(VulkUIWeb *);
extern void vulkui_js_move(VulkUIWeb *, float x, float y);
extern void vulkui_js_resize(VulkUIWeb *, float width, float height);
extern void vulkui_js_handle(VulkUIWeb *, float x, float y, float w, float h);
/* false if the browser can not, or the user does not want it */
extern bool vulkui_js_blur(VulkUIWeb *, float radius, float corner);
extern void vulkui_js_focus(VulkUIWeb *);
/* NULL closes it */
extern void vulkui_js_keyboard(VulkUIWeb *, const char *text, int cursor,
                               bool is_code, bool own_text);
extern void vulkui_js_title(VulkUIWeb *, const char *);
extern void vulkui_js_copy(const char *text);
extern bool vulkui_js_is_dark(void);
extern bool vulkui_js_is_still(void);
/* calls vulkui_web_run(): in the next frame of the screen, or after some
 * seconds; less than 0 is never */
extern void vulkui_js_schedule(bool frame, double seconds);
extern void vulkui_js_fail(const char *why);

/* ---- */

/* the page is the same for all the windows */
static VulkUIWeb *windows;
static emscripten_fiber_t page; /* where they come back to */
static bool running;
static WGPUInstance instance;
static WGPUAdapter adapter;
static WGPUDevice device;
static int lost;
static char *copied; /* allocated, or NULL */

static double now(void)
{
        return emscripten_get_now() / 1000;
}

void vulkui_os_log(VulkUIApp *app, const char *text)
{
        fprintf(stderr, "%s: %s\n",
                app->config.title ? app->config.title : "VulkUI", text);
}

void *vulkui_native_handle(VulkUIApp *app)
{
        return ((VulkUIWeb *)app)->selector;
}

/* ---- the fibers ---- */

static void leave(VulkUIWeb *w)
{
        emscripten_fiber_swap(&w->fiber, &page);
}

static void run(void *arg)
{
        VulkUIWeb *w = arg;

        if (w->config.run)
                w->config.run(&w->app, w->config.data);
        else
                vulkui_main(&w->app);
        vulkui_app_close(&w->app);
        w->finished = true;
        leave(w); /* and never comes back */
}

static VulkUIWeb *find(VulkUIID id, bool is_main)
{
        VulkUIWeb *w = windows;

        while (w && (w->id != id || !w->config.run != is_main || w->closing ||
                     w->finished))
                w = w->next;
        return w;
}

static void free_window(VulkUIWeb *w)
{
        VulkUIWeb **p;

        for (p = &windows; *p && *p != w; p = &(*p)->next)
                ;
        if (*p)
                *p = w->next;
        if (w->surface)
                wgpuSurfaceRelease(w->surface);
        if (w->selector[0])
                vulkui_js_close(w);
        free(w->stack);
        free(w->wait_stack);
        free(w);
}

/* it starts the next time that the page runs them */
static bool start(VulkUIID id, const VulkUIWindow *config)
{
        VulkUIWeb *w = calloc(1, sizeof *w);

        if (!w)
                return false;
        w->id = id;
        w->config = *config;
        w->stack = aligned_alloc(16, STACK_SIZE);
        w->wait_stack = aligned_alloc(16, WAIT_STACK_SIZE);
        if (!w->stack || !w->wait_stack) {
                free_window(w);
                return false;
        }
        emscripten_fiber_init(&w->fiber, run, w, w->stack, STACK_SIZE,
                              w->wait_stack, WAIT_STACK_SIZE);
        w->next = windows;
        windows = w;
        vulkui_js_schedule(false, 0);
        return true;
}

static bool has_events(const VulkUIWeb *w)
{
        return w->app.event_first < w->app.event_count;
}

static bool has_reason(const VulkUIWeb *w, bool frame)
{
        if (!w->started || has_events(w) || w->closing || w->resized || w->lost)
                return true;
        if (w->want_frame)
                return frame;
        return w->woken || (w->deadline >= 0 && now() >= w->deadline);
}

/* Continues the windows that have a reason. The page calls it after each event,
 * so that what a touch starts is still part of it: some browsers only open the
 * keyboard then. */
EMSCRIPTEN_KEEPALIVE void vulkui_web_run(bool frame)
{
        VulkUIWeb *w, *next;
        double deadline = -1;
        bool want_frame = false, again = true;
        int i;

        if (running) /* something that a window did called an event */
                return;
        running = true;
        /* one may wake another up; not forever, or nothing would be shown */
        for (i = 0; i < 8 && again; ++i) {
                again = false;
                for (w = windows; w; w = next) {
                        next = w->next;
                        if (!has_reason(w, frame && i == 0))
                                continue;
                        again = w->started = true;

                        emscripten_fiber_swap(&page, &w->fiber);

                        next = w->next;
                        if (w->finished) {
                                free_window(w);
                                vulkui_wake_all(NULL); /* they may show it */
                        }
                }
        }
        running = false;
        for (w = windows; w; w = w->next) {
                if (w->want_frame || has_reason(w, true))
                        want_frame = true;
                if (w->deadline >= 0 && (deadline < 0 || w->deadline < deadline))
                        deadline = w->deadline;
        }
        if (deadline >= 0)
                deadline = deadline > now() ? deadline - now() : 0;
        vulkui_js_schedule(want_frame, deadline);
}

static void wake(VulkUIWeb *w)
{
        w->woken = true;
        if (!running)
                vulkui_js_schedule(false, 0);
}

/* ---- what the page tells ---- */

enum {
        DOWN = 1,
        PRESSED = 2,
        RELEASED = 4,
        CANCELLED = 8,
        HOVER = 16,
        RIGHT = 32,
        MOUSE = 64
};

EMSCRIPTEN_KEEPALIVE void vulkui_web_touch(VulkUIWeb *w, float x, float y,
                                           int what, unsigned mods,
                                           float scroll_x, float scroll)
{
        vulkui_app_touch(&w->app,
                         &(VulkUITouch){ .x = x,
                                         .y = y,
                                         .down = what & DOWN,
                                         .pressed = what & PRESSED,
                                         .released = what & RELEASED,
                                         .cancelled = what & CANCELLED,
                                         .hover = what & HOVER,
                                         .right = what & RIGHT,
                                         .mouse = what & MOUSE,
                                         .mods = mods,
                                         .scroll_x = scroll_x,
                                         .scroll = scroll });
}

/* takes the ownership of the text */
EMSCRIPTEN_KEEPALIVE void vulkui_web_text(VulkUIWeb *w, char *text, int cursor)
{
        vulkui_app_push(&w->app, &(VulkUIEvent){ .kind = EVENT_TEXT,
                                                 .text = text,
                                                 .cursor = (size_t)cursor });
}

/* key: a character, or 256 and the place in KEYS of web.js */
EMSCRIPTEN_KEEPALIVE void vulkui_web_key(VulkUIWeb *w, int key, unsigned mods)
{
        static const VulkUIKey keys[] = {
                VULKUI_KEY_ENTER,     VULKUI_KEY_UP,     VULKUI_KEY_DOWN,
                VULKUI_KEY_LEFT,      VULKUI_KEY_RIGHT,  VULKUI_KEY_HOME,
                VULKUI_KEY_END,       VULKUI_KEY_DELETE, VULKUI_KEY_TAB,
                VULKUI_KEY_BACKSPACE, VULKUI_KEY_ESCAPE, VULKUI_KEY_PAGE_UP,
                VULKUI_KEY_PAGE_DOWN
        };

        vulkui_app_key(&w->app, key < 256 ? key : (int)keys[key - 256], mods);
}

EMSCRIPTEN_KEEPALIVE void vulkui_web_event(VulkUIWeb *w, int what)
{
        static const VulkUIEventKind kinds[] = { EVENT_BACK,
                                                 EVENT_KEYBOARD_CLOSED,
                                                 EVENT_SETTINGS, EVENT_LEAVE };

        vulkui_app_event(&w->app, kinds[what]);
}

EMSCRIPTEN_KEEPALIVE void vulkui_web_size(VulkUIWeb *w, uint32_t width,
                                          uint32_t height, float density,
                                          float covered)
{
        if (width != w->width || height != w->height || density != w->density)
                w->resized = true;
        if (covered != w->covered)
                w->woken = true;
        w->width = width;
        w->height = height;
        w->density = density;
        w->covered = covered;
}

EMSCRIPTEN_KEEPALIVE void vulkui_web_visible(VulkUIWeb *w, bool visible)
{
        w->visible = visible;
        w->woken = true;
}

/* the button of the title */
EMSCRIPTEN_KEEPALIVE void vulkui_web_close(VulkUIWeb *w)
{
        w->closing = true;
}

/* ---- for app.c ---- */

bool vulkui_os_open(VulkUIApp *app, float *density, bool *still)
{
        VulkUIWeb *w = (VulkUIWeb *)app;
        const VulkUIAppConfig *c = &app->config;
        const VulkUIWindow *win = &w->config;

        vulkui_js_open(w, w->id, !win->run, c->title, win->x, win->y,
                       win->width > 0 ? win->width : (float)c->width,
                       win->height > 0 ? win->height : (float)c->height,
                       win->transparent, win->frameless, win->on_top,
                       w->selector, sizeof w->selector);
        *density = w->used_density = w->density;
        *still = vulkui_js_is_still();
        w->resized = false;
        return true;
}

/* CMakeLists.txt puts it there */
void *vulkui_os_font(size_t *size, char path[MAX_PATH_SIZE])
{
        strcpy(path, "/vulkui/Roboto-Regular.ttf");
        return vulkui_app_read(path, size);
}

bool vulkui_os_surface(VulkUIApp *app, VulkUISurface *surface)
{
        VulkUIWeb *w = (VulkUIWeb *)app;
        WGPUEmscriptenSurfaceSourceCanvasHTMLSelector canvas = {
                .chain = { .sType =
                                   WGPUSType_EmscriptenSurfaceSourceCanvasHTMLSelector },
                .selector = { w->selector, WGPU_STRLEN }
        };
        WGPUSurfaceCapabilities can = { 0 };

        if (!device || w->width == 0 || w->height == 0)
                return false;
        if (!w->surface)
                w->surface = wgpuInstanceCreateSurface(
                        instance, &(WGPUSurfaceDescriptor){
                                          .nextInChain = &canvas.chain });
        if (!w->surface)
                return false;
        wgpuSurfaceGetCapabilities(w->surface, adapter, &can);
        surface->device = device;
        surface->surface = w->surface;
        /* the first one is the one that the browser prefers */
        surface->format = can.formatCount > 0 ? can.formats[0] :
                                                WGPUTextureFormat_BGRA8Unorm;
        surface->width = w->width;
        surface->height = w->height;
        surface->transparent = w->config.transparent;
        wgpuSurfaceCapabilitiesFreeMembers(can);
        return true;
}

bool vulkui_os_is_visible(VulkUIApp *app)
{
        return ((VulkUIWeb *)app)->visible && vulkui_is_attached(app->ui);
}

void vulkui_os_poll(VulkUIApp *app, float wait)
{
        VulkUIWeb *w = (VulkUIWeb *)app;

        if (!vulkui_is_attached(app->ui) && !app->quit) {
                vulkui_app_attach(app);
                if (vulkui_is_attached(app->ui) || app->quit)
                        return; /* it was asked before there was a surface */
        }
        if (!has_events(w) && !app->quit) {
                w->want_frame = wait == 0;
                w->deadline = wait > 0 ? now() + wait : -1;
                if (!has_reason(w, false))
                        leave(w);
                w->want_frame = false;
                w->deadline = -1;
                if (wait != 0 || w->woken)
                        app->dirty = true;
                w->woken = false;
        }
        if (w->closing)
                app->quit = true;
        if (w->lost || (w->resized && w->density != w->used_density)) {
                vulkui_detach(app->ui); /* attached again the next time */
                vulkui_set_density(app->ui, w->density);
                w->used_density = w->density;
                app->dirty = true;
        } else if (w->resized) {
                if (w->width > 0 && w->height > 0)
                        vulkui_surface_changed(app->ui, w->width, w->height);
                app->dirty = true;
        }
        w->resized = w->lost = false;
}

void vulkui_os_frame(VulkUIApp *app, VulkUIFrame *f)
{
        f->time = now();
        f->dark = vulkui_js_is_dark();
        f->inset_keyboard = ((VulkUIWeb *)app)->covered;
}

void vulkui_os_keyboard(VulkUIApp *app, const VulkUIEditing *e)
{
        vulkui_js_keyboard((VulkUIWeb *)app, e ? e->text : NULL,
                           e ? (int)e->cursor : 0,
                           e && e->kind != VULKUI_INPUT_TEXT,
                           e && e->own_text);
}

/* the page can not read the others: they are typed in the field of web.js */
char *vulkui_os_paste(VulkUIApp *app)
{
        (void)app;
        return copied ? strdup(copied) : NULL;
}

/* there is nothing of the system over the window */
void vulkui_os_bars(VulkUIApp *app, bool over_light)
{
        (void)app;
        (void)over_light;
}

/* it is the one of the page */
void vulkui_os_back(VulkUIApp *app)
{
        (void)app;
}

/* ---- for the program ---- */

void vulkui_quit(VulkUIApp *app)
{
        ((VulkUIWeb *)app)->closing = true;
        app->quit = true;
        wake((VulkUIWeb *)app);
}

void vulkui_copy(VulkUIApp *app, const char *text)
{
        (void)app;
        free(copied);
        copied = strdup(text);
        vulkui_js_copy(text);
}

void vulkui_set_title(VulkUIApp *app, const char *title)
{
        vulkui_js_title((VulkUIWeb *)app, title);
}

void vulkui_set_fullscreen(VulkUIApp *app, bool on)
{
        (void)app;
        (void)on;
}

bool vulkui_is_fullscreen(VulkUIApp *app)
{
        (void)app;
        return false;
}

const char *const *vulkui_arguments(VulkUIApp *app, int *count)
{
        (void)app;
        *count = 0;
        return NULL;
}

void vulkui_wake(VulkUIApp *app)
{
        wake((VulkUIWeb *)app);
}

EMSCRIPTEN_KEEPALIVE void vulkui_wake_all(VulkUIApp *app)
{
        VulkUIWeb *w;

        (void)app;
        for (w = windows; w; w = w->next)
                wake(w);
}

bool vulkui_window_allowed(VulkUIApp *app)
{
        (void)app;
        return true;
}

void vulkui_window_ask(VulkUIApp *app)
{
        (void)app;
}

bool vulkui_window_open(VulkUIApp *app, VulkUIID id, const VulkUIWindow *config)
{
        (void)app;
        if (!config || !config->run)
                return false;
        return find(id, false) || start(id, config);
}

bool vulkui_window_is_open(VulkUIApp *app, VulkUIID id)
{
        (void)app;
        return find(id, false) != NULL;
}

void vulkui_window_close(VulkUIApp *app, VulkUIID id)
{
        VulkUIWeb *w = find(id, false);

        (void)app;
        if (w) {
                w->closing = true;
                wake(w);
        }
}

void vulkui_window_handle(VulkUIApp *app, VulkUIRect r)
{
        vulkui_js_handle((VulkUIWeb *)app, r.x, r.y, r.w, r.h);
}

bool vulkui_window_blur(VulkUIApp *app, float radius, float corner)
{
        VulkUIWeb *w = (VulkUIWeb *)app;

        /* the title comes with a background */
        if (!w->config.run || !w->config.blur || !w->config.transparent ||
            !w->config.frameless)
                return false;
        return vulkui_js_blur(w, radius, corner);
}

void vulkui_window_move(VulkUIApp *app, float x, float y)
{
        vulkui_js_move((VulkUIWeb *)app, x, y);
}

void vulkui_window_resize(VulkUIApp *app, float width, float height)
{
        vulkui_js_resize((VulkUIWeb *)app, width, height);
}

void vulkui_show_main(VulkUIApp *app)
{
        VulkUIWeb *w = find(0, true);

        (void)app;
        if (w)
                vulkui_js_focus(w);
        else /* it was closed */
                start(0, &(VulkUIWindow){ .run = NULL });
}

/* ---- the GPU, that the page gives later ---- */

static void get_device(void);

static void on_lost(const WGPUDevice *which, WGPUDeviceLostReason reason,
                    WGPUStringView why, void *a, void *b)
{
        VulkUIWeb *w;

        (void)which;
        (void)a;
        (void)b;
        if (reason == WGPUDeviceLostReason_Destroyed || !device)
                return;
        fprintf(stderr, "VulkUI: the GPU was lost: %.*s\n", (int)why.length,
                why.data);
        wgpuDeviceRelease(device);
        device = NULL;
        for (w = windows; w; w = w->next)
                w->lost = true;
        if (++lost <= MAX_LOST)
                get_device();
        vulkui_js_schedule(false, 0);
}

static void on_error(const WGPUDevice *which, WGPUErrorType type,
                     WGPUStringView why, void *a, void *b)
{
        (void)which;
        (void)type;
        (void)a;
        (void)b;
        fprintf(stderr, "VulkUI: WebGPU: %.*s\n", (int)why.length, why.data);
}

static void on_device(WGPURequestDeviceStatus status, WGPUDevice got,
                      WGPUStringView why, void *a, void *b)
{
        (void)why;
        (void)a;
        (void)b;
        if (status != WGPURequestDeviceStatus_Success) {
                vulkui_js_fail("The GPU could not be used");
                return;
        }
        device = got;
        if (!windows && lost == 0)
                start(0, &(VulkUIWindow){ .run = NULL });
        vulkui_wake_all(NULL);
        vulkui_js_schedule(false, 0);
}

static void on_adapter(WGPURequestAdapterStatus status, WGPUAdapter got,
                       WGPUStringView why, void *a, void *b)
{
        WGPUDeviceDescriptor wanted = {
                .deviceLostCallbackInfo = { .mode =
                                                    WGPUCallbackMode_AllowSpontaneous,
                                            .callback = on_lost },
                .uncapturedErrorCallbackInfo = { .callback = on_error }
        };

        (void)why;
        (void)a;
        (void)b;
        if (status != WGPURequestAdapterStatus_Success) {
                vulkui_js_fail("This browser has no WebGPU");
                return;
        }
        if (adapter)
                wgpuAdapterRelease(adapter);
        adapter = got;
        wgpuAdapterRequestDevice(
                adapter, &wanted,
                (WGPURequestDeviceCallbackInfo){
                        .mode = WGPUCallbackMode_AllowSpontaneous,
                        .callback = on_device });
}

static void get_device(void)
{
        wgpuInstanceRequestAdapter(
                instance, NULL,
                (WGPURequestAdapterCallbackInfo){
                        .mode = WGPUCallbackMode_AllowSpontaneous,
                        .callback = on_adapter });
}

int main(void)
{
        static char wait_stack[WAIT_STACK_SIZE];

        emscripten_fiber_init_from_current_context(&page, wait_stack,
                                                   sizeof wait_stack);
        instance = wgpuCreateInstance(NULL);
        get_device();
        emscripten_exit_with_live_runtime();
}
