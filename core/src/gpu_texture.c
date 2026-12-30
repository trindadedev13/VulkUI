/* SPDX-License-Identifier: GPL-3.0-only */
/* The glyph atlas and the images of the program, with a descriptor set each. */
#include "gpu.h"

#include <stdlib.h>
#include <string.h>

/* usage: besides being written and read */
static bool create_image(VulkUIGPU *vk, VulkUITexture *t, VkFormat format,
                         uint32_t levels, VkImageUsageFlags usage)
{
        VkImageCreateInfo info = { .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
                                   .imageType = VK_IMAGE_TYPE_2D,
                                   .format = format,
                                   .extent = { t->width, t->height, 1 },
                                   .mipLevels = levels,
                                   .arrayLayers = 1,
                                   .samples = VK_SAMPLE_COUNT_1_BIT,
                                   .tiling = VK_IMAGE_TILING_OPTIMAL,
                                   .usage = usage | VK_IMAGE_USAGE_SAMPLED_BIT |
                                            VK_IMAGE_USAGE_TRANSFER_DST_BIT };
        VkMemoryRequirements req;
        VkMemoryAllocateInfo alloc = {
                .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO
        };
        int type;

        VK_TRY(vk->CreateImage(vk->dev, &info, NULL, &t->image),
               "vkCreateImage");
        vk->GetImageMemoryRequirements(vk->dev, t->image, &req);
        type = vulkui_gpu_memory_type(vk, req.memoryTypeBits,
                                      VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        if (type < 0)
                type = vulkui_gpu_memory_type(vk, req.memoryTypeBits, 0);
        alloc.allocationSize = req.size;
        alloc.memoryTypeIndex = (uint32_t)type;
        VK_TRY(vk->AllocateMemory(vk->dev, &alloc, NULL, &t->mem),
               "vkAllocateMemory");
        VK_TRY(vk->BindImageMemory(vk->dev, t->image, t->mem, 0),
               "vkBindImageMemory");
        t->view = vulkui_gpu_create_view(vk, t->image, format);
        if (!t->view)
                return vulkui_gpu_fail(vk, "vkCreateImageView", 0);
        return true;
}

static bool create_set(VulkUIGPU *vk, VulkUITexture *t)
{
        VkDescriptorSetAllocateInfo info = {
                .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
                .descriptorPool = vk->dpool,
                .descriptorSetCount = 1,
                .pSetLayouts = &vk->dsl
        };
        VkDescriptorImageInfo image = {
                .sampler = vk->sampler,
                .imageView = t->view,
                .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
        };
        VkWriteDescriptorSet w = {
                .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
                .descriptorCount = 1,
                .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                .pImageInfo = &image
        };

        if (!t->ds)
                VK_TRY(vk->AllocateDescriptorSets(vk->dev, &info, &t->ds),
                       "vkAllocateDescriptorSets");
        w.dstSet = t->ds;
        vk->UpdateDescriptorSets(vk->dev, 1, &w, 0, NULL);
        return true;
}

static void destroy(VulkUIGPU *vk, VulkUITexture *t)
{
        VkDescriptorSet ds = t->ds;

        vk->DestroyImageView(vk->dev, t->view, NULL);
        vk->DestroyImage(vk->dev, t->image, NULL);
        vk->FreeMemory(vk->dev, t->mem, NULL);
        memset(t, 0, sizeof *t);
        t->ds = ds;
}

/* The image becomes ready to be written, or to be read. new_one: what was there
 * is lost. */
static void before_copy(VulkUIGPU *vk, VkCommandBuffer cmd, VkImage image,
                        bool new_one)
{
        vulkui_gpu_image_barrier(
                vk, cmd, image,
                new_one ? VK_IMAGE_LAYOUT_UNDEFINED :
                          VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                new_one ? VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT :
                          VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                new_one ? 0 : VK_ACCESS_SHADER_READ_BIT,
                VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_WRITE_BIT);
}

static void after_copy(VulkUIGPU *vk, VkCommandBuffer cmd, VkImage image)
{
        vulkui_gpu_image_barrier(vk, cmd, image,
                                 VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                                 VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                                 VK_PIPELINE_STAGE_TRANSFER_BIT,
                                 VK_ACCESS_TRANSFER_WRITE_BIT,
                                 VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                                 VK_ACCESS_SHADER_READ_BIT);
}

/* ---- the atlas ---- */

static bool create_atlas(VulkUIGPU *vk, const VulkUIAtlas *a)
{
        destroy(vk, &vk->atlas);
        vk->atlas.width = a->width;
        vk->atlas.height = a->height;
        return create_image(vk, &vk->atlas, VK_FORMAT_R8_UNORM, 1, 0) &&
               create_set(vk, &vk->atlas);
}

bool vulkui_gpu_update_atlas(VulkUIGPU *vk, VkCommandBuffer cmd, VulkUIAtlas *a)
{
        VulkUIBuffer *b = &vk->glyphs[vk->frame];
        bool new_one = vk->atlas.revision == 0;
        uint32_t top = new_one ? 0 : a->dirty_top;
        uint32_t bottom = new_one ? a->height : a->dirty_bottom;
        VkBufferImageCopy cp = {
                .imageSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 },
                .imageOffset = { 0, (int32_t)top, 0 },
                .imageExtent = { a->width, 0, 1 }
        };
        VkDeviceSize size;

        if (bottom <= top)
                return true;
        cp.imageExtent.height = bottom - top;
        size = (VkDeviceSize)a->width * (bottom - top);
        if (size > b->size) {
                vulkui_gpu_destroy_buffer(vk, b);
                if (!vulkui_gpu_create_buffer(vk, b, size,
                                              VK_BUFFER_USAGE_TRANSFER_SRC_BIT))
                        return false;
        }
        memcpy(b->ptr, a->pixels + (size_t)a->width * top, size);
        before_copy(vk, cmd, vk->atlas.image, new_one);
        vk->CmdCopyBufferToImage(cmd, b->buf, vk->atlas.image,
                                 VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &cp);
        after_copy(vk, cmd, vk->atlas.image);
        vk->atlas.revision = 1;
        a->dirty_top = a->dirty_bottom = 0;
        return true;
}

