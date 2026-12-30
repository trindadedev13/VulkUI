/* SPDX-License-Identifier: GPL-3.0-only */
/* Nothing in the simulator touches the screen from outside, so this gives the
 * view that is there what UIKit would. */
#import <UIKit/UIKit.h>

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

/* from one part of the screen to another, from 0 to 1 */
static void drag(CGPoint from, CGPoint to, int steps)
{
        CGSize size = window().bounds.size;
        Finger *finger = [Finger new];
        NSSet *touches = [NSSet setWithObject:finger];
        UIView *view;
        int i;

        finger.place = CGPointMake(from.x * size.width, from.y * size.height);
        view = [window() hitTest:finger.place withEvent:nil];
        [view touchesBegan:touches withEvent:nil];
        for (i = 1; i <= steps; ++i)
                after(i * 0.02, ^{
                        float t = (float)i / (float)steps;

                        finger.place = CGPointMake(
                                (from.x + (to.x - from.x) * t) * size.width,
                                (from.y + (to.y - from.y) * t) * size.height);
                        [view touchesMoved:touches withEvent:nil];
                });
        after((steps + 1) * 0.02, ^{
                [view touchesEnded:touches withEvent:nil];
        });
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
