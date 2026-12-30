/* SPDX-License-Identifier: GPL-3.0-only */
/* Copies what is behind the glasses, between two parts of a frame, and makes
 * smaller versions of it, that are a blur which costs very little. */
#include "gpu.h"

#include <math.h>

/* of a single level */
static VkImageMemoryBarrier change(VkImage image, uint32_t level,
                                   VkImageLayout from, VkImageLayout to,
                                   VkAccessFlags src, VkAccessFlags dst)
{
        VkImageMemoryBarrier b = {
                .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
                .srcAccessMask = src,
                .dstAccessMask = dst,
                .oldLayout = from,
                .newLayout = to,
                .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
                .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
                .image = image,
                .subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, level, 1, 0,
                                      1 }
        };

        return b;
}

static int32_t least(int32_t a, uint32_t b)
{
        return a < (int32_t)b ? a : (int32_t)b;
}

void vulkui_gpu_copy_backdrop(VulkUIGPU *vk, VkCommandBuffer cmd, VkImage from,
                              VulkUIRect part)
{
        VulkUITexture *t = &vk->backdrop;
        VkImageMemoryBarrier b[BACKDROP_LEVELS];
        uint32_t w = t->width, h = t->height, n = vk->backdrop_levels, i;
        int32_t x0 = least((int32_t)part.x, w), y0 = least((int32_t)part.y, h);
        int32_t x1 = least((int32_t)(part.x + part.w), w);
        int32_t y1 = least((int32_t)(part.y + part.h), h);
        VkImageCopy cp = {
                .srcSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 },
                .srcOffset = { x0, y0, 0 },
                .dstSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 },
                .dstOffset = { x0, y0, 0 },
                .extent = { (uint32_t)(x1 - x0), (uint32_t)(y1 - y0), 1 }
        };

        if (x1 <= x0 || y1 <= y0)
                return;
        vulkui_gpu_image_barrier(
                vk, cmd, t->image,
                t->revision ? VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL :
                              VK_IMAGE_LAYOUT_UNDEFINED,
                VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0,
                VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_WRITE_BIT);
        t->revision = 1;
        vk->CmdCopyImage(cmd, from, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                         t->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1,
                         &cp);
        for (i = 1; i < n; ++i) {
                uint32_t sw = w, sh = h;
                VkImageBlit blit = {
                        .srcSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, i - 1, 0,
                                            1 },
                        .srcOffsets = { { x0, y0, 0 }, { x1, y1, 1 } },
                        .dstSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, i, 0, 1 }
                };

                w = vulkui_half(w);
                h = vulkui_half(h);
                /* the sides that end before the image are always even */
                x0 = least(x0 / 2, w);
                y0 = least(y0 / 2, h);
                x1 = x1 == (int32_t)sw ? (int32_t)w : least(x1 / 2, w);
                y1 = y1 == (int32_t)sh ? (int32_t)h : least(y1 / 2, h);
                b[0] = change(t->image, i - 1,
                              VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                              VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                              VK_ACCESS_TRANSFER_WRITE_BIT,
                              VK_ACCESS_TRANSFER_READ_BIT);
                vk->CmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT,
                                       VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0,
                                       NULL, 0, NULL, 1, b);
                if (x1 <= x0 || y1 <= y0)
                        continue; /* a line at the very end of the screen */
                blit.dstOffsets[0] = (VkOffset3D){ x0, y0, 0 };
                blit.dstOffsets[1] = (VkOffset3D){ x1, y1, 1 };
                vk->CmdBlitImage(cmd, t->image,
                                 VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, t->image,
                                 VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &blit,
                                 VK_FILTER_LINEAR);
        }
        for (i = 0; i < n; ++i)
                b[i] = change(t->image, i,
                              i + 1 < n ? VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL :
                                          VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                              VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                              VK_ACCESS_TRANSFER_WRITE_BIT,
                              VK_ACCESS_SHADER_READ_BIT);
        vk->CmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT,
                               VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0,
                               NULL, 0, NULL, n, b);
}
