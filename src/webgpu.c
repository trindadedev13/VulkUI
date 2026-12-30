/* SPDX-License-Identifier: GPL-3.0-only */
/* The renderer for WebGPU. Like the one for Vulkan, gpu_*.c: one pipeline and
 * one list of triangles per frame, cut where the clip or the texture change. */
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <vulkui/webgpu.h>

#include "internal.h"
#include "shader_wgsl.h"

/* must match shaders/ui.wgsl */
typedef struct VulkUIPush {
        float scale[2];
        float clip_center[2], clip_half[2];
        float time, unused;
        float clip_radii[4];
} VulkUIPush;

/* there are no push constants: each one is this far from the previous */
#define PUSH_STEP 256

typedef struct VulkUIBuffer {
        WGPUBuffer buffer;
        size_t size;
} VulkUIBuffer;

/* the glyphs, or an image of the program */
typedef struct VulkUITexture {
        WGPUTexture texture;
        WGPUTextureView view;
        WGPUBindGroup group;
        uint32_t width, height;
        uint32_t revision; /* of the picture */
} VulkUITexture;

/* All zero means nothing created: closing accepts partial states. */
struct VulkUIGPU {
        char *error; /* the one of VulkUI */
        VulkUISurface surface; /* of the program, except for the queue */
        WGPUQueue queue;
        bool rebuild;

        WGPUBindGroupLayout push_layout, texture_layout;
        WGPURenderPipeline pipeline;
        WGPUSampler sampler;
        WGPUBindGroup push_group;
        VulkUIBuffer vertices, indices, pushes;
        uint8_t *push_data;
        size_t push_cap;

        VulkUITexture atlas;
        VulkUITexture pictures[MAX_PICTURES];
};

static bool fail(VulkUIGPU *gpu, const char *what)
{
        snprintf(gpu->error, sizeof((VulkUI *)0)->error, "%s failed", what);
        return false;
}

static WGPUStringView text(const char *s)
{
        return (WGPUStringView){ s, WGPU_STRLEN };
}

/* ---- the pipeline ---- */

static bool create_layouts(VulkUIGPU *gpu)
{
        WGPUBindGroupLayoutEntry push = {
                .binding = 0,
                .visibility = WGPUShaderStage_Vertex | WGPUShaderStage_Fragment,
                .buffer = { .type = WGPUBufferBindingType_Uniform,
                            .hasDynamicOffset = true,
                            .minBindingSize = sizeof(VulkUIPush) }
        };
        WGPUBindGroupLayoutEntry texture[2] = {
                { .binding = 0,
                  .visibility = WGPUShaderStage_Fragment,
                  .texture = { .sampleType = WGPUTextureSampleType_Float,
                               .viewDimension = WGPUTextureViewDimension_2D } },
                { .binding = 1,
                  .visibility = WGPUShaderStage_Fragment,
                  .sampler = { .type = WGPUSamplerBindingType_Filtering } }
        };

        gpu->push_layout = wgpuDeviceCreateBindGroupLayout(
                gpu->surface.device,
                &(WGPUBindGroupLayoutDescriptor){ .entryCount = 1,
                                                  .entries = &push });
        gpu->texture_layout = wgpuDeviceCreateBindGroupLayout(
                gpu->surface.device,
                &(WGPUBindGroupLayoutDescriptor){ .entryCount = 2,
                                                  .entries = texture });
        return (gpu->push_layout && gpu->texture_layout) ||
               fail(gpu, "wgpuDeviceCreateBindGroupLayout");
}

