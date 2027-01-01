/* SPDX-License-Identifier: GPL-3.0-only */
/* The main thread: UIKit, that tells about the screen and the finger, and the
 * functions to ask it for a window.
 *
 * iOS lets no program draw over the others, so all of them are in the window of
 * the program, each one in a view with its own CAMetalLayer:
 *
 *      UIWindow > the view of VulkUIController >
 *              (UITextView, see keyboard.m), a cover, VulkUIView... */
#import <QuartzCore/CAMetalLayer.h>
#import <UIKit/UIKit.h>

#include <mach-o/getsect.h>
#include <mach-o/ldsyms.h>
#include <TargetConditionals.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "ios.h"

#define LEAVE_TIME 2 /* seconds to save; after about 5, iOS kills it */
#define SLOP 10 /* points that a finger moves without meaning it */

@class VulkUIController;

VulkUILock vulkui_ios_lock = VULKUI_LOCK_INIT;
/* protected by the lock; only the main thread takes them out */
static VulkUIIOS *windows;
static int main_result; /* of the first vulkui_main() */

/* only for the main thread, but this one is there before any other thread */
static VulkUIController *controller;
static UIView *cover; /* what is not of any window */
static bool in_background;
static UIStatusBarStyle bars;

/* ---- for the other threads ---- */

void vulkui_os_log(VulkUIApp *app, const char *text)
{
        NSLog(@"%s: %s", app->config.title ? app->config.title : "VulkUI",
              text);
}

void *vulkui_native_handle(VulkUIApp *app)
{
        (void)app;
        return (__bridge void *)controller;
}

void vulkui_copy(VulkUIApp *app, const char *text)
{
        NSString *copy = [NSString stringWithUTF8String:text];

        (void)app;
        if (copy)
                dispatch_async(dispatch_get_main_queue(), ^{
                        UIPasteboard.generalPasteboard.string = copy;
                });
}

/* not on the main thread, that may be waiting: see LEAVE_TIME */
char *vulkui_os_paste(VulkUIApp *app)
{
        (void)app;
        @autoreleasepool {
                NSString *text = UIPasteboard.generalPasteboard.string;

                return text ? strdup(text.UTF8String) : NULL;
        }
}

VulkUIFile vulkui_ios_font(const char *section)
{
        unsigned long size = 0;
        const void *data = getsectiondata(&_mh_execute_header, "__DATA",
                                          section, &size);

        return (VulkUIFile){ data, data ? size : 0 };
}

VULKUI_THREAD(run, arg)
{
        VulkUIIOS *s = arg;
        int result = vulkui_ios_run(s);

        lock(&vulkui_ios_lock);
        if (!s->config.run && main_result == 0)
                main_result = result;
        s->finished = true;
        condition_tell(&s->changed); /* see set_hidden() */
        unlock(&vulkui_ios_lock);
        vulkui_ios_wake_main();
        return 0;
}

/* ---- a view for each window ---- */

/* one finger: UIKit ignores the others unless .multipleTouchEnabled is set */
@interface VulkUIView : UIView
- (instancetype)initWithState:(VulkUIIOS *)state;
- (void)moveTo:(CGPoint)place;
- (void)resizeTo:(CGSize)size;
- (void)place;
/* a corner of less than 0 is without it */
- (void)blurWithCorner:(CGFloat)corner dark:(bool)dark;
- (void)close;
@end

@interface VulkUIView ()
/* It is behind the view, in the same place: what is inside of a view is drawn over
 * its layer. NULL without it. */
@property(nonatomic) UIVisualEffectView *blur;
@end

static void bring(VulkUIView *view, UIView *parent)
{
        if (view.blur)
                [parent bringSubviewToFront:view.blur];
        [parent bringSubviewToFront:view];
}

/* the ones that want to be on top stay there */
static void raise_view(VulkUIView *view, UIView *parent)
{
        VulkUIIOS *s;

        bring(view, parent);
        for (s = windows; s; s = s->next)
                if (s->view && s->config.run && s->config.on_top &&
                    s->view != (__bridge void *)view)
                        bring((__bridge VulkUIView *)s->view, parent);
}

@implementation VulkUIView {
        VulkUIIOS *_state;
        /* where it was asked to be, in points. A width or height of 0 is all */
        CGPoint _place;
        CGSize _size;
        /* the finger moves the window */
        bool _may_drag, _dragging;
        CGPoint _start, _from;
}

