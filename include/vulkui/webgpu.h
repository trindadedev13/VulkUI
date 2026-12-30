/* SPDX-License-Identifier: GPL-3.0-only */
/* Connects a VulkUI to a WebGPU surface, instead of a Vulkan one: this is how it
 * draws in a browser. The library is built with one of the two renderers, so
 * only include the header of that one. */
#ifndef VULKUI_WEBGPU_H
#define VULKUI_WEBGPU_H

#ifdef VULKUI_VULKAN_H
#error "the library has a single renderer: vulkan.h or webgpu.h"
#endif

#include <webgpu/webgpu.h>

#include <vulkui/surface.h>

#ifdef __cplusplus
extern "C" {
#endif

/* These belong to the program, and have to last until vulkui_detach(). One
 * device can be used for any number of surfaces. */
typedef struct VulkUISurface {
        WGPUDevice device;
        WGPUSurface surface; /* not configured */
        WGPUTextureFormat format; /* one that the surface accepts, not sRGB */
        uint32_t width, height; /* pixels */
        /* what is not drawn shows what is behind, instead of the background of
         * the theme; the surface gets premultiplied alpha */
        bool transparent;
} VulkUISurface;

/* Creates everything that it needs in the device. On failure the ui stays
 * detached. */
bool vulkui_attach(VulkUI *, const VulkUISurface *);

#ifdef __cplusplus
}
#endif

#endif
