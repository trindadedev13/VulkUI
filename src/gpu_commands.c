/* SPDX-License-Identifier: GPL-3.0-only */
#include "gpu.h"

bool vulkui_gpu_create_commands(VulkUIGPU *vk)
{
        VkCommandPoolCreateInfo pi = {
                .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
                .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
                .queueFamilyIndex = vk->family
        };
        VkCommandBufferAllocateInfo alloc = {
                .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
                .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
                .commandBufferCount = FRAMES_IN_FLIGHT
        };
        VkFenceCreateInfo fi = { .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
                                 .flags = VK_FENCE_CREATE_SIGNALED_BIT };
        VkSemaphoreCreateInfo si = {
                .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO
        };
        int i;

        VK_TRY(vk->CreateCommandPool(vk->dev, &pi, NULL, &vk->cmd_pool),
               "vkCreateCommandPool");
        alloc.commandPool = vk->cmd_pool;
        VK_TRY(vk->AllocateCommandBuffers(vk->dev, &alloc, vk->cmds),
               "vkAllocateCommandBuffers");
        for (i = 0; i < FRAMES_IN_FLIGHT; ++i) {
                VK_TRY(vk->CreateFence(vk->dev, &fi, NULL, &vk->fences[i]),
                       "vkCreateFence");
                VK_TRY(vk->CreateSemaphore(vk->dev, &si, NULL,
                                           &vk->acquired[i]),
                       "vkCreateSemaphore");
        }
        return true;
}

bool vulkui_gpu_begin(VulkUIGPU *vk, VkCommandBuffer cmd)
{
        VkCommandBufferBeginInfo bi = {
                .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
                .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT
        };
        VK_TRY(vk->BeginCommandBuffer(cmd, &bi), "vkBeginCommandBuffer");
        return true;
}

/* ends the command buffer, submits it and waits for the GPU */
bool vulkui_gpu_submit_and_wait(VulkUIGPU *vk, VkCommandBuffer cmd)
{
        VkSubmitInfo si = { .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
                            .commandBufferCount = 1,
                            .pCommandBuffers = &cmd };
        VK_TRY(vk->EndCommandBuffer(cmd), "vkEndCommandBuffer");
        VK_TRY(vk->QueueSubmit(vk->queue, 1, &si, VK_NULL_HANDLE),
               "vkQueueSubmit");
        VK_TRY(vk->QueueWaitIdle(vk->queue), "vkQueueWaitIdle");
        return true;
}

void vulkui_gpu_image_barrier(VulkUIGPU *vk, VkCommandBuffer cmd, VkImage image,
                              VkImageLayout from, VkImageLayout to,
                              VkPipelineStageFlags src_stage,
                              VkAccessFlags src_access,
                              VkPipelineStageFlags dst_stage,
                              VkAccessFlags dst_access)
{
        VkImageMemoryBarrier b = {
                .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
                .srcAccessMask = src_access,
                .dstAccessMask = dst_access,
                .oldLayout = from,
                .newLayout = to,
                .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
                .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
                .image = image,
                .subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0,
                                      VK_REMAINING_MIP_LEVELS, 0, 1 }
        };
        vk->CmdPipelineBarrier(cmd, src_stage, dst_stage, 0, 0, NULL, 0, NULL,
                               1, &b);
}

VkImageView vulkui_gpu_create_view(VulkUIGPU *vk, VkImage image, VkFormat fmt)
{
        VkImageView o = VK_NULL_HANDLE;
        VkImageViewCreateInfo info = {
                .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
                .image = image,
                .viewType = VK_IMAGE_VIEW_TYPE_2D,
                .format = fmt,
                .subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0,
                                      VK_REMAINING_MIP_LEVELS, 0, 1 }
        };
        if (vk->CreateImageView(vk->dev, &info, NULL, &o) != VK_SUCCESS)
                return VK_NULL_HANDLE;
        return o;
}