+ (Class)layerClass
{
        return CAMetalLayer.class;
}

- (instancetype)initWithState:(VulkUIIOS *)state
{
        const VulkUIWindow *w = &state->config;

        self = [super initWithFrame:CGRectZero];
        _state = state;
        if (!w->run)
                return self;
        _place = CGPointMake(w->x, w->y);
        _size = CGSizeMake(w->width, w->height);
        self.opaque = self.layer.opaque = !w->transparent;
        /* it is not stretched until the program draws it with another size */
        self.layer.contentsGravity = kCAGravityTopLeft;
        if (!w->frameless && !w->transparent) { /* or nobody sees its edge */
                self.layer.shadowOpacity = 0.3f;
                self.layer.shadowRadius = 12;
                self.layer.shadowOffset = CGSizeMake(0, 4);
        }
        return self;
}

- (void)push:(VulkUITouch)t
{
        VulkUIIOS *s = _state;
        VulkUIEvent e = { .kind = EVENT_TOUCH, .touch = t };

        lock(&vulkui_ios_lock);
        if (s->event_count > 0 &&
            vulkui_app_replaces(&e, &s->events[s->event_count - 1])) {
                s->events[s->event_count - 1] = e;
        } else {
                if (s->event_count == s->event_cap) {
                        size_t cap = s->event_cap ? s->event_cap * 2 : 32;
                        VulkUIEvent *more =
                                realloc(s->events, cap * sizeof *more);

                        if (!more) {
                                unlock(&vulkui_ios_lock);
                                return;
                        }
                        s->events = more;
                        s->event_cap = cap;
                }
                s->events[s->event_count++] = e;
        }
        condition_tell(&s->changed);
        unlock(&vulkui_ios_lock);
}

/* the size, the scale, what is covered and the theme */
- (void)tell
{
        VulkUIIOS *s = _state;
        float density = (float)self.contentScaleFactor;
        int width = (int)lround(self.bounds.size.width * density);
        int height = (int)lround(self.bounds.size.height * density);
        UIEdgeInsets covered = self.safeAreaInsets;
        double keyboard = 0;

        if (!self.window || width <= 0 || height <= 0)
                return;
        if (vulkui_ios_keyboard_owner() == s)
                keyboard = fmax(CGRectGetMaxY(self.frame) -
                                        vulkui_ios_keyboard_top(),
                                0);
        lock(&vulkui_ios_lock);
        s->resized |= width != s->width || height != s->height;
        s->scaled |= density != s->density;
        s->width = width;
        s->height = height;
        s->density = density;
        s->inset_top = (float)covered.top * density;
        s->inset_bottom = (float)covered.bottom * density;
        s->inset_keyboard = (float)keyboard * density;
        s->dark = self.traitCollection.userInterfaceStyle ==
                  UIUserInterfaceStyleDark;
        s->still = UIAccessibilityIsReduceMotionEnabled();
        s->woken = true;
        condition_tell(&s->changed);
        unlock(&vulkui_ios_lock);
        if (s->started)
                return;
        /* only now, because the program may ask for the size at once */
        s->layer = (__bridge void *)self.layer;
        s->started = thread_start(&s->thread, run, s);
        if (s->started)
                return;
        vulkui_os_log(&s->app, "There are no more threads");
        lock(&vulkui_ios_lock);
        if (!s->config.run)
                main_result = 1;
        s->finished = true;
        unlock(&vulkui_ios_lock);
        vulkui_ios_wake_main();
}

/* ---- where it is ---- */

- (void)place
{
        UIView *parent = self.superview;
        UIEdgeInsets covered = parent.safeAreaInsets;
        CGRect all, r;

        if (!parent)
                return;
        if (!_state->config.run) {
                /* On its side, a phone covers the left and the right too, and
                 * VulkUI only knows about the top and the bottom: the view does
                 * not go there. */
                covered.top = covered.bottom = 0;
                self.frame = UIEdgeInsetsInsetRect(parent.bounds, covered);
                [self tell];
                return;
        }
        all = UIEdgeInsetsInsetRect(parent.bounds, covered);
        r.size.width = _size.width > 0 ? MIN(_size.width, all.size.width) :
                                         all.size.width;
        r.size.height = _size.height > 0 ? MIN(_size.height, all.size.height) :
                                           all.size.height;
        _place.x = MAX(MIN(_place.x, CGRectGetMaxX(all) - r.size.width),
                       all.origin.x);
        _place.y = MAX(MIN(_place.y, CGRectGetMaxY(all) - r.size.height),
                       all.origin.y);
        r.origin = _place;
        /* over the keyboard, while it is open */
        if (vulkui_ios_keyboard_owner() == _state)
                r.origin.y = MAX(MIN(r.origin.y, vulkui_ios_keyboard_top() -
                                                         r.size.height),
                                 all.origin.y);
        self.frame = r;
        self.blur.frame = r;
        if (self.layer.shadowOpacity > 0)
                self.layer.shadowPath =
                        [UIBezierPath bezierPathWithRect:self.bounds].CGPath;
        [self tell];
}

