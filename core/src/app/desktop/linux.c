/* SPDX-License-Identifier: GPL-3.0-only */
/* What GLFW does not do in Linux: windows of Vulkan that are transparent in X11,
 * and the blur, that only KWin (KDE) does, in X11 and in Wayland.
 *
 * GLFW already loaded the libraries of the one that is in use, so nothing is
 * linked, and it may have been built without one of the two. */
#include <dlfcn.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "desktop.h"

#ifdef __has_include
#if __has_include(<X11/Xlib.h>) && __has_include(<X11/Xutil.h>)
#define HAS_X11
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#endif
#endif

#define WEAK __attribute__((weak))

/* ---- where the blur is ---- */

typedef struct Piece {
        int x, y, width, height;
} Piece;

/* The window with its corners cut, in lines: the ones of the corners, and what is
 * between them. Allocated. */
static Piece *cut_corners(const VulkUIBlur *b, int *count)
{
        int most = b->width < b->height ? b->width / 2 : b->height / 2;
        int corner = (int)lroundf(b->corner), i, n = 0;
        Piece *pieces;

        corner = corner < 0 ? 0 : corner > most ? most : corner;
        pieces = malloc((size_t)(2 * corner + 1) * sizeof *pieces);
        if (!pieces)
                return NULL;
        for (i = 0; i < corner; ++i) {
                float r = (float)corner, y = r - (float)i - 0.5f;
                int x = (int)lroundf(r - sqrtf(r * r - y * y));

                pieces[n++] = (Piece){ x, i, b->width - 2 * x, 1 };
                pieces[n++] = (Piece){ x, b->height - 1 - i, b->width - 2 * x,
                                       1 };
        }
        pieces[n++] = (Piece){ 0, corner, b->width, b->height - 2 * corner };
        *count = n;
        return pieces;
}

/* ---- X11 ---- */

#ifdef HAS_X11
extern Display *glfwGetX11Display(void) WEAK;
extern Window glfwGetX11Window(GLFWwindow *) WEAK;

#define X11_FUNCTIONS(X)       \
        X(XChangeProperty)     \
        X(XDefaultScreen)      \
        X(XDefaultRootWindow)  \
        X(XDeleteProperty)     \
        X(XFlush)              \
        X(XFree)               \
        X(XInternAtom)         \
        X(XListProperties)     \
        X(XMatchVisualInfo)    \
        X(XScreenOfDisplay)

static struct {
#define X(name) __typeof__(name) *name;
        X11_FUNCTIONS(X)
#undef X
        Atom blur;
} x11;

