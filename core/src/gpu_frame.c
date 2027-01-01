/* SPDX-License-Identifier: GPL-3.0-only */
/* A Vulkan 1.0 2D renderer: one pipeline, another for the glasses, and one list
 * of triangles per frame. It is cut where the clip or the texture change, and
 * where a glass needs a copy of what is behind it: gpu_backdrop.c. */
#include "gpu.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

bool vulkui_gpu_fail(VulkUIGPU *vk, const char *what, VkResult r)
{
        snprintf(vk->error, sizeof((VulkUI *)0)->error, "%s failed (%d)", what,
                 (int)r);
        return false;
}

bool vulkui_attach(VulkUI *ui, const VulkUISurface *surface)
{
        VulkUIGPU *vk;

        vulkui_detach(ui);
        ui->error[0] = '\0';
        vk = ui->gpu = calloc(1, sizeof *vk);
        if (!vk) {
                strcpy(ui->error, "Out of memory");
                return false;
        }
        vk->error = ui->error;
        vk->width = surface->width;
        vk->height = surface->height;
        vk->sized = surface->sized;
        vk->transparent = surface->transparent;
        vk->capture = surface->capture;
        if (vulkui_gpu_open_device(vk, surface) &&
            vulkui_gpu_create_pipeline(vk) && vulkui_gpu_create_commands(vk) &&
            vulkui_gpu_create_textures(vk) && vulkui_gpu_create_swapchain(vk))
                return true;
        vulkui_detach(ui);
        return false;
}

void vulkui_detach(VulkUI *ui)
{
        VulkUIGPU *vk = ui->gpu;
        int i;

        if (!vk)
                return;
        /* nothing was created on the device until every function is loaded */
        if (vk->dev && vk->CmdDrawIndexed) {
                vk->DeviceWaitIdle(vk->dev);
                vulkui_gpu_destroy_images(vk);
                vk->DestroySwapchainKHR(vk->dev, vk->swapchain, NULL);
                for (i = 0; i < FRAMES_IN_FLIGHT; ++i) {
                        vulkui_gpu_destroy_buffer(vk, &vk->vertices[i]);
                        vulkui_gpu_destroy_buffer(vk, &vk->indices[i]);
                        vulkui_gpu_destroy_buffer(vk, &vk->glyphs[i]);
                        vulkui_gpu_destroy_buffer(vk, &vk->pixels[i]);
                        vulkui_gpu_destroy_buffer(vk, &vk->pictures_taken[i]);
                        vk->DestroyFence(vk->dev, vk->fences[i], NULL);
                        vk->DestroySemaphore(vk->dev, vk->acquired[i], NULL);
                }
                vk->DestroyCommandPool(vk->dev, vk->cmd_pool, NULL);
                vulkui_gpu_destroy_textures(vk);
                vk->DestroyPipeline(vk->dev, vk->pipeline, NULL);
                vk->DestroyPipeline(vk->dev, vk->glass_pipeline, NULL);
                vk->DestroyPipelineLayout(vk->dev, vk->layout, NULL);
                vk->DestroyDescriptorSetLayout(vk->dev, vk->dsl, NULL);
                for (i = 0; i < 4; ++i)
                        vk->DestroyRenderPass(
                                vk->dev, vk->render_passes[i / 2][i % 2], NULL);
                vk->DestroyDevice(vk->dev, NULL);
        }
        if (vk->surface)
                vk->DestroySurfaceKHR(vk->instance, vk->surface, NULL);
        if (vk->instance && vk->DestroyInstance)
                vk->DestroyInstance(vk->instance, NULL);
        /* libvulkan stays loaded: some drivers crash when it is not */
        free(vk);
        ui->gpu = NULL;
}

bool vulkui_is_attached(const VulkUI *ui)
{
        return ui->gpu != NULL;
}

bool vulkui_is_transparent(const VulkUI *ui)
{
        return ui->gpu && ui->gpu->transparent;
}