- (void)moveTo:(CGPoint)place
{
        _place = place;
        [self place];
}

- (void)resizeTo:(CGSize)size
{
        _size = size;
        [self place];
}

/* how much it blurs is up to iOS */
- (void)blurWithCorner:(CGFloat)corner dark:(bool)dark
{
        UIBlurEffectStyle style = dark ?
                UIBlurEffectStyleSystemUltraThinMaterialDark :
                UIBlurEffectStyleSystemUltraThinMaterialLight;

        if (corner < 0) {
                [self.blur removeFromSuperview];
                self.blur = nil;
                return;
        }
        if (!self.blur) {
                self.blur = [[UIVisualEffectView alloc] initWithFrame:self.frame];
                self.blur.userInteractionEnabled = NO;
                self.blur.clipsToBounds = YES;
                [self.superview insertSubview:self.blur belowSubview:self];
        }
        self.blur.effect = [UIBlurEffect effectWithStyle:style];
        self.blur.layer.cornerRadius = corner;
}

- (void)close
{
        [self.blur removeFromSuperview];
        [self removeFromSuperview];
}

- (void)didMoveToWindow
{
        [super didMoveToWindow];
        if (self.window) /* pixels, also where a point is not 2 or 3 of them */
                self.contentScaleFactor = self.window.screen.nativeScale;
        [self tell];
}

- (void)layoutSubviews
{
        [super layoutSubviews];
        [self tell];
}

- (void)safeAreaInsetsDidChange
{
        [super safeAreaInsetsDidChange];
        [self tell];
}

- (void)traitCollectionDidChange:(UITraitCollection *)before
{
        [super traitCollectionDidChange:before];
        [self tell];
}

/* ---- the finger ---- */

- (VulkUITouch)at:(NSSet<UITouch *> *)touches
{
        CGPoint p = [touches.anyObject locationInView:self];
        CGFloat scale = self.contentScaleFactor;

        return (VulkUITouch){ .x = (float)(p.x * scale),
                              .y = (float)(p.y * scale) };
}

/* true if the finger is moving the window, and not touching the program */
- (bool)drag:(NSSet<UITouch *> *)touches
{
        CGPoint p = [touches.anyObject locationInView:self.superview];

        if (!_may_drag)
                return false;
        if (!_dragging) {
                if (hypot(p.x - _start.x, p.y - _start.y) <= SLOP)
                        return false;
                [self push:(VulkUITouch){ .cancelled = true }];
                _dragging = true;
        }
        [self moveTo:CGPointMake(_from.x + p.x - _start.x,
                                 _from.y + p.y - _start.y)];
        return true;
}

- (void)touchesBegan:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
        VulkUITouch t = [self at:touches];
        VulkUIIOS *typing = vulkui_ios_keyboard_owner();
        VulkUIRect r;

        if (typing && typing != _state && typing->config.run)
                vulkui_ios_keyboard_leave();
        if (_state->config.run) {
                raise_view(self, self.superview);
                lock(&vulkui_ios_lock);
                r = _state->handle;
                unlock(&vulkui_ios_lock);
                _may_drag = t.x >= r.x && t.x < r.x + r.w && t.y >= r.y &&
                            t.y < r.y + r.h;
                _dragging = false;
                _start = [touches.anyObject locationInView:self.superview];
                _from = self.frame.origin;
        }
        t.pressed = t.down = true;
        [self push:t];
}

- (void)touchesMoved:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
        VulkUITouch t = [self at:touches];

        if ([self drag:touches])
                return;
        t.down = true;
        [self push:t];
}

