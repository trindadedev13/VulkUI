/* SPDX-License-Identifier: GPL-3.0-only */
/* The images of the program. A copy stays here, so that they survive when the
 * window goes away and the GPU loses them. */
#include <stdlib.h>
#include <string.h>

#include "internal.h"

VulkUIImage vulkui_image_create(VulkUI *ui, const void *rgba, uint32_t width,
                                uint32_t height)
{
        size_t size = (size_t)width * height * 4;
        VulkUIPicture *p;
        VulkUIImage i;

        if (size == 0)
                return 0;
        for (i = 0; i < MAX_PICTURES && ui->pictures[i].pixels; ++i)
                ;
        if (i == MAX_PICTURES)
                return 0;
        p = &ui->pictures[i];
        p->pixels = malloc(size);
        if (!p->pixels)
                return 0;
        memcpy(p->pixels, rgba, size);
        p->width = width;
        p->height = height;
        p->revision = ++ui->picture_revision;
        return i + 1;
}

VulkUIImage vulkui_image_update(VulkUI *ui, VulkUIImage image, const void *rgba,
                                uint32_t width, uint32_t height)
{
        size_t size = (size_t)width * height * 4;
        VulkUIPicture *p;
        uint8_t *pixels;

        if (image == 0) {
                image = vulkui_image_create(ui, rgba, width, height);
                if (image != 0)
                        ui->pictures[image - 1].flat = true;
                return image;
        }
        if (image > MAX_PICTURES || size == 0)
                return 0;
        p = &ui->pictures[image - 1];
        if (p->width != width || p->height != height || !p->pixels) {
                pixels = realloc(p->pixels, size);
                if (!pixels)
                        return 0;
                p->pixels = pixels;
                p->width = width;
                p->height = height;
        }
        memcpy(p->pixels, rgba, size);
        p->flat = true;
        p->revision = ++ui->picture_revision;
        return image;
}

void vulkui_image_destroy(VulkUI *ui, VulkUIImage image)
{
        VulkUIPicture *p;

        if (image == 0 || image > MAX_PICTURES)
                return;
        p = &ui->pictures[image - 1];
        free(p->pixels);
        memset(p, 0, sizeof *p);
}

bool vulkui_image_size(const VulkUI *ui, VulkUIImage image, uint32_t *width,
                       uint32_t *height)
{
        const VulkUIPicture *p;

        if (image == 0 || image > MAX_PICTURES)
                return false;
        p = &ui->pictures[image - 1];
        *width = p->width;
        *height = p->height;
        return p->pixels != NULL;
}

void vulkui_images_free(VulkUI *ui)
{
        VulkUIImage i;

        for (i = 1; i <= MAX_PICTURES; ++i)
                vulkui_image_destroy(ui, i);
}

/* ---- for the renderers ---- */

uint32_t vulkui_half(uint32_t size)
{
        return size > 1 ? size / 2 : 1;
}

/* The pixels that are not seen do not count for the color. */
void vulkui_shrink(const uint8_t *from, uint32_t w, uint32_t h, uint8_t *to)
{
        uint32_t x, y, c, k;

        for (y = 0; y < vulkui_half(h); ++y)
                for (x = 0; x < vulkui_half(w); ++x, to += 4) {
                        uint32_t sum[4] = { 0 };

                        for (k = 0; k < 4; ++k) {
                                uint32_t px = x * 2 + (k & 1 && w > 1);
                                uint32_t py = y * 2 + (k & 2 && h > 1);
                                const uint8_t *p =
                                        from + ((size_t)py * w + px) * 4;

                                for (c = 0; c < 3; ++c)
                                        sum[c] += (uint32_t)p[c] * p[3];
                                sum[3] += p[3];
                        }
                        for (c = 0; c < 3; ++c)
                                to[c] = (uint8_t)(sum[3] ? (sum[c] +
                                                            sum[3] / 2) /
                                                                   sum[3] :
                                                           0);
                        to[3] = (uint8_t)((sum[3] + 2) / 4);
                }
}