static bool create_pipeline(VulkUIGPU *gpu)
{
        WGPUDevice device = gpu->surface.device;
        WGPUShaderSourceWGSL source = {
                .chain = { .sType = WGPUSType_ShaderSourceWGSL },
                .code = text(ui_wgsl)
        };
        WGPUShaderModule shader = wgpuDeviceCreateShaderModule(
                device,
                &(WGPUShaderModuleDescriptor){ .nextInChain = &source.chain });
        WGPUBindGroupLayout groups[] = { gpu->push_layout,
                                         gpu->texture_layout };
        WGPUPipelineLayout layout = wgpuDeviceCreatePipelineLayout(
                device,
                &(WGPUPipelineLayoutDescriptor){ .bindGroupLayoutCount = 2,
                                                 .bindGroupLayouts = groups });
        WGPUVertexAttribute attributes[] = {
                { .format = WGPUVertexFormat_Float32x2,
                  .offset = offsetof(VulkUIVertex, x),
                  .shaderLocation = 0 },
                { .format = WGPUVertexFormat_Float32x2,
                  .offset = offsetof(VulkUIVertex, u),
                  .shaderLocation = 1 },
                { .format = WGPUVertexFormat_Float32x2,
                  .offset = offsetof(VulkUIVertex, hw),
                  .shaderLocation = 2 },
                { .format = WGPUVertexFormat_Float32x4,
                  .offset = offsetof(VulkUIVertex, radii),
                  .shaderLocation = 3 },
                { .format = WGPUVertexFormat_Float32x4,
                  .offset = offsetof(VulkUIVertex, params),
                  .shaderLocation = 4 },
                { .format = WGPUVertexFormat_Unorm8x4,
                  .offset = offsetof(VulkUIVertex, color),
                  .shaderLocation = 5 },
                { .format = WGPUVertexFormat_Uint32,
                  .offset = offsetof(VulkUIVertex, mode),
                  .shaderLocation = 6 }
        };
        WGPUVertexBufferLayout vertices = {
                .stepMode = WGPUVertexStepMode_Vertex,
                .arrayStride = sizeof(VulkUIVertex),
                .attributeCount = sizeof attributes / sizeof *attributes,
                .attributes = attributes
        };
        WGPUBlendState blend = {
                .color = { .operation = WGPUBlendOperation_Add,
                           .srcFactor = WGPUBlendFactor_SrcAlpha,
                           .dstFactor = WGPUBlendFactor_OneMinusSrcAlpha },
                .alpha = { .operation = WGPUBlendOperation_Add,
                           .srcFactor = WGPUBlendFactor_One,
                           .dstFactor = WGPUBlendFactor_OneMinusSrcAlpha }
        };
        WGPUColorTargetState target = { .format = gpu->surface.format,
                                        .blend = &blend,
                                        .writeMask = WGPUColorWriteMask_All };
        WGPUFragmentState fragment = { .module = shader,
                                       .entryPoint = text("draw_pixel"),
                                       .targetCount = 1,
                                       .targets = &target };

        if (shader && layout)
                gpu->pipeline = wgpuDeviceCreateRenderPipeline(
                        device,
                        &(WGPURenderPipelineDescriptor){
                                .layout = layout,
                                .vertex = { .module = shader,
                                            .entryPoint = text("draw_vertex"),
                                            .bufferCount = 1,
                                            .buffers = &vertices },
                                .primitive = { .topology =
                                                       WGPUPrimitiveTopology_TriangleList },
                                .multisample = { .count = 1,
                                                 .mask = UINT32_MAX },
                                .fragment = &fragment });
        if (layout)
                wgpuPipelineLayoutRelease(layout);
        if (shader)
                wgpuShaderModuleRelease(shader);
        return gpu->pipeline || fail(gpu, "wgpuDeviceCreateRenderPipeline");
}

/* ---- textures ---- */

static void destroy_texture(VulkUITexture *t)
{
        if (t->group)
                wgpuBindGroupRelease(t->group);
        if (t->view)
                wgpuTextureViewRelease(t->view);
        if (t->texture) {
                wgpuTextureDestroy(t->texture);
                wgpuTextureRelease(t->texture);
        }
        memset(t, 0, sizeof *t);
}

/* width and height are already in it */
static bool create_texture(VulkUIGPU *gpu, VulkUITexture *t,
                           WGPUTextureFormat format, uint32_t levels)
{
        WGPUBindGroupEntry entries[2] = { { .binding = 0 },
                                          { .binding = 1,
                                            .sampler = gpu->sampler } };

        t->texture = wgpuDeviceCreateTexture(
                gpu->surface.device,
                &(WGPUTextureDescriptor){
                        .usage = WGPUTextureUsage_TextureBinding |
                                 WGPUTextureUsage_CopyDst,
                        .dimension = WGPUTextureDimension_2D,
                        .size = { t->width, t->height, 1 },
                        .format = format,
                        .mipLevelCount = levels,
                        .sampleCount = 1 });
        if (t->texture)
                t->view = wgpuTextureCreateView(t->texture, NULL);
        entries[0].textureView = t->view;
        if (t->view)
                t->group = wgpuDeviceCreateBindGroup(
                        gpu->surface.device,
                        &(WGPUBindGroupDescriptor){ .layout =
                                                            gpu->texture_layout,
                                                    .entryCount = 2,
                                                    .entries = entries });
        return t->group || fail(gpu, "wgpuDeviceCreateTexture");
}