- (void)touchesEnded:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
        VulkUITouch t = [self at:touches];

        if (_dragging)
                return;
        t.released = true;
        [self push:t];
}

- (void)touchesCancelled:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
        VulkUITouch t = [self at:touches];

        if (_dragging)
                return;
        t.cancelled = true;
        [self push:t];
}

@end

/* ---- the screen ---- */

@interface VulkUIController : UIViewController
@end

@implementation VulkUIController

- (void)viewDidLoad
{
        [super viewDidLoad];
        self.view.backgroundColor = UIColor.systemBackgroundColor;
        vulkui_ios_keyboard_open((__bridge void *)self.view);
        /* it also hides the view of the keyboard */
        cover = [[UIView alloc] initWithFrame:self.view.bounds];
        cover.backgroundColor = UIColor.systemBackgroundColor;
        cover.autoresizingMask = UIViewAutoresizingFlexibleWidth |
                                 UIViewAutoresizingFlexibleHeight;
        [self.view addSubview:cover];
        vulkui_ios_wake_main();
}

- (UIStatusBarStyle)preferredStatusBarStyle
{
        return bars;
}

- (void)viewDidLayoutSubviews
{
        [super viewDidLayoutSubviews];
        vulkui_ios_place_all();
}

@end

void vulkui_ios_place_all(void)
{
        VulkUIIOS *s;

        /* only this thread takes them out, and the new ones go first */
        lock(&vulkui_ios_lock);
        s = windows;
        unlock(&vulkui_ios_lock);
        for (; s; s = s->next)
                [(__bridge VulkUIView *)s->view place];
}

/* ---- what the windows want ---- */

static void open_view(VulkUIIOS *s)
{
        VulkUIView *view = [[VulkUIView alloc] initWithState:s];
        UIView *parent = controller.view;

        s->view = (void *)CFBridgingRetain(view);
        if (s->config.run) {
                [parent addSubview:view];
                raise_view(view, parent);
        } else { /* behind the others, if it was closed and opens again */
                [parent insertSubview:view aboveSubview:cover];
        }
        [view place];
}

/* Since iOS 17 the default looks at what is under them. Before, only at the theme
 * of the system, and the one of the program may be another. */
static void set_bars(UIStatusBarStyle style)
{
        if (@available(iOS 17, *))
                return;
        bars = style;
        [controller setNeedsStatusBarAppearanceUpdate];
}

/* the thread already ended */
static void close_view(VulkUIIOS *s)
{
        VulkUIIOS **p;

        if (vulkui_ios_keyboard_owner() == s)
                vulkui_ios_keyboard_leave();
        if (!s->config.run) /* now they are over the cover */
                set_bars(UIStatusBarStyleDefault);
        lock(&vulkui_ios_lock);
        for (p = &windows; *p != s; p = &(*p)->next)
                ;
        *p = s->next;
        unlock(&vulkui_ios_lock);
        if (s->started)
                thread_join(s->thread);
        [(__bridge VulkUIView *)s->view close];
        if (s->view)
                CFRelease(s->view);
        condition_close(&s->changed);
        free(s->events);
        free(s->typed);
        free(s);
        vulkui_wake_all(NULL); /* they may show if it is open */
}

static void do_blur(VulkUIIOS *s)
{
        /* the user may turn it off in the settings */
        bool can = !UIAccessibilityIsReduceTransparencyEnabled(), on, dark;
        float corner;

        lock(&vulkui_ios_lock);
        on = can && s->want_radius > 0 && s->config.run && s->config.blur &&
             s->config.transparent;
        if (!s->want_blur && on == s->blurred) {
                unlock(&vulkui_ios_lock);
                return;
        }
        corner = s->want_corner;
        dark = s->want_dark;
        s->want_blur = false;
        if (s->blurred != on) { /* what it draws depends on it */
                s->blurred = on;
                s->woken = true;
                condition_tell(&s->changed);
        }
        unlock(&vulkui_ios_lock);
        [(__bridge VulkUIView *)s->view blurWithCorner:on ? corner : -1
                                                  dark:dark];
}