/* NULL if it is not what is in use */
static Display *open_x11(void)
{
        static bool tried, ok;
        Display *display = glfwGetX11Display && glfwGetX11Window ?
                                   glfwGetX11Display() :
                                   NULL;
        void *library;

        if (!display || tried)
                return ok ? display : NULL;
        tried = true;
        library = dlopen("libX11.so.6", RTLD_LAZY);
        if (!library)
                return NULL;
        ok = true;
#define X(name)                                         \
        *(void **)&x11.name = dlsym(library, #name);    \
        ok &= x11.name != NULL;
        X11_FUNCTIONS(X)
#undef X
        if (!ok)
                return NULL;
        x11.blur = x11.XInternAtom(display, "_KDE_NET_WM_BLUR_BEHIND_REGION",
                                   False);
        return display;
}

/* KWin says it in the root */
static bool x11_can_blur(Display *display)
{
        int n = 0, i;
        bool found = false;
        Atom *all = x11.XListProperties(
                display, x11.XDefaultRootWindow(display), &n);

        for (i = 0; all && i < n; ++i)
                found |= all[i] == x11.blur;
        if (all)
                x11.XFree(all);
        return found;
}

static bool x11_blur(Display *display, GLFWwindow *w, const VulkUIBlur *b)
{
        Window window = glfwGetX11Window(w);
        unsigned long *numbers; /* what Xlib wants for 32 bits */
        Piece *pieces;
        int count = 0, i;

        if (b->radius <= 0) {
                x11.XDeleteProperty(display, window, x11.blur);
                x11.XFlush(display);
                return false;
        }
        pieces = cut_corners(b, &count);
        numbers = pieces ? malloc((size_t)count * 4 * sizeof *numbers) : NULL;
        for (i = 0; numbers && i < count; ++i) {
                numbers[4 * i] = (unsigned long)pieces[i].x;
                numbers[4 * i + 1] = (unsigned long)pieces[i].y;
                numbers[4 * i + 2] = (unsigned long)pieces[i].width;
                numbers[4 * i + 3] = (unsigned long)pieces[i].height;
        }
        if (numbers) {
                x11.XChangeProperty(display, window, x11.blur,
                                    x11.XInternAtom(display, "CARDINAL", False),
                                    32, PropModeReplace,
                                    (unsigned char *)numbers, 4 * count);
                x11.XFlush(display);
        }
        free(numbers);
        free(pieces);
        return numbers != NULL;
}
#endif

/* For a window of Vulkan GLFW takes the visual of the screen, that has no alpha:
 * so, while it opens a transparent one, that is another one. */
GLFWwindow *vulkui_linux_create_window(int width, int height, const char *title,
                                       bool transparent)
{
        GLFWwindow *w;
#ifdef HAS_X11
        Display *display = transparent ? open_x11() : NULL;
        XVisualInfo info;

        if (display &&
            x11.XMatchVisualInfo(display, x11.XDefaultScreen(display), 32,
                                 TrueColor, &info)) {
                Screen *s = x11.XScreenOfDisplay(display,
                                                 x11.XDefaultScreen(display));
                Visual *visual = s->root_visual;
                int depth = s->root_depth;

                s->root_visual = info.visual;
                s->root_depth = info.depth;
                w = glfwCreateWindow(width, height, title, NULL, NULL);
                s->root_visual = visual;
                s->root_depth = depth;
                if (w)
                        return w;
        }
#else
        (void)transparent;
#endif
        w = glfwCreateWindow(width, height, title, NULL, NULL);
        return w;
}

/* ---- Wayland ---- */

/* What is needed of wayland-client.h and of the protocol of KDE, blur.xml, that
 * are not in every system. */
struct wl_message {
        const char *name, *signature;
        const struct wl_interface **types;
};

struct wl_interface {
        const char *name;
        int version, method_count;
        const struct wl_message *methods;
        int event_count;
        const struct wl_message *events;
};

typedef struct wl_proxy Proxy;

typedef struct RegistryListener {
        void (*global)(void *, Proxy *, uint32_t name, const char *interface,
                       uint32_t version);
        void (*global_remove)(void *, Proxy *, uint32_t name);
} RegistryListener;

/* requests, by their order in each interface */
enum { DISPLAY_GET_REGISTRY = 1 };
enum { REGISTRY_BIND };
enum { COMPOSITOR_CREATE_REGION = 1 };
enum { REGION_DESTROY, REGION_ADD };
enum { MANAGER_CREATE, MANAGER_UNSET };
enum { BLUR_COMMIT, BLUR_SET_REGION, BLUR_RELEASE };

extern void *glfwGetWaylandDisplay(void) WEAK;
extern Proxy *glfwGetWaylandWindow(GLFWwindow *) WEAK;

static struct {
        Proxy *(*marshal_constructor)(Proxy *, uint32_t,
                                      const struct wl_interface *, ...);
        Proxy *(*marshal_constructor_versioned)(Proxy *, uint32_t,
                                                const struct wl_interface *,
                                                uint32_t, ...);
        void (*marshal)(Proxy *, uint32_t, ...);
        void (*destroy)(Proxy *);
        int (*add_listener)(Proxy *, void (**)(void), void *);
        void *(*create_wrapper)(void *);
        void (*wrapper_destroy)(void *);
        void (*set_queue)(Proxy *, void *queue);
        void *(*create_queue)(void *display);
        int (*roundtrip_queue)(void *display, void *queue);
        int (*flush)(void *display);
        const struct wl_interface *registry, *compositor, *region, *surface;
        Proxy *the_compositor, *manager;
} way;

static const struct wl_interface *blur_types[2];
static const struct wl_interface *region_types[1];
static const struct wl_interface *unset_types[1];

static const struct wl_message blur_requests[] = {
        { "commit", "", region_types },
        { "set_region", "?o", region_types },
        { "release", "", region_types }
};
static const struct wl_interface blur_interface = { "org_kde_kwin_blur", 1, 3,
                                                    blur_requests, 0, NULL };
static const struct wl_message manager_requests[] = {
        { "create", "no", blur_types }, { "unset", "o", unset_types }
};
static const struct wl_interface manager_interface = {
        "org_kde_kwin_blur_manager", 1, 2, manager_requests, 0, NULL
};

static void on_global(void *data, Proxy *registry, uint32_t name,
                      const char *interface, uint32_t version)
{
        const struct wl_interface *wanted =
                strcmp(interface, "wl_compositor") == 0 ? way.compositor :
                strcmp(interface, manager_interface.name) == 0 ?
                                                          &manager_interface :
                                                          NULL;
        Proxy *made;

        (void)data;
        (void)version;
        if (!wanted)
                return;
        made = way.marshal_constructor_versioned(registry, REGISTRY_BIND,
                                                 wanted, 1, name, wanted->name,
                                                 1, NULL);
        if (wanted == way.compositor)
                way.the_compositor = made;
        else
                way.manager = made;
}

static void on_global_remove(void *data, Proxy *registry, uint32_t name)
{
        (void)data;
        (void)registry;
        (void)name;
}

static bool load_wayland(void)
{
        void *library = dlopen("libwayland-client.so.0", RTLD_LAZY);
        const struct {
                void *to;
                const char *name;
        } all[] = {
                { &way.marshal_constructor, "wl_proxy_marshal_constructor" },
                { &way.marshal_constructor_versioned,
                  "wl_proxy_marshal_constructor_versioned" },
                { &way.marshal, "wl_proxy_marshal" },
                { &way.destroy, "wl_proxy_destroy" },
                { &way.add_listener, "wl_proxy_add_listener" },
                { &way.create_wrapper, "wl_proxy_create_wrapper" },
                { &way.wrapper_destroy, "wl_proxy_wrapper_destroy" },
                { &way.set_queue, "wl_proxy_set_queue" },
                { &way.create_queue, "wl_display_create_queue" },
                { &way.roundtrip_queue, "wl_display_roundtrip_queue" },
                { &way.flush, "wl_display_flush" },
                { &way.registry, "wl_registry_interface" },
                { &way.compositor, "wl_compositor_interface" },
                { &way.region, "wl_region_interface" },
                { &way.surface, "wl_surface_interface" }
        };
        size_t i;

        for (i = 0; library && i < sizeof all / sizeof *all; ++i) {
                void *found = dlsym(library, all[i].name);

                if (!found)
                        return false;
                memcpy(all[i].to, &found, sizeof found);
        }
        return library != NULL;
}

/* False if there is no blur. The display is the one of GLFW, and what arrives for
 * these objects goes in a queue apart from its own. */
static bool open_wayland(void *display)
{
        static const RegistryListener listener = { on_global,
                                                   on_global_remove };
        static bool tried;
        void *queue;
        Proxy *wrapper, *registry;

        if (tried)
                return way.manager && way.the_compositor;
        tried = true;
        if (!load_wayland())
                return false;
        blur_types[0] = &blur_interface;
        blur_types[1] = unset_types[0] = way.surface;
        region_types[0] = way.region;
        queue = way.create_queue(display);
        wrapper = queue ? way.create_wrapper(display) : NULL;
        if (!wrapper)
                return false;
        way.set_queue(wrapper, queue);
        registry = way.marshal_constructor(wrapper, DISPLAY_GET_REGISTRY,
                                           way.registry, NULL);
        way.wrapper_destroy(wrapper);
        if (!registry)
                return false;
        way.add_listener(registry, (void (**)(void))&listener, NULL);
        way.roundtrip_queue(display, queue);
        return way.manager && way.the_compositor;
}

static bool wayland_blur(void *display, GLFWwindow *w, const VulkUIBlur *b)
{
        Proxy *surface = glfwGetWaylandWindow(w), *region, *blur;
        Piece *pieces;
        int count = 0, i;

        if (b->radius <= 0) {
                way.marshal(way.manager, MANAGER_UNSET, surface);
                way.flush(display);
                return false;
        }
        pieces = cut_corners(b, &count);
        if (!pieces)
                return false;
        region = way.marshal_constructor(way.the_compositor,
                                         COMPOSITOR_CREATE_REGION, way.region,
                                         NULL);
        blur = way.marshal_constructor(way.manager, MANAGER_CREATE,
                                       &blur_interface, NULL, surface);
        if (region && blur) {
                for (i = 0; i < count; ++i)
                        way.marshal(region, REGION_ADD, pieces[i].x,
                                    pieces[i].y, pieces[i].width,
                                    pieces[i].height);
                way.marshal(blur, BLUR_SET_REGION, region);
                way.marshal(blur, BLUR_COMMIT);
        }
        if (blur) { /* the surface keeps it */
                way.marshal(blur, BLUR_RELEASE);
                way.destroy(blur);
        }
        if (region) {
                way.marshal(region, REGION_DESTROY);
                way.destroy(region);
        }
        way.flush(display);
        free(pieces);
        return region && blur;
}

/* ---- for desktop.c ---- */

/* NULL if it is not what is in use */
static void *wayland_display(void)
{
        return glfwGetWaylandDisplay && glfwGetWaylandWindow ?
                       glfwGetWaylandDisplay() :
                       NULL;
}

bool vulkui_desktop_can_blur(void)
{
        void *display = wayland_display();

        if (display)
                return open_wayland(display);
#ifdef HAS_X11
        display = open_x11();
        if (display)
                return x11_can_blur(display);
#endif
        return false;
}

bool vulkui_desktop_blur(GLFWwindow *w, const VulkUIBlur *b)
{
        void *display = wayland_display();

        if (display)
                return open_wayland(display) && wayland_blur(display, w, b);
#ifdef HAS_X11
        display = open_x11();
        if (display)
                return x11_blur(display, w, b);
#endif
        return false;
}
