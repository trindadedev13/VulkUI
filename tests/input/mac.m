/* SPDX-License-Identifier: GPL-3.0-only */
/* input_mac WHAT ...: the mouse and the keyboard of macOS, for drive.sh. The
 * system only lets it if who runs it is allowed in Accessibility. */
#import <Cocoa/Cocoa.h>

#include <stdlib.h>
#include <string.h>

#define PAUSE 50000 /* microseconds */

/* the inside of the window with that title; its place comes from the top left */
static bool find(const char *title, CGRect *out)
{
        NSArray *all = CFBridgingRelease(CGWindowListCopyWindowInfo(
                kCGWindowListOptionOnScreenOnly, kCGNullWindowID));

        for (NSDictionary *w in all) {
                NSString *name = w[(id)kCGWindowName];
                CGRect r, inside;

                if (![name isEqualToString:@(title)] ||
                    ![w[(id)kCGWindowOwnerName] isEqualToString:@"input_test"])
                        continue;
                CGRectMakeWithDictionaryRepresentation(
                        (__bridge CFDictionaryRef)w[(id)kCGWindowBounds], &r);
                inside = [NSWindow
                        contentRectForFrameRect:r
                                      styleMask:NSWindowStyleMaskTitled];
                r.origin.y += r.size.height - inside.size.height;
                r.size.height = inside.size.height;
                *out = r;
                return true;
        }
        fprintf(stderr, "there is no window called %s\n", title);
        return false;
}

static void post(CGEventRef e)
{
        CGEventPost(kCGHIDEventTap, e);
        CFRelease(e);
        usleep(PAUSE);
}

static void mouse(CGEventType type, CGFloat x, CGFloat y)
{
        CGEventRef e = CGEventCreateMouseEvent(NULL, type, CGPointMake(x, y),
                                               kCGMouseButtonLeft);

        CGEventSetIntegerValueField(e, kCGMouseEventClickState, 1);
        post(e);
}

/* a key, or a letter of any keyboard */
static void press(CGKeyCode code, NSString *letter)
{
        for (int down = 1; down >= 0; --down) {
                CGEventRef e = CGEventCreateKeyboardEvent(NULL, code, down);
                unichar units[2];

                CGEventSetFlags(e, 0);
                if (letter) {
                        [letter getCharacters:units
                                        range:NSMakeRange(0, letter.length)];
                        CGEventKeyboardSetUnicodeString(e, letter.length, units);
                }
                post(e);
        }
}

static int act(int argc, char **argv)
{
        const char *what = argv[1];
        bool moves = strcmp(what, "move") == 0;
        CGRect from, to;
        CGFloat x, y;

        if (strcmp(what, "type") == 0) {
                NSString *text = @(argv[2]);

                for (NSUInteger i = 0; i < text.length; ++i)
                        press(0, [text substringWithRange:NSMakeRange(i, 1)]);
                return 0;
        }
        if (strcmp(what, "key") == 0) {
                press(strcmp(argv[2], "backspace") == 0 ? 51 :
                      strcmp(argv[2], "done") == 0      ? 36 :
                                                          123,
                      nil);
                return 0;
        }
        if (argc < 5 || !find(argv[2], &from))
                return 1;
        x = from.origin.x + atoi(argv[3]);
        y = from.origin.y + atoi(argv[4]);
        mouse(kCGEventMouseMoved, x, y);
        if (strcmp(what, "tap") == 0) {
                mouse(kCGEventLeftMouseDown, x, y);
                mouse(kCGEventLeftMouseUp, x, y);
        } else if (strcmp(what, "scroll") == 0) {
                for (int i = 0; i < atoi(argv[5]); ++i)
                        post(CGEventCreateScrollWheelEvent(
                                NULL, kCGScrollEventUnitLine, 1, -3));
        } else {
                CGFloat dx = atoi(argv[5]) - atoi(argv[3]);
                CGFloat dy = atoi(argv[6]) - atoi(argv[4]);

                mouse(kCGEventLeftMouseDown, x, y);
                for (int i = 1; i <= 10; ++i)
                        mouse(kCGEventLeftMouseDragged, x + dx * i / 10,
                              y + dy * i / 10);
                usleep(2 * PAUSE);
                mouse(kCGEventLeftMouseUp, x + dx, y + dy);
                usleep(4 * PAUSE);
                if (moves && (!find(argv[2], &to) ||
                              fabs(to.origin.x - from.origin.x - dx) > 2 ||
                              fabs(to.origin.y - from.origin.y - dy) > 2)) {
                        fprintf(stderr, "it went from %g %g to %g %g\n",
                                from.origin.x, from.origin.y, to.origin.x,
                                to.origin.y);
                        return 1;
                }
        }
        return 0;
}

int main(int argc, char **argv)
{
        @autoreleasepool {
                if (argc < 3)
                        return 1;
                if (!CGPreflightPostEventAccess()) {
                        fputs("macOS does not let it use the mouse\n", stderr);
                        return 1;
                }
                return act(argc, argv);
        }
}