static void do_wishes(VulkUIIOS *s)
{
        VulkUIView *view = (__bridge VulkUIView *)s->view;
        bool move, size, keyboard, bars_changed, over_light;
        CGPoint to;
        CGSize wanted;

        lock(&vulkui_ios_lock);
        move = s->want_move && s->config.run;
        size = s->want_size && s->config.run;
        keyboard = s->keyboard_changed;
        bars_changed = s->bars_changed;
        over_light = s->over_light;
        s->bars_changed = false;
        to = CGPointMake(s->want_x, s->want_y);
        wanted = CGSizeMake(s->want_width, s->want_height);
        s->want_move = s->want_size = s->keyboard_changed = false;
        unlock(&vulkui_ios_lock);
        if (move)
                [view moveTo:to];
        if (size)
                [view resizeTo:wanted];
        do_blur(s);
        if (keyboard)
                vulkui_ios_keyboard_update(s);
        if (bars_changed)
                set_bars(over_light ? UIStatusBarStyleDarkContent :
                                      UIStatusBarStyleLightContent);
}

static void serve(void)
{
        VulkUIIOS *s, *next;
        bool finished;

        if (!controller.viewLoaded)
                return;
        lock(&vulkui_ios_lock);
        s = windows;
        unlock(&vulkui_ios_lock);
        for (; s; s = next) {
                lock(&vulkui_ios_lock);
                next = s->next;
                finished = s->finished;
                unlock(&vulkui_ios_lock);
                if (finished)
                        close_view(s);
                else if (s->view)
                        do_wishes(s);
                else if (!in_background) /* where nobody can draw */
                        open_view(s);
        }
        lock(&vulkui_ios_lock);
        s = windows;
        unlock(&vulkui_ios_lock);
        if (!s)
                exit(main_result);
}

void vulkui_ios_wake_main(void)
{
        dispatch_async(dispatch_get_main_queue(), ^{
                serve();
        });
}

/* ---- for the program, on any thread ---- */

/* these two, with the lock */

static VulkUIIOS *find(VulkUIID id, bool is_main)
{
        VulkUIIOS *s = windows;

        while (s && (s->id != id || !s->config.run != is_main || s->closing ||
                     s->finished))
                s = s->next;
        return s;
}

/* its thread starts when there is a view for it */
static bool start(VulkUIID id, const VulkUIWindow *config)
{
        VulkUIIOS *s = calloc(1, sizeof *s);

        if (!s)
                return false;
        s->id = id;
        s->config = *config;
        condition_open(&s->changed);
        s->next = windows;
        windows = s;
        vulkui_ios_wake_main();
        return true;
}

void vulkui_quit(VulkUIApp *app)
{
        lock(&vulkui_ios_lock);
        ((VulkUIIOS *)app)->closing = true;
        unlock(&vulkui_ios_lock);
        app->quit = true;
}

void vulkui_wake(VulkUIApp *app)
{
        VulkUIIOS *s = (VulkUIIOS *)app;

        lock(&vulkui_ios_lock);
        s->woken = true;
        condition_tell(&s->changed);
        unlock(&vulkui_ios_lock);
}

void vulkui_wake_all(VulkUIApp *app)
{
        VulkUIIOS *s;

        (void)app;
        lock(&vulkui_ios_lock);
        for (s = windows; s; s = s->next) {
                s->woken = true;
                condition_tell(&s->changed);
        }
        unlock(&vulkui_ios_lock);
}

/* they are only over the program itself */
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
        bool ok;

        (void)app;
        if (!config || !config->run)
                return false;
        lock(&vulkui_ios_lock);
        ok = find(id, false) != NULL || start(id, config);
        unlock(&vulkui_ios_lock);
        return ok;
}

bool vulkui_window_is_open(VulkUIApp *app, VulkUIID id)
{
        bool open;

        (void)app;
        lock(&vulkui_ios_lock);
        open = find(id, false) != NULL;
        unlock(&vulkui_ios_lock);
        return open;
}

void vulkui_window_close(VulkUIApp *app, VulkUIID id)
{
        VulkUIIOS *s;

        (void)app;
        lock(&vulkui_ios_lock);
        s = find(id, false);
        if (s) {
                s->closing = true;
                condition_tell(&s->changed);
        }
        unlock(&vulkui_ios_lock);
}

void vulkui_window_handle(VulkUIApp *app, VulkUIRect r)
{
        lock(&vulkui_ios_lock);
        ((VulkUIIOS *)app)->handle = r;
        unlock(&vulkui_ios_lock);
}

