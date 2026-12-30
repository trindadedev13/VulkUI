/* SPDX-License-Identifier: GPL-3.0-only */
/* To test a program made with VulkUI without a screen. */
#ifndef VULKUI_HEADLESS_H
#define VULKUI_HEADLESS_H

#include <vulkui/vulkan.h>

/* a whole file, to be freed, or NULL */
void *headless_read_file(const char *path, size_t *size);
/* with the validation layers and vulkui_capture() on */
bool headless_attach(VulkUI *, uint32_t width, uint32_t height);
/* the same, for a window that floats: see VulkUISurface */
bool headless_attach_transparent(VulkUI *, uint32_t width, uint32_t height);
/* saves the last presented frame as PPM */
bool headless_save(VulkUI *, const char *path);

#endif
