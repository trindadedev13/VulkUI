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

        if (!t->ds && vk->spare_count > 0)
                t->ds = vk->spare_sets[--vk->spare_count];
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

/* The frame that is being made may still be using it. */
static bool bury(VulkUIGPU *vk, VulkUITexture *t)
{
        if (!t->image)
                return true;
        if (!vulkui_grow((void **)&vk->graves, &vk->grave_cap, vk->grave_count,
                         sizeof *vk->graves))
                return vulkui_gpu_fail(vk, "malloc", 0);
        vk->graves[vk->grave_count++] =
                (VulkUIGrave){ .texture = *t, .since = vk->frame_count };
        memset(t, 0, sizeof *t);
        return true;
}

/* The fence of this frame was waited for, so the GPU only has the one before it. */
static void forget(VulkUIGPU *vk)
{
        size_t i, left = 0;

        for (i = 0; i < vk->grave_count; ++i) {
                VulkUIGrave *g = &vk->graves[i];

                if (g->since + FRAMES_IN_FLIGHT > vk->frame_count + 1) {
                        vk->graves[left++] = *g;
                        continue;
                }
                destroy(vk, &g->texture);
                if (g->texture.ds)
                        vk->spare_sets[vk->spare_count++] = g->texture.ds;
        }
        vk->grave_count = left;
}

/* The sizes of a picture and of its smaller versions, for when it is drawn small.
 * Returns how many go to the GPU; the first ones may not fit in it. */
static uint32_t plan_levels(const VulkUIPicture *p, VkBufferImageCopy *cp,
                            size_t *size)
{
        uint32_t w = p->width, h = p->height, levels = 0;

        *size = 0;
        for (;;) {
                if (w <= MAX_TEXTURE_SIZE && h <= MAX_TEXTURE_SIZE) {
                        cp[levels] = (VkBufferImageCopy){
                                .bufferOffset = *size,
                                .imageSubresource = { VK_IMAGE_ASPECT_COLOR_BIT,
                                                      levels, 0, 1 },
                                .imageExtent = { w, h, 1 }
                        };
                        ++levels;
                }
                *size += (size_t)w * h * 4;
                if ((w == 1 && h == 1) || levels == MAX_LEVELS ||
                    (p->flat && levels > 0))
                        return levels;
                w = vulkui_half(w);
                h = vulkui_half(h);
        }
}

static bool write_levels(VulkUIGPU *vk, const VulkUIPicture *p, uint8_t *to,
                         size_t size)
{
        uint32_t w = p->width, h = p->height;
        size_t bytes = (size_t)w * h * 4, at;
        uint8_t *pixels;

        if (size == bytes) {
                memcpy(to, p->pixels, size);
                return true;
        }
        /* not in the buffer of the GPU: that is slow to read */
        pixels = malloc(size);
        if (!pixels)
                return vulkui_gpu_fail(vk, "malloc", 0);
        memcpy(pixels, p->pixels, bytes);
        for (at = 0; at + bytes < size;) {
                vulkui_shrink(pixels + at, w, h, pixels + at + bytes);
                at += bytes;
                w = vulkui_half(w);
                h = vulkui_half(h);
                bytes = (size_t)w * h * 4;
        }
        memcpy(to, pixels, size);
        free(pixels);
        return true;
}

static bool update_picture(VulkUIGPU *vk, VkCommandBuffer cmd, VulkUITexture *t,
                           const VulkUIPicture *p, size_t at)
{
        VulkUIBuffer *b = &vk->pixels[vk->frame];
        VkBufferImageCopy cp[MAX_LEVELS + 1];
        size_t size;
        uint32_t levels = plan_levels(p, cp, &size), i;
        VkExtent3D first = cp[0].imageExtent;
        /* the next frame of a video */
        bool same = t->image && t->flat && p->flat && t->width == first.width &&
                    t->height == first.height;

        if (!same) {
                if (!bury(vk, t))
                        return false;
                t->width = first.width;
                t->height = first.height;
                t->flat = p->flat;
                if (!create_image(vk, t, VK_FORMAT_R8G8B8A8_UNORM, levels, 0) ||
                    !create_set(vk, t))
                        return false;
        }
        if (!write_levels(vk, p, (uint8_t *)b->ptr + at, size))
                return false;
        for (i = 0; i < levels; ++i)
                cp[i].bufferOffset += at;
        before_copy(vk, cmd, t->image, !same);
        vk->CmdCopyBufferToImage(cmd, b->buf, t->image,
                                 VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, levels,
                                 cp);
        after_copy(vk, cmd, t->image);
        t->revision = p->revision;
        return true;
}

bool vulkui_gpu_update_textures(VulkUIGPU *vk, VkCommandBuffer cmd,
                                const VulkUI *ui)
{
        VulkUIBuffer *b = &vk->pixels[vk->frame];
        VkBufferImageCopy cp[MAX_LEVELS + 1];
        size_t all = 0, size;
        int i;

        forget(vk);
        if (vk->atlas.width != ui->atlas.width ||
            vk->atlas.height != ui->atlas.height) {
                vk->DeviceWaitIdle(vk->dev);
                if (!create_atlas(vk, &ui->atlas))
                        return false;
        }
        for (i = 0; i < MAX_PICTURES; ++i) {
                const VulkUIPicture *p = &ui->pictures[i];

                if (p->pixels && p->revision != vk->pictures[i].revision) {
                        plan_levels(p, cp, &size);
                        all += size;
                }
        }
        if (all > b->size) {
                vulkui_gpu_destroy_buffer(vk, b);
                if (!vulkui_gpu_create_buffer(vk, b, all,
                                              VK_BUFFER_USAGE_TRANSFER_SRC_BIT))
                        return false;
        }
        for (i = 0, all = 0; i < MAX_PICTURES; ++i) {
                VulkUITexture *t = &vk->pictures[i];
                const VulkUIPicture *p = &ui->pictures[i];

                if (t->revision == p->revision)
                        continue;
                if (!p->pixels) {
                        if (!bury(vk, t))
                                return false;
                        continue;
                }
                plan_levels(p, cp, &size);
                if (!update_picture(vk, cmd, t, p, all))
                        return false;
                all += size;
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
                                      2 * MAX_PICTURES + 2 };
        VkDescriptorPoolCreateInfo pi = {
                .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
                .maxSets = 2 * MAX_PICTURES + 2,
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
        size_t j;
        int i;

        for (j = 0; j < vk->grave_count; ++j)
                destroy(vk, &vk->graves[j].texture);
        free(vk->graves);
        vk->graves = NULL;
        vk->grave_count = vk->grave_cap = 0;
        vk->spare_count = 0;
        destroy(vk, &vk->atlas);
        destroy(vk, &vk->backdrop);
        for (i = 0; i < MAX_PICTURES; ++i)
                destroy(vk, &vk->pictures[i]);
        vk->DestroyDescriptorPool(vk->dev, vk->dpool, NULL);
        vk->DestroySampler(vk->dev, vk->sampler, NULL);
}