/* ---- images ---- */

/* smaller versions of the image, for when it is drawn small */
static bool create_picture(VulkUIGPU *vk, VulkUITexture *t,
                           const VulkUIPicture *p)
{
        VkCommandBuffer cmd = vk->cmds[vk->frame];
        VkBufferImageCopy cp[MAX_LEVELS] = { { 0 } };
        VulkUIBuffer staging = { 0 };
        uint32_t w = p->width, h = p->height, levels = 0;
        /* all the levels after the first one take a third of it, or a bit more
         * if they are thin */
        size_t size = ((size_t)w * h + 2 * ((size_t)w + h)) * 8, at = 0;
        uint8_t *pixels = malloc(size), *level = pixels;
        bool ok;

        if (!pixels)
                return vulkui_gpu_fail(vk, "malloc", 0);
        memcpy(pixels, p->pixels, (size_t)w * h * 4);
        for (;;) {
                size_t bytes = (size_t)w * h * 4;

                if (w <= MAX_TEXTURE_SIZE && h <= MAX_TEXTURE_SIZE) {
                        if (levels == 0) {
                                t->width = w;
                                t->height = h;
                        }
                        cp[levels].bufferOffset = at;
                        cp[levels].imageSubresource.aspectMask =
                                VK_IMAGE_ASPECT_COLOR_BIT;
                        cp[levels].imageSubresource.mipLevel = levels;
                        cp[levels].imageSubresource.layerCount = 1;
                        cp[levels].imageExtent.width = w;
                        cp[levels].imageExtent.height = h;
                        cp[levels].imageExtent.depth = 1;
                        ++levels;
                }
                if ((w == 1 && h == 1) || levels == MAX_LEVELS)
                        break;
                vulkui_shrink(level, w, h, level + bytes);
                level += bytes;
                at += bytes;
                w = vulkui_half(w);
                h = vulkui_half(h);
        }
        size = at + (size_t)w * h * 4;
        ok = create_image(vk, t, VK_FORMAT_R8G8B8A8_UNORM, levels, 0) &&
             create_set(vk, t) &&
             vulkui_gpu_create_buffer(vk, &staging, size,
                                      VK_BUFFER_USAGE_TRANSFER_SRC_BIT) &&
             vulkui_gpu_begin(vk, cmd);
        if (ok) {
                memcpy(staging.ptr, pixels, size);
                before_copy(vk, cmd, t->image, true);
                vk->CmdCopyBufferToImage(cmd, staging.buf, t->image,
                                         VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                                         levels, cp);
                after_copy(vk, cmd, t->image);
                ok = vulkui_gpu_submit_and_wait(vk, cmd);
        }
        vulkui_gpu_destroy_buffer(vk, &staging);
        free(pixels);
        t->revision = p->revision;
        return ok;
}

