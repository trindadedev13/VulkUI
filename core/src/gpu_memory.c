/* SPDX-License-Identifier: GPL-3.0-only */
#include "gpu.h"

#include <string.h>

int vulkui_gpu_memory_type(VulkUIGPU *vk, uint32_t bits,
                           VkMemoryPropertyFlags wanted)
{
        uint32_t i;
        for (i = 0; i < vk->mem.memoryTypeCount; ++i)
                if ((bits & (1u << i)) &&
                    (vk->mem.memoryTypes[i].propertyFlags & wanted) == wanted)
                        return (int)i;
        return -1;
}

bool vulkui_gpu_create_buffer(VulkUIGPU *vk, VulkUIBuffer *b, VkDeviceSize size,
                              VkBufferUsageFlags usage)
{
        VkBufferCreateInfo bi = { .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
                                  .size = size,
                                  .usage = usage };
        VkMemoryRequirements req;
        VkMemoryAllocateInfo alloc = {
                .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO
        };

        VK_TRY(vk->CreateBuffer(vk->dev, &bi, NULL, &b->buf), "vkCreateBuffer");
        vk->GetBufferMemoryRequirements(vk->dev, b->buf, &req);
        alloc.allocationSize = req.size;
        /* the spec guarantees this memory type exists for buffers */
        alloc.memoryTypeIndex = (uint32_t)vulkui_gpu_memory_type(
                vk, req.memoryTypeBits,
                VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                        VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
        VK_TRY(vk->AllocateMemory(vk->dev, &alloc, NULL, &b->mem),
               "vkAllocateMemory");
        VK_TRY(vk->BindBufferMemory(vk->dev, b->buf, b->mem, 0),
               "vkBindBufferMemory");
        VK_TRY(vk->MapMemory(vk->dev, b->mem, 0, VK_WHOLE_SIZE, 0, &b->ptr),
               "vkMapMemory");
        b->size = size;
        return true;
}

void vulkui_gpu_destroy_buffer(VulkUIGPU *vk, VulkUIBuffer *b)
{
        vk->DestroyBuffer(vk->dev, b->buf, NULL);
        vk->FreeMemory(vk->dev, b->mem, NULL);
        memset(b, 0, sizeof *b);
}
