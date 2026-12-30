/* SPDX-License-Identifier: GPL-3.0-only */
/* The main thread: UIKit, that tells about the screen and the finger. */
#import <QuartzCore/CAMetalLayer.h>
#import <UIKit/UIKit.h>

#include <mach-o/getsect.h>
#include <mach-o/ldsyms.h>
#include <TargetConditionals.h>
#include <stdlib.h>
#include <string.h>

#include "ios.h"

#define LEAVE_TIME 2 /* seconds to save; after about 5, iOS kills it */

static VulkUIIOS state = { .lock = VULKUI_LOCK_INIT };

/* ---- for the other thread ---- */

void vulkui_os_log(VulkUIApp *app, const char *text)
{
        NSLog(@"%s: %s", app->config.title ? app->config.title : "VulkUI",
              text);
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

void vulkui_ios_end(int result)
{
        dispatch_async(dispatch_get_main_queue(), ^{
                exit(result);
        });
}

static void push_touch(const VulkUITouch *t)
{
        VulkUIEvent e = { .kind = EVENT_TOUCH, .touch = *t };

        lock(&state.lock);
        if (state.event_count > 0 &&
            vulkui_app_replaces(&e, &state.events[state.event_count - 1])) {
                state.events[state.event_count - 1] = e;
        } else {
                if (state.event_count == state.event_cap) {
                        size_t cap = state.event_cap ? state.event_cap * 2 : 32;
                        VulkUIEvent *more =
                                realloc(state.events, cap * sizeof *more);

                        if (!more) {
                                unlock(&state.lock);
                                return;
                        }
                        state.events = more;
                        state.event_cap = cap;
                }
                state.events[state.event_count++] = e;
        }
        condition_tell(&state.changed);
        unlock(&state.lock);
}

/* ---- the screen ---- */

/* one finger: UIKit ignores the others unless .multipleTouchEnabled is set */
@interface VulkUIView : UIView
@end

@implementation VulkUIView

+ (Class)layerClass
{
        return CAMetalLayer.class;
}

/* the size, the scale, what is covered and the theme */
- (void)tell
{
        static bool started;
        float density = (float)self.contentScaleFactor;
        int width = (int)lround(self.bounds.size.width * density);
        int height = (int)lround(self.bounds.size.height * density);
        UIEdgeInsets covered = self.safeAreaInsets;

        if (!self.window || width <= 0 || height <= 0)
                return;
        lock(&state.lock);
        state.resized |= width != state.width || height != state.height;
        state.scaled |= density != state.density;
        state.width = width;
        state.height = height;
        state.density = density;
        state.inset_top = (float)covered.top * density;
        state.inset_bottom = (float)covered.bottom * density;
        state.dark = self.traitCollection.userInterfaceStyle ==
                     UIUserInterfaceStyleDark;
        state.still = UIAccessibilityIsReduceMotionEnabled();
        state.woken = true;
        condition_tell(&state.changed);
        unlock(&state.lock);
        if (!started) { /* the program may ask for the size at once */
                started = true;
                state.layer = (__bridge void *)self.layer;
                if (!vulkui_ios_start(&state))
                        abort();
        }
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

- (VulkUITouch)at:(NSSet<UITouch *> *)touches
{
        CGPoint p = [touches.anyObject locationInView:self];
        CGFloat scale = self.contentScaleFactor;

        return (VulkUITouch){ .x = (float)(p.x * scale),
                              .y = (float)(p.y * scale) };
}

- (void)touchesBegan:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
        VulkUITouch t = [self at:touches];

        t.pressed = t.down = true;
        push_touch(&t);
}

- (void)touchesMoved:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
        VulkUITouch t = [self at:touches];

        t.down = true;
        push_touch(&t);
}

- (void)touchesEnded:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
        VulkUITouch t = [self at:touches];

        t.released = true;
        push_touch(&t);
}

- (void)touchesCancelled:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
        VulkUITouch t = [self at:touches];

        t.cancelled = true;
        push_touch(&t);
}

@end

/* On its side, a phone covers the left and the right too, and VulkUI only knows
 * about the top and the bottom: the view does not go there. */
@interface VulkUIController : UIViewController
@end

@implementation VulkUIController {
        VulkUIView *_drawn;
}

- (void)viewDidLoad
{
        [super viewDidLoad];
        self.view.backgroundColor = UIColor.systemBackgroundColor;
        _drawn = [[VulkUIView alloc] initWithFrame:self.view.bounds];
        [self.view addSubview:_drawn];
        vulkui_ios_keyboard_open(&state, (__bridge void *)_drawn);
}

- (void)viewDidLayoutSubviews
{
        UIEdgeInsets covered = self.view.safeAreaInsets;

        [super viewDidLayoutSubviews];
        covered.top = covered.bottom = 0;
        _drawn.frame = UIEdgeInsetsInsetRect(self.view.bounds, covered);
}

@end

/* ---- life cycle ---- */

static void set_hidden(bool hidden)
{
        int i;

        lock(&state.lock);
        state.hidden = hidden;
        state.stopped = false;
        condition_tell(&state.changed);
        /* nothing may be drawn after this returns. It has an end in case the
         * program is busy, or its thread waits for this one */
        for (i = 0; hidden && !state.stopped && i < LEAVE_TIME * 10; ++i)
                condition_wait(&state.changed, &state.lock, 0.1f);
        unlock(&state.lock);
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
         * goes on with the same view */
        static VulkUIController *controller;

        if (!controller) {
                controller = [VulkUIController new];
                state.controller = (__bridge void *)controller;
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
        condition_open(&state.changed);
        @autoreleasepool {
                return UIApplicationMain(
                        argc, argv, nil,
                        NSStringFromClass(VulkUIDelegate.class));
        }
}