/* lines of pixels, from top on */
static void write_texture(VulkUIGPU *gpu, const VulkUITexture *t,
                          uint32_t level, uint32_t top, const uint8_t *pixels,
                          uint32_t width, uint32_t height, uint32_t pixel_size)
{
        wgpuQueueWriteTexture(
                gpu->queue,
                &(WGPUTexelCopyTextureInfo){ .texture = t->texture,
                                             .mipLevel = level,
                                             .origin = { 0, top, 0 },
                                             .aspect = WGPUTextureAspect_All },
                pixels, (size_t)width * height * pixel_size,
                &(WGPUTexelCopyBufferLayout){ .bytesPerRow = width * pixel_size,
                                              .rowsPerImage = height },
                &(WGPUExtent3D){ width, height, 1 });
}

static bool update_atlas(VulkUIGPU *gpu, VulkUIAtlas *a)
{
        VulkUITexture *t = &gpu->atlas;
        uint32_t top = a->dirty_top, bottom = a->dirty_bottom;

        if (t->width != a->width || t->height != a->height) {
                destroy_texture(t);
                t->width = a->width;
                t->height = a->height;
                if (!create_texture(gpu, t, WGPUTextureFormat_R8Unorm, 1))
                        return false;
                top = 0;
                bottom = a->height;
        }
        if (bottom > top)
                write_texture(gpu, t, 0, top,
                              a->pixels + (size_t)a->width * top, a->width,
                              bottom - top, 1);
        a->dirty_top = a->dirty_bottom = 0;
        return true;
}

/* with smaller versions of the image, for when it is drawn small */
static bool create_picture(VulkUIGPU *gpu, VulkUITexture *t,
                           const VulkUIPicture *p)
{
        uint32_t w = p->width, h = p->height, levels = 1, i;
        uint8_t *smaller = NULL, *next;
        const uint8_t *pixels = p->pixels;
        bool ok;

        t->revision = p->revision;
        for (;;) { /* until it is one that every GPU accepts */
                if (w <= MAX_TEXTURE_SIZE && h <= MAX_TEXTURE_SIZE)
                        break;
                next = malloc((size_t)vulkui_half(w) * vulkui_half(h) * 4);
                if (!next) {
                        free(smaller);
                        return fail(gpu, "malloc");
                }
                vulkui_shrink(pixels, w, h, next);
                free(smaller);
                pixels = smaller = next;
                w = vulkui_half(w);
                h = vulkui_half(h);
        }
        t->width = w;
        t->height = h;
        while (levels < MAX_LEVELS && (w >> levels || h >> levels))
                ++levels;
        ok = create_texture(gpu, t, WGPUTextureFormat_RGBA8Unorm, levels);
        for (i = 0; ok; ) {
                write_texture(gpu, t, i, 0, pixels, w, h, 4);
                if (++i == levels)
                        break;
                next = malloc((size_t)vulkui_half(w) * vulkui_half(h) * 4);
                if (!next) {
                        ok = fail(gpu, "malloc");
                        break;
                }
                vulkui_shrink(pixels, w, h, next);
                free(smaller);
                pixels = smaller = next;
                w = vulkui_half(w);
                h = vulkui_half(h);
        }
        free(smaller);
        return ok;
}

static bool update_textures(VulkUIGPU *gpu, VulkUI *ui)
{
        int i;

        if (!update_atlas(gpu, &ui->atlas))
                return false;
        for (i = 0; i < MAX_PICTURES; ++i) {
                VulkUITexture *t = &gpu->pictures[i];
                const VulkUIPicture *p = &ui->pictures[i];

                if (t->revision == p->revision)
                        continue;
                destroy_texture(t);
                if (p->pixels && !create_picture(gpu, t, p))
                        return false;
        }
        return true;
}

/* ---- buffers ---- */

