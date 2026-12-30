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