void vulkui_surface_size(const VulkUI *ui, uint32_t *width, uint32_t *height)
{
        *width = ui->gpu ? ui->gpu->extent.width : 0;
        *height = ui->gpu ? ui->gpu->extent.height : 0;
}

void vulkui_surface_changed(VulkUI *ui, uint32_t width, uint32_t height)
{
        if (!ui->gpu)
                return;
        ui->gpu->rebuild = true;
        if (width > 0 && height > 0) {
                ui->gpu->width = width;
                ui->gpu->height = height;
        }
}

/* copies something to a buffer that the GPU is not using */
static bool upload(VulkUIGPU *vk, VulkUIBuffer *b, const void *data,
                   VkDeviceSize size, VkBufferUsageFlags usage)
{
        if (size > b->size) {
                vulkui_gpu_destroy_buffer(vk, b);
                if (!vulkui_gpu_create_buffer(vk, b, size + size / 2, usage))
                        return false;
        }
        if (size > 0)
                memcpy(b->ptr, data, size);
        return true;
}

static VkRect2D scissor(const VulkUIGPU *vk, VulkUIRect r)
{
        float w = (float)vk->extent.width, h = (float)vk->extent.height;
        int32_t x0 = (int32_t)vulkui_clamp(floorf(r.x), 0, w);
        int32_t y0 = (int32_t)vulkui_clamp(floorf(r.y), 0, h);
        int32_t x1 = (int32_t)vulkui_clamp(ceilf(r.x + r.w), (float)x0, w);
        int32_t y1 = (int32_t)vulkui_clamp(ceilf(r.y + r.h), (float)y0, h);
        VkRect2D o = { { x0, y0 },
                       { (uint32_t)(x1 - x0), (uint32_t)(y1 - y0) } };

        return o;
}

static void set_clip(VulkUIPush *p, const VulkUIClip *c)
{
        const VulkUIRect *r = &c->round;

        p->clip_center[0] = r->x + r->w / 2;
        p->clip_center[1] = r->y + r->h / 2;
        p->clip_half[0] = r->w / 2;
        p->clip_half[1] = r->h / 2;
        memcpy(p->clip_radii, c->radii, sizeof p->clip_radii);
}

static VkDescriptorSet texture_of(const VulkUIGPU *vk, const VulkUIDraw *d,
                                  bool behind)
{
        const VulkUITexture *t = behind   ? &vk->backdrop :
                                 d->image ? &vk->pictures[d->image - 1] :
                                            &vk->atlas;

        /* it may have been destroyed after being drawn */
        return t->image ? t->ds : vk->atlas.ds;
}

/* One of the parts of the frame: the first one, or another after a copy; and
 * the last one, or another before a copy. */
static void begin_pass(VulkUIGPU *vk, VkCommandBuffer cmd, const VulkUI *ui,
                       uint32_t image, bool resumes, bool stops)
{
        VulkUIColor bg = ui->background;
        VkClearValue clear = {
                .color = { .float32 = { (float)(bg & 255) / 255.f,
                                        (float)(bg >> 8 & 255) / 255.f,
                                        (float)(bg >> 16 & 255) / 255.f, 1.f } }
        };
        static const VkClearValue nothing;
        VkRenderPassBeginInfo rp = {
                .sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
                .renderPass = vk->render_passes[resumes][stops],
                .framebuffer = vk->framebuffers[image],
                .renderArea = { .extent = vk->extent },
                .clearValueCount = 1,
                .pClearValues = vk->transparent && !ui->solid ? &nothing :
                                                                &clear
        };

        vk->CmdBeginRenderPass(cmd, &rp, VK_SUBPASS_CONTENTS_INLINE);
}

static bool copies(const VulkUIGPU *vk, const VulkUIDraw *d)
{
        return vk->readable && d->glass && d->behind.w > 0 && d->behind.h > 0;
}

