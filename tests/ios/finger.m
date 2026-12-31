/* SPDX-License-Identifier: GPL-3.0-only */
/* Nothing in the simulator touches the screen from outside, so this gives the
 * view that is there what UIKit would. */
#import <UIKit/UIKit.h>

#include <stdatomic.h>
#include <stdio.h>

#include "finger.h"

@interface Finger : UITouch
@property(nonatomic) CGPoint place; /* in the window */
@end

@implementation Finger

- (CGPoint)locationInView:(UIView *)view
{
        return [view convertPoint:self.place fromView:nil];
}

@end

static UIWindow *window(void)
{
        UIWindowScene *scene =
                (UIWindowScene *)UIApplication.sharedApplication.connectedScenes
                        .anyObject;

        return scene.windows.firstObject;
}

static void after(double seconds, dispatch_block_t what)
{
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW,
                                     (int64_t)(seconds * NSEC_PER_SEC)),
                       dispatch_get_main_queue(), what);
}

static void drag_points(CGPoint from, CGPoint to, int steps)
{
        Finger *finger = [Finger new];
        NSSet *touches = [NSSet setWithObject:finger];
        UIView *view;
        int i;

        finger.place = from;
        view = [window() hitTest:finger.place withEvent:nil];
        [view touchesBegan:touches withEvent:nil];
        for (i = 1; i <= steps; ++i)
                after(i * 0.02, ^{
                        float t = (float)i / (float)steps;

                        finger.place = CGPointMake(
                                from.x + (to.x - from.x) * t,
                                from.y + (to.y - from.y) * t);
                        [view touchesMoved:touches withEvent:nil];
                });
        after((steps + 1) * 0.02, ^{
                [view touchesEnded:touches withEvent:nil];
        });
}

/* from one part of the screen to another, from 0 to 1 */
static void drag(CGPoint from, CGPoint to, int steps)
{
        CGSize size = window().bounds.size;

        drag_points(CGPointMake(from.x * size.width, from.y * size.height),
                    CGPointMake(to.x * size.width, to.y * size.height), steps);
}

void finger_tap(void)
{
        after(0, ^{
                drag(CGPointMake(0.5, 0.27), CGPointMake(0.5, 0.27), 1);
        });
}

void finger_drag(void)
{
        after(0, ^{
                drag(CGPointMake(0.5, 0.9), CGPointMake(0.5, 0.6), 10);
        });
}

void finger_tap_field(void)
{
        after(0, ^{ /* after the text, but inside of the field */
                drag(CGPointMake(0.7, 0.16), CGPointMake(0.7, 0.16), 1);
        });
}

/* ---- the keyboard ---- */

static UITextView *typing(UIView *view)
{
        if (view.isFirstResponder && [view isKindOfClass:UITextView.class])
                return (UITextView *)view;
        for (UIView *inside in view.subviews) {
                UITextView *found = typing(inside);

                if (found)
                        return found;
        }
        return nil;
}

void finger_type(void)
{
        after(0, ^{
                UITextView *view = typing(window());

                if (!view)
                        puts("nothing has the keyboard");
                [view insertText:@", ax"];
                [view deleteBackward];
                [view insertText:@"\u00e7"];
                [view setMarkedText:@"~" selectedRange:NSMakeRange(1, 0)];
                [view setMarkedText:@"\u00e3" selectedRange:NSMakeRange(1, 0)];
                [view unmarkText];
                [view insertText:@"o \U0001F600"];
                view.selectedRange = NSMakeRange(0, 0);
                [view insertText:@"\u00a1"];
        });
}

void finger_enter(void)
{
        after(0, ^{
                UITextView *view = typing(window());

                /* as UIKit does with a key */
                if ([view.delegate textView:view
                            shouldChangeTextInRange:view.selectedRange
                                    replacementText:@"\n"])
                        [view insertText:@"\n"];
        });
}

/* ---- the window that floats ---- */

static CGRect floating(void)
{
        return window().rootViewController.view.subviews.lastObject.frame;
}

void finger_window_tap(float x, float y)
{
        after(0, ^{
                CGRect r = floating();
                CGPoint p = CGPointMake(r.origin.x + x * r.size.width,
                                        r.origin.y + y * r.size.height);

                drag_points(p, p, 1);
        });
}

void finger_window_drag(float x, float y)
{
        after(0, ^{
                CGRect r = floating();
                CGPoint p = CGPointMake(CGRectGetMidX(r), CGRectGetMidY(r));

                drag_points(p, CGPointMake(p.x + x, p.y + y), 10);
        });
}

void finger_window_say(const char *what)
{
        after(1, ^{
                CGRect r = floating();

                printf("window %s %g %g %g %g\n", what, r.origin.x, r.origin.y,
                       r.size.width, r.size.height);
        });
}

static atomic_bool waiting;

static void wait_for_it(const char *what, CGRect before, int times)
{
        if (times > 0 && CGRectEqualToRect(floating(), before)) {
                after(0.2, ^{
                        wait_for_it(what, before, times - 1);
                });
                return;
        }
        finger_window_say(what);
        after(1.1, ^{ /* once it was said */
                atomic_store(&waiting, false);
        });
}

void finger_window_say_moved(const char *what)
{
        atomic_store(&waiting, true);
        after(0, ^{
                wait_for_it(what, floating(), 150);
        });
}

bool finger_window_waits(void)
{
        return atomic_load(&waiting);
}