static void destroy_buffer(VulkUIBuffer *b)
{
        if (b->buffer) {
                wgpuBufferDestroy(b->buffer);
                wgpuBufferRelease(b->buffer);
        }
        memset(b, 0, sizeof *b);
}

/* the size has to be a multiple of 4 */
static bool upload(VulkUIGPU *gpu, VulkUIBuffer *b, const void *data,
                   size_t size, WGPUBufferUsage usage)
{
        if (size > b->size) {
                destroy_buffer(b);
                b->size = (size + size / 2 + 3) / 4 * 4;
                b->buffer = wgpuDeviceCreateBuffer(
                        gpu->surface.device,
                        &(WGPUBufferDescriptor){
                                .usage = usage | WGPUBufferUsage_CopyDst,
                                .size = b->size });
                if (!b->buffer)
                        return fail(gpu, "wgpuDeviceCreateBuffer");
        }
        if (size > 0)
                wgpuQueueWriteBuffer(gpu->queue, b->buffer, 0, data, size);
        return true;
}

/* what is different in each part of the list */
static bool upload_pushes(VulkUIGPU *gpu, const VulkUI *ui)
{
        const VulkUIList *l = &ui->screen;
        /* the time goes back to 0 sometimes, not to lose precision */
        VulkUIPush push = { .scale = { 2.f / (float)gpu->surface.width,
                                       2.f / (float)gpu->surface.height },
                            .time = (float)fmod(ui->frame.time, 1000) };
        size_t i, old = gpu->pushes.size;

        if (!vulkui_reserve((void **)&gpu->push_data, &gpu->push_cap,
                            l->draw_count * PUSH_STEP, 1))
                return fail(gpu, "malloc");
        for (i = 0; i < l->draw_count; ++i) {
                const VulkUIClip *c = &l->draws[i].clip;

                push.clip_center[0] = c->round.x + c->round.w / 2;
                push.clip_center[1] = c->round.y + c->round.h / 2;
                push.clip_half[0] = c->round.w / 2;
                push.clip_half[1] = c->round.h / 2;
                memcpy(push.clip_radii, c->radii, sizeof push.clip_radii);
                memcpy(gpu->push_data + i * PUSH_STEP, &push, sizeof push);
        }
        if (!upload(gpu, &gpu->pushes, gpu->push_data,
                    l->draw_count * PUSH_STEP, WGPUBufferUsage_Uniform))
                return false;
        if (gpu->pushes.size != old) {
                WGPUBindGroupEntry entry = { .buffer = gpu->pushes.buffer,
                                             .size = sizeof push };

                if (gpu->push_group)
                        wgpuBindGroupRelease(gpu->push_group);
                gpu->push_group = wgpuDeviceCreateBindGroup(
                        gpu->surface.device,
                        &(WGPUBindGroupDescriptor){ .layout = gpu->push_layout,
                                                    .entryCount = 1,
                                                    .entries = &entry });
        }
        return true;
}

/* ---- life cycle ---- */

static void configure(VulkUIGPU *gpu)
{
        const VulkUISurface *s = &gpu->surface;

        wgpuSurfaceConfigure(
                s->surface,
                &(WGPUSurfaceConfiguration){
                        .device = s->device,
                        .format = s->format,
                        .usage = WGPUTextureUsage_RenderAttachment,
                        .width = s->width,
                        .height = s->height,
                        .alphaMode =
                                s->transparent ?
                                        WGPUCompositeAlphaMode_Premultiplied :
                                        WGPUCompositeAlphaMode_Opaque,
                        .presentMode = WGPUPresentMode_Fifo });
        gpu->rebuild = false;
}

