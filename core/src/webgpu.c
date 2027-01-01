/* SPDX-License-Identifier: GPL-3.0-only */
/* The renderer for WebGPU. Like the one for Vulkan, gpu_*.c: one pipeline,
 * another for the glasses, and one list of triangles per frame. It is cut where
 * the clip or the texture change, and where a glass needs a copy of what is behind it. */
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
        float time, backdrop;
        float clip_radii[4];
        VulkUILens lens;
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
        WGPURenderPipeline glass_pipeline; /* until one is drawn, none */
        WGPUSampler sampler;
        WGPUBindGroup push_group;
        VulkUIBuffer vertices, indices, pushes;
        uint8_t *push_data;
        size_t push_cap;

        VulkUITexture atlas;
        VulkUITexture pictures[MAX_PICTURES];

        /* What is behind the glasses, as large as the screen, and its smaller
         * versions, each one made from the group of the previous. Until a glass
         * is drawn there is none. */
        bool glass;
        WGPURenderPipeline shrink;
        VulkUITexture backdrop;
        uint32_t backdrop_levels;
        WGPUTextureView levels[BACKDROP_LEVELS];
        WGPUBindGroup level_groups[BACKDROP_LEVELS];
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

static bool create_pipeline(VulkUIGPU *gpu, const char *pixel,
                            WGPURenderPipeline *pipeline)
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
                                       .entryPoint = text(pixel),
                                       .targetCount = 1,
                                       .targets = &target };

        if (shader && layout)
                *pipeline = wgpuDeviceCreateRenderPipeline(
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
        return *pipeline || fail(gpu, "wgpuDeviceCreateRenderPipeline");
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

/* to read all the levels of a view */
static WGPUBindGroup create_group(VulkUIGPU *gpu, WGPUTextureView view)
{
        WGPUBindGroupEntry entries[2] = { { .binding = 0, .textureView = view },
                                          { .binding = 1,
                                            .sampler = gpu->sampler } };

        return wgpuDeviceCreateBindGroup(
                gpu->surface.device,
                &(WGPUBindGroupDescriptor){ .layout = gpu->texture_layout,
                                            .entryCount = 2,
                                            .entries = entries });
}

/* Width and height are already in it. usage: besides being written and read. */
static bool create_texture(VulkUIGPU *gpu, VulkUITexture *t,
                           WGPUTextureFormat format, uint32_t levels,
                           WGPUTextureUsage usage)
{
        t->texture = wgpuDeviceCreateTexture(
                gpu->surface.device,
                &(WGPUTextureDescriptor){
                        .usage = usage | WGPUTextureUsage_TextureBinding |
                                 WGPUTextureUsage_CopyDst,
                        .dimension = WGPUTextureDimension_2D,
                        .size = { t->width, t->height, 1 },
                        .format = format,
                        .mipLevelCount = levels,
                        .sampleCount = 1 });
        if (t->texture)
                t->view = wgpuTextureCreateView(t->texture, NULL);
        if (t->view)
                t->group = create_group(gpu, t->view);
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
                if (!create_texture(gpu, t, WGPUTextureFormat_R8Unorm, 1, 0))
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

/* with smaller versions of the image, for when it is drawn small, unless it is
 * flat */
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
        while (!p->flat && levels < MAX_LEVELS &&
               (w >> levels || h >> levels))
                ++levels;
        ok = create_texture(gpu, t, WGPUTextureFormat_RGBA8Unorm, levels, 0);
        for (i = 0; ok;) {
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

/* ---- what is behind the glasses ---- */

static void destroy_backdrop(VulkUIGPU *gpu)
{
        int i;

        for (i = 0; i < BACKDROP_LEVELS; ++i) {
                if (gpu->level_groups[i])
                        wgpuBindGroupRelease(gpu->level_groups[i]);
                if (gpu->levels[i])
                        wgpuTextureViewRelease(gpu->levels[i]);
                gpu->level_groups[i] = NULL;
                gpu->levels[i] = NULL;
        }
        destroy_texture(&gpu->backdrop);
}

static bool create_shrink(VulkUIGPU *gpu)
{
        WGPUDevice device = gpu->surface.device;
        WGPUShaderSourceWGSL source = {
                .chain = { .sType = WGPUSType_ShaderSourceWGSL },
                .code = text(ui_wgsl)
        };
        WGPUShaderModule shader = wgpuDeviceCreateShaderModule(
                device,
                &(WGPUShaderModuleDescriptor){ .nextInChain = &source.chain });
        WGPUPipelineLayout layout = wgpuDeviceCreatePipelineLayout(
                device, &(WGPUPipelineLayoutDescriptor){
                                .bindGroupLayoutCount = 1,
                                .bindGroupLayouts = &gpu->texture_layout });
        WGPUColorTargetState target = { .format = gpu->surface.format,
                                        .writeMask = WGPUColorWriteMask_All };
        WGPUFragmentState fragment = { .module = shader,
                                       .entryPoint = text("shrink_pixel"),
                                       .targetCount = 1,
                                       .targets = &target };

        if (shader && layout)
                gpu->shrink = wgpuDeviceCreateRenderPipeline(
                        device,
                        &(WGPURenderPipelineDescriptor){
                                .layout = layout,
                                .vertex = { .module = shader,
                                            .entryPoint =
                                                    text("shrink_vertex") },
                                .primitive = { .topology =
                                                       WGPUPrimitiveTopology_TriangleList },
                                .multisample = { .count = 1,
                                                 .mask = UINT32_MAX },
                                .fragment = &fragment });
        if (layout)
                wgpuPipelineLayoutRelease(layout);
        if (shader)
                wgpuShaderModuleRelease(shader);
        return gpu->shrink || fail(gpu, "wgpuDeviceCreateRenderPipeline");
}

/* as large as the surface is now */
static bool create_backdrop(VulkUIGPU *gpu)
{
        VulkUITexture *t = &gpu->backdrop;
        uint32_t w = gpu->surface.width, h = gpu->surface.height, n = 1, i;

        if (!gpu->shrink && !create_shrink(gpu))
                return false;
        if (t->group && t->width == w && t->height == h)
                return true;
        destroy_backdrop(gpu);
        t->width = w;
        t->height = h;
        while (n < BACKDROP_LEVELS && (w | h) >> n)
                ++n;
        gpu->backdrop_levels = n;
        if (!create_texture(gpu, t, gpu->surface.format, n,
                            WGPUTextureUsage_RenderAttachment))
                return false;
        for (i = 0; i < n; ++i) {
                gpu->levels[i] = wgpuTextureCreateView(
                        t->texture,
                        &(WGPUTextureViewDescriptor){ .baseMipLevel = i,
                                                      .mipLevelCount = 1,
                                                      .baseArrayLayer = 0,
                                                      .arrayLayerCount = 1 });
                if (gpu->levels[i])
                        gpu->level_groups[i] =
                                create_group(gpu, gpu->levels[i]);
                if (!gpu->level_groups[i])
                        return fail(gpu, "wgpuTextureCreateView");
        }
        return true;
}

static uint32_t least(float a, uint32_t b)
{
        return a < (float)b ? (uint32_t)a : b;
}

/* The smaller versions are a blur which costs very little. */
static void copy_backdrop(VulkUIGPU *gpu, WGPUCommandEncoder encoder,
                          WGPUTexture from, VulkUIRect part)
{
        VulkUITexture *t = &gpu->backdrop;
        uint32_t w = t->width, h = t->height, i;
        uint32_t x0 = least(part.x, w), y0 = least(part.y, h);
        uint32_t x1 = least(part.x + part.w, w);
        uint32_t y1 = least(part.y + part.h, h);

        if (x1 <= x0 || y1 <= y0)
                return;
        wgpuCommandEncoderCopyTextureToTexture(
                encoder,
                &(WGPUTexelCopyTextureInfo){ .texture = from,
                                             .origin = { x0, y0, 0 },
                                             .aspect = WGPUTextureAspect_All },
                &(WGPUTexelCopyTextureInfo){ .texture = t->texture,
                                             .origin = { x0, y0, 0 },
                                             .aspect = WGPUTextureAspect_All },
                &(WGPUExtent3D){ x1 - x0, y1 - y0, 1 });
        for (i = 1; i < gpu->backdrop_levels; ++i) {
                WGPURenderPassColorAttachment target = {
                        .view = gpu->levels[i],
                        .depthSlice = WGPU_DEPTH_SLICE_UNDEFINED,
                        .loadOp = WGPULoadOp_Load,
                        .storeOp = WGPUStoreOp_Store
                };
                WGPURenderPassEncoder pass;
                uint32_t sw = w, sh = h;

                w = vulkui_half(w);
                h = vulkui_half(h);
                x0 /= 2;
                y0 /= 2;
                x1 = x1 == sw ? w : x1 / 2;
                y1 = y1 == sh ? h : y1 / 2;
                if (x1 <= x0 || y1 <= y0)
                        break; /* a line at the very end of the screen */
                pass = wgpuCommandEncoderBeginRenderPass(
                        encoder, &(WGPURenderPassDescriptor){
                                         .colorAttachmentCount = 1,
                                         .colorAttachments = &target });
                wgpuRenderPassEncoderSetPipeline(pass, gpu->shrink);
                wgpuRenderPassEncoderSetBindGroup(
                        pass, 0, gpu->level_groups[i - 1], 0, NULL);
                wgpuRenderPassEncoderSetScissorRect(pass, x0, y0, x1 - x0,
                                                    y1 - y0);
                wgpuRenderPassEncoderDraw(pass, 3, 1, 0, 0);
                wgpuRenderPassEncoderEnd(pass);
                wgpuRenderPassEncoderRelease(pass);
        }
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
                push.backdrop = l->draws[i].glass && gpu->glass ?
                                        1 - l->draws[i].dim :
                                        0;
                push.lens = l->draws[i].glass ? l->draws[i].lens :
                                                (VulkUILens){ 0 };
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
                        /* only for who has glasses: it may be slower */
                        .usage = WGPUTextureUsage_RenderAttachment |
                                 (gpu->glass ? WGPUTextureUsage_CopySrc : 0),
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
            create_pipeline(gpu, "draw_pixel", &gpu->pipeline)) {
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
        destroy_backdrop(gpu);
        if (gpu->shrink)
                wgpuRenderPipelineRelease(gpu->shrink);
        if (gpu->glass_pipeline)
                wgpuRenderPipelineRelease(gpu->glass_pipeline);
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

static WGPUBindGroup texture_of(const VulkUIGPU *gpu, const VulkUIDraw *d)
{
        VulkUIImage image = d->image;

        if (d->glass && gpu->glass)
                return gpu->backdrop.group;
        /* it may have been destroyed after being drawn */
        return image && gpu->pictures[image - 1].group ?
                       gpu->pictures[image - 1].group :
                       gpu->atlas.group;
}

/* One of the parts of the frame: the first one, or another after a copy. */
static WGPURenderPassEncoder begin_pass(VulkUIGPU *gpu, const VulkUI *ui,
                                        WGPUCommandEncoder encoder,
                                        WGPUTextureView view, bool resumes)
{
        VulkUIColor bg = ui->background;
        WGPURenderPassColorAttachment target = {
                .view = view,
                .depthSlice = WGPU_DEPTH_SLICE_UNDEFINED,
                .loadOp = resumes ? WGPULoadOp_Load : WGPULoadOp_Clear,
                .storeOp = WGPUStoreOp_Store
        };
        WGPURenderPassEncoder pass;

        if (!gpu->surface.transparent || ui->solid)
                target.clearValue = (WGPUColor){ (bg & 255) / 255.,
                                                 (bg >> 8 & 255) / 255.,
                                                 (bg >> 16 & 255) / 255., 1 };
        pass = wgpuCommandEncoderBeginRenderPass(
                encoder,
                &(WGPURenderPassDescriptor){ .colorAttachmentCount = 1,
                                             .colorAttachments = &target });
        if (ui->screen.index_count > 0) {
                wgpuRenderPassEncoderSetVertexBuffer(
                        pass, 0, gpu->vertices.buffer, 0, WGPU_WHOLE_SIZE);
                wgpuRenderPassEncoderSetIndexBuffer(pass, gpu->indices.buffer,
                                                    WGPUIndexFormat_Uint32, 0,
                                                    WGPU_WHOLE_SIZE);
        }
        return pass;
}

static void end_pass(WGPURenderPassEncoder pass)
{
        wgpuRenderPassEncoderEnd(pass);
        wgpuRenderPassEncoderRelease(pass);
}

static void record(VulkUIGPU *gpu, WGPUCommandEncoder encoder, const VulkUI *ui,
                   WGPUTexture texture, WGPUTextureView view)
{
        const VulkUIList *l = &ui->screen;
        float w = (float)gpu->surface.width, h = (float)gpu->surface.height;
        WGPURenderPassEncoder pass = begin_pass(gpu, ui, encoder, view, false);
        WGPUBindGroup bound = NULL;
        WGPURenderPipeline used = NULL;
        size_t i;

        for (i = 0; i < l->draw_count; ++i) {
                const VulkUIDraw *d = &l->draws[i];
                VulkUIRect r = d->clip.rect;
                float x0 = vulkui_clamp(floorf(r.x), 0, w);
                float y0 = vulkui_clamp(floorf(r.y), 0, h);
                float x1 = vulkui_clamp(ceilf(r.x + r.w), x0, w);
                float y1 = vulkui_clamp(ceilf(r.y + r.h), y0, h);
                uint32_t push = (uint32_t)i * PUSH_STEP;
                WGPUBindGroup group = texture_of(gpu, d);
                WGPURenderPipeline pipeline = d->glass ? gpu->glass_pipeline :
                                                         gpu->pipeline;

                if (gpu->glass && d->glass && d->behind.w > 0 &&
                    d->behind.h > 0) {
                        end_pass(pass);
                        copy_backdrop(gpu, encoder, texture, d->behind);
                        pass = begin_pass(gpu, ui, encoder, view, true);
                        bound = NULL; /* nothing passes to another one */
                        used = NULL;
                }
                /* without a pipeline it is a glass out of the screen */
                if (d->count == 0 || x1 <= x0 || y1 <= y0 || !pipeline)
                        continue;
                if (pipeline != used)
                        wgpuRenderPassEncoderSetPipeline(pass, pipeline);
                used = pipeline;
                if (group != bound)
                        wgpuRenderPassEncoderSetBindGroup(pass, 1, group, 0,
                                                          NULL);
                bound = group;
                wgpuRenderPassEncoderSetBindGroup(pass, 0, gpu->push_group, 1,
                                                  &push);
                wgpuRenderPassEncoderSetScissorRect(pass, (uint32_t)x0,
                                                    (uint32_t)y0,
                                                    (uint32_t)(x1 - x0),
                                                    (uint32_t)(y1 - y0));
                wgpuRenderPassEncoderDrawIndexed(pass, d->count, 1, d->first, 0,
                                                 0);
        }
        end_pass(pass);
}

static void draw(VulkUIGPU *gpu, const VulkUI *ui, WGPUTexture texture,
                 WGPUTextureView view)
{
        WGPUCommandEncoder encoder =
                wgpuDeviceCreateCommandEncoder(gpu->surface.device, NULL);
        WGPUCommandBuffer commands;

        record(gpu, encoder, ui, texture, view);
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
        if (vulkui_plan_backdrops(ui) && !gpu->glass) {
                if (!create_pipeline(gpu, "draw_glass_pixel",
                                     &gpu->glass_pipeline))
                        return VULKUI_FAILED;
                gpu->glass = gpu->rebuild = true;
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
            !upload_pushes(gpu, ui) || !update_textures(gpu, ui) ||
            (gpu->glass && !create_backdrop(gpu)))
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
        draw(gpu, ui, texture.texture, view);
        wgpuTextureViewRelease(view);
#ifndef __EMSCRIPTEN__ /* a browser shows it by itself */
        wgpuSurfacePresent(gpu->surface.surface);
#endif
        wgpuTextureRelease(texture.texture);
        return VULKUI_OK;
}