bool vulkui_gpu_update_textures(VulkUIGPU *vk, const VulkUI *ui)
{
        bool waited = false;
        int i;

        if (vk->atlas.width != ui->atlas.width ||
            vk->atlas.height != ui->atlas.height) {
                vk->DeviceWaitIdle(vk->dev);
                waited = true;
                if (!create_atlas(vk, &ui->atlas))
                        return false;
        }
        for (i = 0; i < MAX_PICTURES; ++i) {
                VulkUITexture *t = &vk->pictures[i];
                const VulkUIPicture *p = &ui->pictures[i];

                if (t->revision == p->revision)
                        continue;
                if (!waited)
                        vk->DeviceWaitIdle(vk->dev);
                waited = true;
                destroy(vk, t);
                if (p->pixels && !create_picture(vk, t, p))
                        return false;
        }
        return true;
}

/* ---- what is behind the glasses ---- */

/* the GPU has to be idle */
bool vulkui_gpu_create_backdrop(VulkUIGPU *vk)
{
        VulkUITexture *t = &vk->backdrop;

        if (t->image && t->width == vk->extent.width &&
            t->height == vk->extent.height)
                return true;
        destroy(vk, t);
        t->width = vk->extent.width;
        t->height = vk->extent.height;
        vk->backdrop_levels = 1;
        while (vk->backdrop_levels < BACKDROP_LEVELS &&
               (t->width | t->height) >> vk->backdrop_levels)
                ++vk->backdrop_levels;
        return create_image(vk, t, vk->format.format, vk->backdrop_levels,
                            VK_IMAGE_USAGE_TRANSFER_SRC_BIT) &&
               create_set(vk, t);
}

void vulkui_gpu_destroy_backdrop(VulkUIGPU *vk)
{
        destroy(vk, &vk->backdrop);
}

/* ---- life cycle ---- */

bool vulkui_gpu_create_textures(VulkUIGPU *vk)
{
        VkSamplerCreateInfo si = {
                .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
                .magFilter = VK_FILTER_LINEAR,
                .minFilter = VK_FILTER_LINEAR,
                .mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR,
                .addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
                .addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
                .addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
                .maxLod = MAX_LEVELS
        };
        VkDescriptorPoolSize size = { VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                                      MAX_PICTURES + 2 };
        VkDescriptorPoolCreateInfo pi = {
                .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
                .maxSets = MAX_PICTURES + 2,
                .poolSizeCount = 1,
                .pPoolSizes = &size
        };

        VK_TRY(vk->CreateSampler(vk->dev, &si, NULL, &vk->sampler),
               "vkCreateSampler");
        VK_TRY(vk->CreateDescriptorPool(vk->dev, &pi, NULL, &vk->dpool),
               "vkCreateDescriptorPool");
        return true;
}

void vulkui_gpu_destroy_textures(VulkUIGPU *vk)
{
        int i;

        destroy(vk, &vk->atlas);
        destroy(vk, &vk->backdrop);
        for (i = 0; i < MAX_PICTURES; ++i)
                destroy(vk, &vk->pictures[i]);
        vk->DestroyDescriptorPool(vk->dev, vk->dpool, NULL);
        vk->DestroySampler(vk->dev, vk->sampler, NULL);
}
