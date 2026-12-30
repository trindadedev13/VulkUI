/* SPDX-License-Identifier: GPL-3.0-only */
/* Reads the last frame back from the GPU. */
#include "gpu.h"

#include <stdlib.h>
#include <string.h>

uint8_t *vulkui_capture(VulkUI *ui, uint32_t *width, uint32_t *height)
{
        VulkUIGPU *vk = ui->gpu;
        VulkUIBuffer b = { 0 };
        VkBufferImageCopy cp = {
                .imageSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 },
                .imageExtent = { .depth = 1 }
        };
        size_t i, size;
        VkCommandBuffer cmd;
        uint8_t *pixels = NULL;

        if (!vk || !vk->capture)
                return NULL;
        cp.imageExtent.width = vk->extent.width;
        cp.imageExtent.height = vk->extent.height;
        size = (size_t)vk->extent.width * vk->extent.height * 4;
        cmd = vk->cmds[vk->frame];

        vk->DeviceWaitIdle(vk->dev);
        if (vulkui_gpu_create_buffer(vk, &b, size,
                                     VK_BUFFER_USAGE_TRANSFER_DST_BIT) &&
            vulkui_gpu_begin(vk, cmd)) {
                vulkui_gpu_image_barrier(vk, cmd, vk->images[vk->last_image],
                                         VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
                                         VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                                         VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
                                         VK_ACCESS_MEMORY_WRITE_BIT,
                                         VK_PIPELINE_STAGE_TRANSFER_BIT,
                                         VK_ACCESS_TRANSFER_READ_BIT);
                vk->CmdCopyImageToBuffer(cmd, vk->images[vk->last_image],
                                         VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                                         b.buf, 1, &cp);
                vulkui_gpu_image_barrier(vk, cmd, vk->images[vk->last_image],
                                         VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                                         VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
                                         VK_PIPELINE_STAGE_TRANSFER_BIT,
                                         VK_ACCESS_TRANSFER_READ_BIT,
                                         VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,
                                         0);
                if (vulkui_gpu_submit_and_wait(vk, cmd) &&
                    (pixels = malloc(size)) != NULL) {
                        memcpy(pixels, b.ptr, size);
                        if (vk->format.format == VK_FORMAT_B8G8R8A8_UNORM)
                                for (i = 0; i < size; i += 4) {
                                        uint8_t t = pixels[i];
                                        pixels[i] = pixels[i + 2];
                                        pixels[i + 2] = t;
                                }
                }
        }
        vulkui_gpu_destroy_buffer(vk, &b);
        *width = vk->extent.width;
        *height = vk->extent.height;
        return pixels;
}
