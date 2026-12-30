/* SPDX-License-Identifier: GPL-3.0-only */
/* Connects a VulkUI to a Vulkan surface. libvulkan is loaded at runtime:
 * there is no need to link it, only to have its headers. */
#ifndef VULKUI_VULKAN_H
#define VULKUI_VULKAN_H

#include <vulkan/vulkan.h>

#include <vulkui/vulkui.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct VulkUISurface {
        /* instance extension that it needs, for example
         * VK_KHR_ANDROID_SURFACE_EXTENSION_NAME */
        const char *extension;
        VkResult (*create)(VkInstance, PFN_vkGetInstanceProcAddr, void *arg,
                           VkSurfaceKHR *);
        void *arg; /* for create */
        /* NULL: looks for the libvulkan of the system */
        PFN_vkGetInstanceProcAddr loader;
        /* only used if the surface does not know its size, or if sized */
        uint32_t width, height;
        bool sized; /* what the surface says does not matter: it stretches */
        /* what is not drawn shows what is behind, instead of the background of
         * the theme; the surface gets premultiplied alpha */
        bool transparent;
        bool validate; /* turns the validation layers on */
        bool capture; /* allows vulkui_capture() */
} VulkUISurface;

/* Creates the device and everything else. On failure the ui stays detached. */
bool vulkui_attach(VulkUI *, const VulkUISurface *);
/* Before the surface goes away. Does nothing if it is not attached. */
void vulkui_detach(VulkUI *);
bool vulkui_is_attached(const VulkUI *);

/* size of the surface, for VulkUIFrame */
void vulkui_surface_size(const VulkUI *, uint32_t *width, uint32_t *height);
/* The surface may have another size now. Both 0: keeps the ones it was told
 * when attached. */
void vulkui_surface_changed(VulkUI *, uint32_t width, uint32_t height);

typedef enum VulkUIResult {
        VULKUI_OK,
        VULKUI_RETRY, /* the size may have changed: make the frame again */
        VULKUI_FAILED /* detach and attach again */
} VulkUIResult;

/* Shows the last frame. */
VulkUIResult vulkui_present(VulkUI *);

/* RGBA pixels of the last presented frame, or NULL; free() them. */
uint8_t *vulkui_capture(VulkUI *, uint32_t *width, uint32_t *height);

#ifdef __cplusplus
}
#endif

#endif