bool vulkui_attach(VulkUI *ui, const VulkUISurface *surface)
{
        VulkUIGPU *gpu;

        vulkui_detach(ui);
        ui->error[0] = '\0';
        if (surface->width == 0 || surface->height == 0) {
                strcpy(ui->error, "Window without size");
                return false;
        }
        gpu = ui->gpu = calloc(1, sizeof *gpu);
        if (!gpu) {
                strcpy(ui->error, "Out of memory");
                return false;
        }
        gpu->error = ui->error;
        gpu->surface = *surface;
        gpu->queue = wgpuDeviceGetQueue(surface->device);
        gpu->sampler = wgpuDeviceCreateSampler(
                surface->device,
                &(WGPUSamplerDescriptor){
                        .addressModeU = WGPUAddressMode_ClampToEdge,
                        .addressModeV = WGPUAddressMode_ClampToEdge,
                        .addressModeW = WGPUAddressMode_ClampToEdge,
                        .magFilter = WGPUFilterMode_Linear,
                        .minFilter = WGPUFilterMode_Linear,
                        .mipmapFilter = WGPUMipmapFilterMode_Linear,
                        .lodMaxClamp = MAX_LEVELS,
                        .maxAnisotropy = 1 });
        if (gpu->queue && gpu->sampler && create_layouts(gpu) &&
            create_pipeline(gpu)) {
                configure(gpu);
                return true;
        }
        if (!ui->error[0])
                fail(gpu, "wgpuDeviceCreateSampler");
        vulkui_detach(ui);
        return false;
}

void vulkui_detach(VulkUI *ui)
{
        VulkUIGPU *gpu = ui->gpu;
        int i;

        if (!gpu)
                return;
        for (i = 0; i < MAX_PICTURES; ++i)
                destroy_texture(&gpu->pictures[i]);
        destroy_texture(&gpu->atlas);
        if (gpu->push_group)
                wgpuBindGroupRelease(gpu->push_group);
        destroy_buffer(&gpu->vertices);
        destroy_buffer(&gpu->indices);
        destroy_buffer(&gpu->pushes);
        free(gpu->push_data);
        if (gpu->pipeline) {
                wgpuSurfaceUnconfigure(gpu->surface.surface);
                wgpuRenderPipelineRelease(gpu->pipeline);
        }
        if (gpu->push_layout)
                wgpuBindGroupLayoutRelease(gpu->push_layout);
        if (gpu->texture_layout)
                wgpuBindGroupLayoutRelease(gpu->texture_layout);
        if (gpu->sampler)
                wgpuSamplerRelease(gpu->sampler);
        if (gpu->queue)
                wgpuQueueRelease(gpu->queue);
        free(gpu);
        ui->gpu = NULL;
}

bool vulkui_is_attached(const VulkUI *ui)
{
        return ui->gpu != NULL;
}

void vulkui_surface_size(const VulkUI *ui, uint32_t *width, uint32_t *height)
{
        *width = ui->gpu ? ui->gpu->surface.width : 0;
        *height = ui->gpu ? ui->gpu->surface.height : 0;
}

void vulkui_surface_changed(VulkUI *ui, uint32_t width, uint32_t height)
{
        if (!ui->gpu)
                return;
        ui->gpu->rebuild = true;
        if (width > 0 && height > 0) {
                ui->gpu->surface.width = width;
                ui->gpu->surface.height = height;
        }
}

/* ---- frames ---- */

static WGPUBindGroup texture_of(const VulkUIGPU *gpu, VulkUIImage image)
{
        /* it may have been destroyed after being drawn */
        return image && gpu->pictures[image - 1].group ?
                       gpu->pictures[image - 1].group :
                       gpu->atlas.group;
}

static void record(VulkUIGPU *gpu, WGPURenderPassEncoder pass, const VulkUI *ui)
{
        const VulkUIList *l = &ui->screen;
        float w = (float)gpu->surface.width, h = (float)gpu->surface.height;
        WGPUBindGroup bound = NULL;
        size_t i;

        if (l->index_count == 0)
                return;
        wgpuRenderPassEncoderSetPipeline(pass, gpu->pipeline);
        wgpuRenderPassEncoderSetVertexBuffer(pass, 0, gpu->vertices.buffer, 0,
                                             WGPU_WHOLE_SIZE);
        wgpuRenderPassEncoderSetIndexBuffer(pass, gpu->indices.buffer,
                                            WGPUIndexFormat_Uint32, 0,
                                            WGPU_WHOLE_SIZE);
        for (i = 0; i < l->draw_count; ++i) {
                const VulkUIDraw *d = &l->draws[i];
                VulkUIRect r = d->clip.rect;
                float x0 = vulkui_clamp(floorf(r.x), 0, w);
                float y0 = vulkui_clamp(floorf(r.y), 0, h);
                float x1 = vulkui_clamp(ceilf(r.x + r.w), x0, w);
                float y1 = vulkui_clamp(ceilf(r.y + r.h), y0, h);
                uint32_t push = (uint32_t)i * PUSH_STEP;
                WGPUBindGroup texture = texture_of(gpu, d->image);

                if (d->count == 0 || x1 <= x0 || y1 <= y0)
                        continue;
                if (texture != bound)
                        wgpuRenderPassEncoderSetBindGroup(pass, 1, texture, 0,
                                                          NULL);
                bound = texture;
                wgpuRenderPassEncoderSetBindGroup(pass, 0, gpu->push_group, 1,
                                                  &push);
                wgpuRenderPassEncoderSetScissorRect(
                        pass, (uint32_t)x0, (uint32_t)y0, (uint32_t)(x1 - x0),
                        (uint32_t)(y1 - y0));
                wgpuRenderPassEncoderDrawIndexed(pass, d->count, 1, d->first, 0,
                                                 0);
        }
}

