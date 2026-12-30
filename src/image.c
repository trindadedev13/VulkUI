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
