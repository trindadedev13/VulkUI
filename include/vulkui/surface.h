/* SPDX-License-Identifier: GPL-3.0-only */
/* What is the same with any renderer, once there is a surface: vulkan.h or
 * webgpu.h, that include this one, give it to a VulkUI. */
#ifndef VULKUI_SURFACE_H
#define VULKUI_SURFACE_H

#include <vulkui/vulkui.h>

#ifdef __cplusplus
extern "C" {
#endif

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

#ifdef __cplusplus
}
#endif

#endif