static void draw(VulkUIGPU *gpu, const VulkUI *ui, WGPUTextureView view)
{
        VulkUIColor bg = ui->theme.background;
        WGPURenderPassColorAttachment target = {
                .view = view,
                .depthSlice = WGPU_DEPTH_SLICE_UNDEFINED,
                .loadOp = WGPULoadOp_Clear,
                .storeOp = WGPUStoreOp_Store
        };
        WGPUCommandEncoder encoder =
                wgpuDeviceCreateCommandEncoder(gpu->surface.device, NULL);
        WGPURenderPassEncoder pass;
        WGPUCommandBuffer commands;

        if (!gpu->surface.transparent)
                target.clearValue = (WGPUColor){ (bg & 255) / 255.,
                                                 (bg >> 8 & 255) / 255.,
                                                 (bg >> 16 & 255) / 255., 1 };
        pass = wgpuCommandEncoderBeginRenderPass(
                encoder,
                &(WGPURenderPassDescriptor){ .colorAttachmentCount = 1,
                                             .colorAttachments = &target });
        record(gpu, pass, ui);
        wgpuRenderPassEncoderEnd(pass);
        wgpuRenderPassEncoderRelease(pass);
        commands = wgpuCommandEncoderFinish(encoder, NULL);
        wgpuCommandEncoderRelease(encoder);
        wgpuQueueSubmit(gpu->queue, 1, &commands);
        wgpuCommandBufferRelease(commands);
}

VulkUIResult vulkui_present(VulkUI *ui)
{
        VulkUIGPU *gpu = ui->gpu;
        const VulkUIList *l = &ui->screen;
        WGPUSurfaceTexture texture = { 0 };
        WGPUTextureView view;

        if (!gpu) {
                strcpy(ui->error, "Not attached to a surface");
                return VULKUI_FAILED;
        }
        if (gpu->rebuild) {
                configure(gpu);
                return VULKUI_RETRY;
        }
        if (!upload(gpu, &gpu->vertices, l->vertices,
                    l->vertex_count * sizeof *l->vertices,
                    WGPUBufferUsage_Vertex) ||
            !upload(gpu, &gpu->indices, l->indices,
                    l->index_count * sizeof *l->indices,
                    WGPUBufferUsage_Index) ||
            !upload_pushes(gpu, ui) || !update_textures(gpu, ui))
                return VULKUI_FAILED;

        wgpuSurfaceGetCurrentTexture(gpu->surface.surface, &texture);
        switch (texture.status) {
        case WGPUSurfaceGetCurrentTextureStatus_SuccessOptimal:
        case WGPUSurfaceGetCurrentTextureStatus_SuccessSuboptimal:
                break;
        case WGPUSurfaceGetCurrentTextureStatus_Timeout:
        case WGPUSurfaceGetCurrentTextureStatus_Outdated:
                if (texture.texture)
                        wgpuTextureRelease(texture.texture);
                gpu->rebuild = true;
                return VULKUI_RETRY;
        default:
                fail(gpu, "wgpuSurfaceGetCurrentTexture");
                return VULKUI_FAILED;
        }
        view = wgpuTextureCreateView(texture.texture, NULL);
        draw(gpu, ui, view);
        wgpuTextureViewRelease(view);
#ifndef __EMSCRIPTEN__ /* a browser shows it by itself */
        wgpuSurfacePresent(gpu->surface.surface);
#endif
        wgpuTextureRelease(texture.texture);
        return VULKUI_OK;
}
