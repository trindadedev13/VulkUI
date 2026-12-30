/* SPDX-License-Identifier: GPL-3.0-only */
/* Reads the last frame back from the GPU. */
#include "gpu.h"

#include <stdlib.h>
#include <string.h>

bool vulkui_gpu_take_picture(VulkUIGPU *vk, VkCommandBuffer cmd, VkImage image)
{
        VulkUIBuffer *b = &vk->pictures_taken[vk->frame];
        VkBufferImageCopy cp = {
                .imageSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 },
                .imageExtent = { vk->extent.width, vk->extent.height, 1 }
        };
        VkBufferMemoryBarrier written = {
                .sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER,
                .srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT,
                .dstAccessMask = VK_ACCESS_HOST_READ_BIT,
                .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
                .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
                .size = VK_WHOLE_SIZE
        };
        VkDeviceSize size =
                (VkDeviceSize)vk->extent.width * vk->extent.height * 4;

        if (size > b->size) {
                vulkui_gpu_destroy_buffer(vk, b);
                if (!vulkui_gpu_create_buffer(vk, b, size,
                                              VK_BUFFER_USAGE_TRANSFER_DST_BIT))
                        return false;
        }
        vulkui_gpu_image_barrier(
                vk, cmd, image, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
                VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_ACCESS_MEMORY_WRITE_BIT,
                VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_READ_BIT);
        vk->CmdCopyImageToBuffer(cmd, image,
                                 VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, b->buf,
                                 1, &cp);
        vulkui_gpu_image_barrier(vk, cmd, image,
                                 VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                                 VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
                                 VK_PIPELINE_STAGE_TRANSFER_BIT,
                                 VK_ACCESS_TRANSFER_READ_BIT,
                                 VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, 0);
        written.buffer = b->buf;
        vk->CmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT,
                               VK_PIPELINE_STAGE_HOST_BIT, 0, 0, NULL, 1,
                               &written, 0, NULL);
        vk->taken = vk->frame;
        vk->taken_extent = vk->extent;
        return true;
}

uint8_t *vulkui_capture(VulkUI *ui, uint32_t *width, uint32_t *height)
{
        VulkUIGPU *vk = ui->gpu;
        const VulkUIBuffer *b;
        size_t i, size;
        uint8_t *pixels;

        /* nothing was presented yet */
        if (!vk || !vk->capture || vk->taken_extent.width == 0)
                return NULL;
        b = &vk->pictures_taken[vk->taken];
        *width = vk->taken_extent.width;
        *height = vk->taken_extent.height;
        size = (size_t)*width * *height * 4;
        pixels = malloc(size);
        if (!pixels)
                return NULL;

        vk->DeviceWaitIdle(vk->dev);
        memcpy(pixels, b->ptr, size);
        if (vk->format.format == VK_FORMAT_B8G8R8A8_UNORM)
                for (i = 0; i < size; i += 4) {
                        uint8_t t = pixels[i];
                        pixels[i] = pixels[i + 2];
                        pixels[i + 2] = t;
                }
        return pixels;
}
