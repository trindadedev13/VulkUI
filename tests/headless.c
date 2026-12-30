/* SPDX-License-Identifier: GPL-3.0-only */
#include "headless.h"

#include <stdio.h>
#include <stdlib.h>

void *headless_read_file(const char *path, size_t *size)
{
        FILE *f = fopen(path, "rb");
        void *data = NULL;
        long n;

        if (!f)
                return NULL;
        if (fseek(f, 0, SEEK_END) == 0 && (n = ftell(f)) > 0 &&
            fseek(f, 0, SEEK_SET) == 0 && (data = malloc((size_t)n)) != NULL) {
                *size = (size_t)n;
                if (fread(data, 1, *size, f) != *size) {
                        free(data);
                        data = NULL;
                }
        }
        fclose(f);
        return data;
}

static VkResult create(VkInstance instance, PFN_vkGetInstanceProcAddr get,
                       void *arg, VkSurfaceKHR *surface)
{
        VkHeadlessSurfaceCreateInfoEXT info = {
                .sType = VK_STRUCTURE_TYPE_HEADLESS_SURFACE_CREATE_INFO_EXT
        };

        (void)arg;
        return ((PFN_vkCreateHeadlessSurfaceEXT)get(
                instance, "vkCreateHeadlessSurfaceEXT"))(instance, &info, NULL,
                                                         surface);
}

static bool attach(VulkUI *ui, uint32_t width, uint32_t height,
                   bool transparent)
{
        VulkUISurface surface = {
                .extension = VK_EXT_HEADLESS_SURFACE_EXTENSION_NAME,
                .create = create,
                .width = width,
                .height = height,
                .sized = transparent,
                .transparent = transparent,
                .validate = true,
                .capture = true
        };

        return vulkui_attach(ui, &surface);
}

bool headless_attach(VulkUI *ui, uint32_t width, uint32_t height)
{
        return attach(ui, width, height, false);
}

bool headless_attach_transparent(VulkUI *ui, uint32_t width, uint32_t height)
{
        return attach(ui, width, height, true);
}

bool headless_save(VulkUI *ui, const char *path)
{
        uint32_t w, h, i;
        uint8_t *pixels = vulkui_capture(ui, &w, &h);
        FILE *f = pixels ? fopen(path, "wb") : NULL;

        if (f) {
                fprintf(f, "P6\n%u %u\n255\n", w, h);
                for (i = 0; i < w * h; ++i)
                        fwrite(pixels + i * 4, 1, 3, f);
                fclose(f);
        }
        free(pixels);
        return f != NULL;
}