bool vulkui_window_blur(VulkUIApp *app, float radius, float corner)
{
        VulkUIIOS *s = (VulkUIIOS *)app;
        bool dark = vulkui_app_is_dark(app), on;

        lock(&vulkui_ios_lock);
        on = s->blurred && radius > 0;
        if (s->want_radius != radius || s->want_corner != corner ||
            s->want_dark != dark) {
                s->want_radius = radius;
                s->want_corner = corner;
                s->want_dark = dark;
                s->want_blur = true;
                vulkui_ios_wake_main();
        }
        unlock(&vulkui_ios_lock);
        return on;
}

void vulkui_window_move(VulkUIApp *app, float x, float y)
{
        VulkUIIOS *s = (VulkUIIOS *)app;

        lock(&vulkui_ios_lock);
        s->want_move = true;
        s->want_x = x;
        s->want_y = y;
        unlock(&vulkui_ios_lock);
        vulkui_ios_wake_main();
}

void vulkui_window_resize(VulkUIApp *app, float width, float height)
{
        VulkUIIOS *s = (VulkUIIOS *)app;

        lock(&vulkui_ios_lock);
        s->want_size = true;
        s->want_width = width;
        s->want_height = height;
        unlock(&vulkui_ios_lock);
        vulkui_ios_wake_main();
}

/* if it is open, it always is on the screen, behind the others */
void vulkui_show_main(VulkUIApp *app)
{
        (void)app;
        lock(&vulkui_ios_lock);
        if (!find(0, true))
                start(0, &(VulkUIWindow){ .run = NULL });
        unlock(&vulkui_ios_lock);
}

/* ---- life cycle ---- */

static void set_hidden(bool hidden)
{
        VulkUIIOS *s;
        int i = 0;

        in_background = hidden;
        lock(&vulkui_ios_lock);
        for (s = windows; s; s = s->next) {
                s->hidden = hidden;
                s->stopped = false;
                condition_tell(&s->changed);
        }
        /* nothing may be drawn after this returns. It has an end in case a
         * program is busy, or its thread waits for this one */
        for (s = windows; hidden && s; s = s->next)
                while (s->started && !s->stopped && !s->finished &&
                       i++ < LEAVE_TIME * 10)
                        condition_wait(&s->changed, &vulkui_ios_lock, 0.1f);
        unlock(&vulkui_ios_lock);
        if (!hidden)
                vulkui_ios_wake_main(); /* the ones that wait to open */
}

@interface VulkUIScene : UIResponder <UIWindowSceneDelegate>
@property(nonatomic, strong) UIWindow *window;
@end

@implementation VulkUIScene

- (void)scene:(UIScene *)scene
        willConnectToSession:(UISceneSession *)session
                     options:(UISceneConnectionOptions *)options
{
        /* iOS may take the scene away and make another one later: the program
         * goes on with the same views */
        if (!controller) {
                controller = [VulkUIController new];
                vulkui_show_main(NULL);
        }
        self.window = [[UIWindow alloc]
                initWithWindowScene:(UIWindowScene *)scene];
        self.window.rootViewController = controller;
        [self.window makeKeyAndVisible];
}

- (void)sceneWillEnterForeground:(UIScene *)scene
{
        set_hidden(false);
}

- (void)sceneDidEnterBackground:(UIScene *)scene
{
        set_hidden(true);
}

@end

@interface VulkUIDelegate : UIResponder <UIApplicationDelegate>
@end

@implementation VulkUIDelegate

- (UISceneConfiguration *)application:(UIApplication *)application
        configurationForConnectingSceneSession:(UISceneSession *)session
                                       options:(UISceneConnectionOptions *)options
{
        UISceneConfiguration *c = [[UISceneConfiguration alloc]
                initWithName:nil
                 sessionRole:session.role];

        c.delegateClass = VulkUIScene.class;
        return c;
}

@end

int main(int argc, char **argv)
{
#if TARGET_OS_SIMULATOR
        /* MoltenVK 1.4.2 uses two things of Metal that stop the GPU of the
         * simulator. A real device does not need this */
        setenv("MVK_CONFIG_USE_METAL_ARGUMENT_BUFFERS", "0", false);
        setenv("MVK_CONFIG_VK_SEMAPHORE_SUPPORT_STYLE", "0", false);
#endif
        @autoreleasepool {
                return UIApplicationMain(
                        argc, argv, nil,
                        NSStringFromClass(VulkUIDelegate.class));
        }
}
