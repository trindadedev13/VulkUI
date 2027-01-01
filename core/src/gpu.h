/* SPDX-License-Identifier: GPL-3.0-only */
/* Shared by the files gpu_*.c only. */
#ifndef VULKUI_GPU_H
#define VULKUI_GPU_H

#include "gpu_api.h"
#include <vulkui/vulkan.h>

#include "internal.h"

#define FRAMES_IN_FLIGHT 2
#define MAX_IMAGES 16

typedef struct VulkUIBuffer {
        VkDeviceSize size;
        VkBuffer buf;
        VkDeviceMemory mem;
        void *ptr;
} VulkUIBuffer;

/* must match shaders/ui.vert */
typedef struct VulkUIPush {
        float scale[2];
        float clip_center[2], clip_half[2];
        float time, backdrop;
        float clip_radii[4];
        VulkUILens lens; /* all that Vulkan promises: 128 bytes */
} VulkUIPush;

#define VULKUI_PUSH_STAGES \
        (VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT)

/* the glyphs, or an image of the program */
typedef struct VulkUITexture {
        VkImage image;
        VkDeviceMemory mem;
        VkImageView view;
        VkDescriptorSet ds; /* stays when the rest is destroyed */
        uint32_t width, height;
        uint32_t revision; /* of the picture */
        bool flat; /* the same as there */
} VulkUITexture;

/* one that a frame before this one still uses */
typedef struct VulkUIGrave {
        VulkUITexture texture;
        uint64_t since; /* the first frame without it */
} VulkUIGrave;

/* All zero means nothing created: closing accepts partial states. */
struct VulkUIGPU {
        char *error; /* the one of VulkUI */
#define DECLARE(n) PFN_vk##n n;
        VK_INSTANCE_FUNCTIONS(DECLARE)
        VK_DEVICE_FUNCTIONS(DECLARE)
#undef DECLARE

        VkInstance instance;
        VkSurfaceKHR surface;
        VkPhysicalDevice gpu;
        VkPhysicalDeviceMemoryProperties mem;
        VkDevice dev;
        uint32_t family;
        VkQueue queue;

        VkSurfaceFormatKHR format;
        VkSwapchainKHR swapchain;
        VkExtent2D extent;
        uint32_t image_count;
        VkImage images[MAX_IMAGES];
        VkImageView views[MAX_IMAGES];
        VkFramebuffer framebuffers[MAX_IMAGES];
        VkSemaphore rendered[MAX_IMAGES]; /* per image: presenting may lag */
        bool rebuild;

        /* The frame is cut in many where a glass has to see what is behind it:
         * [does not begin it][does not end it] */
        VkRenderPass render_passes[2][2];
        VkDescriptorSetLayout dsl;
        VkDescriptorPool dpool;
        VkPipelineLayout layout;
        VkPipeline pipeline;
        VkPipeline glass_pipeline; /* until a glass is drawn there is none */

        VkSampler sampler;
        VulkUITexture atlas;
        VulkUITexture pictures[MAX_PICTURES];
        VulkUIGrave *graves;
        size_t grave_count, grave_cap;
        VkDescriptorSet spare_sets[2 * MAX_PICTURES + 2]; /* to be used again */
        int spare_count;
        uint64_t frame_count; /* the ones that were sent to the GPU */
        /* What is behind the glasses, as large as the screen, and its smaller
         * versions. Until a glass is drawn there is none. */
        VulkUITexture backdrop;
        uint32_t backdrop_levels;
        bool glass; /* one was drawn, so the images have to be readable */
        bool readable; /* and they are */

        VkCommandPool cmd_pool;
        VkCommandBuffer cmds[FRAMES_IN_FLIGHT];
        VkFence fences[FRAMES_IN_FLIGHT];
        VkSemaphore acquired[FRAMES_IN_FLIGHT];
        VulkUIBuffer vertices[FRAMES_IN_FLIGHT];
        VulkUIBuffer indices[FRAMES_IN_FLIGHT];
        VulkUIBuffer glyphs[FRAMES_IN_FLIGHT]; /* on their way to the atlas */
        VulkUIBuffer pixels[FRAMES_IN_FLIGHT]; /* and to the pictures */
        unsigned frame;

        uint32_t width, height; /* if the surface does not know */
        bool sized, transparent, capture;
        VulkUIBuffer pictures_taken[FRAMES_IN_FLIGHT]; /* for vulkui_capture() */
        VkExtent2D taken_extent;
        unsigned taken; /* the last of them */
};

/* records the error and returns false */
bool vulkui_gpu_fail(VulkUIGPU *, const char *what, VkResult);

#define VK_TRY(expr, what)                                    \
        do {                                                  \
                VkResult r_ = (expr);                         \
                if (r_ != VK_SUCCESS)                         \
                        return vulkui_gpu_fail(vk, what, r_); \
        } while (0)

/* gpu_device.c */
bool vulkui_gpu_open_device(VulkUIGPU *, const VulkUISurface *);

/* gpu_capture.c */
/* Records the copy of an image that was drawn, before it is presented: after
 * that it is not ours. */
bool vulkui_gpu_take_picture(VulkUIGPU *, VkCommandBuffer, VkImage);

/* gpu_memory.c */
int vulkui_gpu_memory_type(VulkUIGPU *, uint32_t bits,
                           VkMemoryPropertyFlags wanted);
bool vulkui_gpu_create_buffer(VulkUIGPU *, VulkUIBuffer *, VkDeviceSize,
                              VkBufferUsageFlags);
void vulkui_gpu_destroy_buffer(VulkUIGPU *, VulkUIBuffer *);

/* gpu_pipeline.c */
bool vulkui_gpu_create_pipeline(VulkUIGPU *);
bool vulkui_gpu_create_glass_pipeline(VulkUIGPU *);

/* gpu_commands.c */
bool vulkui_gpu_create_commands(VulkUIGPU *);
bool vulkui_gpu_begin(VulkUIGPU *, VkCommandBuffer);
/* of all the levels of the image */
void vulkui_gpu_image_barrier(VulkUIGPU *, VkCommandBuffer, VkImage,
                              VkImageLayout from, VkImageLayout to,
                              VkPipelineStageFlags src_stage,
                              VkAccessFlags src_access,
                              VkPipelineStageFlags dst_stage,
                              VkAccessFlags dst_access);
VkImageView vulkui_gpu_create_view(VulkUIGPU *, VkImage, VkFormat);

/* gpu_texture.c */
bool vulkui_gpu_create_textures(VulkUIGPU *);
void vulkui_gpu_destroy_textures(VulkUIGPU *);
/* Records what makes the textures the same as what is in the VulkUI, out of a render
 * pass. It does not wait for the GPU: what the other frame is still using goes
 * away later. */
bool vulkui_gpu_update_textures(VulkUIGPU *, VkCommandBuffer, const VulkUI *);
/* Records the copy of the new glyphs, out of a render pass. */
bool vulkui_gpu_update_atlas(VulkUIGPU *, VkCommandBuffer, VulkUIAtlas *);

bool vulkui_gpu_create_backdrop(VulkUIGPU *);
void vulkui_gpu_destroy_backdrop(VulkUIGPU *);

/* gpu_backdrop.c */
/* Out of a render pass: copies a part of the image, as the first ones leave it. */
void vulkui_gpu_copy_backdrop(VulkUIGPU *, VkCommandBuffer, VkImage,
                              VulkUIRect);

/* gpu_swapchain.c */
bool vulkui_gpu_create_swapchain(VulkUIGPU *);
void vulkui_gpu_destroy_images(VulkUIGPU *);

#endif
