/* SPDX-License-Identifier: GPL-3.0-only */
/* What GLFW does not do in macOS. */
#import <Cocoa/Cocoa.h>
#import <QuartzCore/CAMetalLayer.h>

#include "desktop.h"

#define GLFW_EXPOSE_NATIVE_COCOA
#include <GLFW/glfw3native.h>

/* GLFW makes the window transparent, but not the layer that it gives to Vulkan,
 * where what is not drawn would be black. */
void vulkui_macos_clear_layer(GLFWwindow *window)
{
        NSWindow *w = glfwGetCocoaWindow(window);

        w.contentView.layer.opaque = NO;
}

/* ---- the blur ---- */

/* the user may turn it off in the settings */
bool vulkui_desktop_can_blur(void)
{
        return !NSWorkspace.sharedWorkspace
                        .accessibilityDisplayShouldReduceTransparency;
}

static NSVisualEffectView *effect_under(NSView *content)
{
        for (NSView *v in content.superview.subviews)
                if (v != content &&
                    [v.identifier isEqualToString:@"vulkui-blur"])
                        return (NSVisualEffectView *)v;
        return nil;
}

/* white in the corners that it has, and stretched */
static NSImage *mask_of(CGFloat corner)
{
        CGFloat side = 2 * corner + 1;
        NSImage *mask = [NSImage
                 imageWithSize:NSMakeSize(side, side)
                       flipped:NO
                drawingHandler:^BOOL(NSRect r) {
                        [NSColor.blackColor set];
                        [[NSBezierPath bezierPathWithRoundedRect:r
                                                         xRadius:corner
                                                         yRadius:corner] fill];
                        return YES;
                }];

        mask.capInsets = NSEdgeInsetsMake(corner, corner, corner, corner);
        mask.resizingMode = NSImageResizingModeStretch;
        return mask;
}

/* A view behind the one of GLFW. How much it blurs is up to macOS. */
bool vulkui_desktop_blur(GLFWwindow *window, const VulkUIBlur *b)
{
        NSView *content = ((NSWindow *)glfwGetCocoaWindow(window)).contentView;
        NSVisualEffectView *effect = effect_under(content);

        if (b->radius <= 0) {
                [effect removeFromSuperview];
                return false;
        }
        if (!content.superview)
                return false;
        if (!effect) {
                effect = [[NSVisualEffectView alloc]
                        initWithFrame:content.frame];
                effect.identifier = @"vulkui-blur";
                effect.blendingMode = NSVisualEffectBlendingModeBehindWindow;
                effect.state = NSVisualEffectStateActive; /* without focus too */
                effect.material = NSVisualEffectMaterialHUDWindow;
                effect.autoresizingMask = NSViewWidthSizable |
                                          NSViewHeightSizable;
                [content.superview addSubview:effect
                                   positioned:NSWindowBelow
                                   relativeTo:content];
        }
        effect.frame = content.frame;
        effect.appearance = [NSAppearance
                appearanceNamed:b->dark ? NSAppearanceNameDarkAqua :
                                          NSAppearanceNameAqua];
        effect.maskImage = b->corner > 0 ? mask_of(b->corner) : nil;
        return true;
}