/* whether there is another copy from this draw on */
static bool will_copy(const VulkUIGPU *vk, const VulkUIList *l, size_t i)
{
        while (i < l->draw_count && !copies(vk, &l->draws[i]))
                ++i;
        return i < l->draw_count;
}

static void record(VulkUIGPU *vk, VkCommandBuffer cmd, const VulkUI *ui,
                   uint32_t image)
{
        const VulkUIList *l = &ui->screen;
        VkViewport viewport = { .width = (float)vk->extent.width,
                                .height = (float)vk->extent.height,
                                .maxDepth = 1 };
        /* it goes back to 0 sometimes, not to lose precision */
        VulkUIPush push = { .scale = { 2.f / viewport.width,
                                       2.f / viewport.height },
                            .time = (float)fmod(ui->frame.time, 1000) };
        VkDescriptorSet bound = VK_NULL_HANDLE;
        VkPipeline used = VK_NULL_HANDLE;
        VkDeviceSize zero = 0;
        bool stops = will_copy(vk, l, 0);
        size_t i;

        begin_pass(vk, cmd, ui, image, false, stops);
        if (l->index_count == 0) {
                vk->CmdEndRenderPass(cmd);
                return;
        }
        vk->CmdSetViewport(cmd, 0, 1, &viewport);
        vk->CmdBindVertexBuffers(cmd, 0, 1, &vk->vertices[vk->frame].buf,
                                 &zero);
        vk->CmdBindIndexBuffer(cmd, vk->indices[vk->frame].buf, 0,
                               VK_INDEX_TYPE_UINT32);
        for (i = 0; i < l->draw_count; ++i) {
                const VulkUIDraw *d = &l->draws[i];
                VkRect2D area = scissor(vk, d->clip.rect);
                bool behind = d->glass && vk->readable && vk->backdrop.image;
                VkDescriptorSet set = texture_of(vk, d, behind);
                VkPipeline pipeline = d->glass ? vk->glass_pipeline :
                                                 vk->pipeline;

                if (copies(vk, d)) {
                        vk->CmdEndRenderPass(cmd);
                        vulkui_gpu_copy_backdrop(vk, cmd, vk->images[image],
                                                 d->behind);
                        stops = will_copy(vk, l, i + 1);
                        begin_pass(vk, cmd, ui, image, true, stops);
                }
                /* without a pipeline it is a glass out of the screen */
                if (d->count == 0 || area.extent.width == 0 ||
                    area.extent.height == 0 || !pipeline)
                        continue;
                if (pipeline != used)
                        vk->CmdBindPipeline(
                                cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
                used = pipeline;
                if (set != bound)
                        vk->CmdBindDescriptorSets(
                                cmd, VK_PIPELINE_BIND_POINT_GRAPHICS,
                                vk->layout, 0, 1, &set, 0, NULL);
                bound = set;
                set_clip(&push, &d->clip);
                push.backdrop = behind ? 1 - d->dim : 0;
                if (d->glass)
                        push.lens = d->lens;
                vk->CmdPushConstants(cmd, vk->layout, VULKUI_PUSH_STAGES, 0,
                                     d->glass ? sizeof push :
                                                offsetof(VulkUIPush, lens),
                                     &push);
                vk->CmdSetScissor(cmd, 0, 1, &area);
                vk->CmdDrawIndexed(cmd, d->count, 1, d->first, 0, 0);
        }
        vk->CmdEndRenderPass(cmd);
}

static VulkUIResult rebuild(VulkUIGPU *vk)
{
        return vulkui_gpu_create_swapchain(vk) ? VULKUI_RETRY : VULKUI_FAILED;
}

static VulkUIResult fail(VulkUIGPU *vk, const char *what, VkResult r)
{
        vulkui_gpu_fail(vk, what, r);
        return VULKUI_FAILED;
}

static bool submit(VulkUIGPU *vk, VulkUI *ui, uint32_t image)
{
        const VulkUIList *l = &ui->screen;
        VkCommandBuffer cmd = vk->cmds[vk->frame];
        VkPipelineStageFlags wait_stage =
                VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        VkSubmitInfo si = { .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
                            .waitSemaphoreCount = 1,
                            .pWaitSemaphores = &vk->acquired[vk->frame],
                            .pWaitDstStageMask = &wait_stage,
                            .commandBufferCount = 1,
                            .pCommandBuffers = &cmd,
                            .signalSemaphoreCount = 1,
                            .pSignalSemaphores = &vk->rendered[image] };

        if (!upload(vk, &vk->vertices[vk->frame], l->vertices,
                    l->vertex_count * sizeof *l->vertices,
                    VK_BUFFER_USAGE_VERTEX_BUFFER_BIT) ||
            !upload(vk, &vk->indices[vk->frame], l->indices,
                    l->index_count * sizeof *l->indices,
                    VK_BUFFER_USAGE_INDEX_BUFFER_BIT) ||
            !vulkui_gpu_begin(vk, cmd) ||
            !vulkui_gpu_update_textures(vk, cmd, ui) ||
            !vulkui_gpu_update_atlas(vk, cmd, &ui->atlas))
                return false;
        record(vk, cmd, ui, image);
        if (vk->capture && !vulkui_gpu_take_picture(vk, cmd, vk->images[image]))
                return false;
        VK_TRY(vk->EndCommandBuffer(cmd), "vkEndCommandBuffer");
        ++vk->frame_count;
        vk->ResetFences(vk->dev, 1, &vk->fences[vk->frame]);
        VK_TRY(vk->QueueSubmit(vk->queue, 1, &si, vk->fences[vk->frame]),
               "vkQueueSubmit");
        return true;
}

VulkUIResult vulkui_present(VulkUI *ui)
{
        VulkUIGPU *vk = ui->gpu;
        VkPresentInfoKHR pi = { .sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
                                .waitSemaphoreCount = 1,
                                .swapchainCount = 1 };
        uint32_t image;
        VkResult r;

        if (!vk) {
                strcpy(ui->error, "Not attached to a surface");
                return VULKUI_FAILED;
        }
        if (vulkui_plan_backdrops(ui) && !vk->glass) {
                if (!vulkui_gpu_create_glass_pipeline(vk))
                        return VULKUI_FAILED;
                vk->glass = vk->rebuild = true;
        }
        if (vk->rebuild)
                return rebuild(vk);

        vk->WaitForFences(vk->dev, 1, &vk->fences[vk->frame], VK_TRUE,
                          UINT64_MAX);
        r = vk->AcquireNextImageKHR(vk->dev, vk->swapchain, UINT64_MAX,
                                    vk->acquired[vk->frame], VK_NULL_HANDLE,
                                    &image);
        if (r == VK_ERROR_OUT_OF_DATE_KHR)
                return rebuild(vk);
        /* SUBOPTIMAL is normal on rotated Android screens: still usable */
        if (r != VK_SUCCESS && r != VK_SUBOPTIMAL_KHR)
                return fail(vk, "vkAcquireNextImageKHR", r);
        if (!submit(vk, ui, image))
                return VULKUI_FAILED;

        vk->frame = (vk->frame + 1) % FRAMES_IN_FLIGHT;
        pi.pSwapchains = &vk->swapchain;
        pi.pWaitSemaphores = &vk->rendered[image];
        pi.pImageIndices = &image;
        r = vk->QueuePresentKHR(vk->queue, &pi);
        if (r == VK_ERROR_OUT_OF_DATE_KHR)
                return rebuild(vk);
        if (r != VK_SUCCESS && r != VK_SUBOPTIMAL_KHR)
                return fail(vk, "vkQueuePresentKHR", r);
        return VULKUI_OK;
}
