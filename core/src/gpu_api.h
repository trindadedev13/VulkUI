/* SPDX-License-Identifier: GPL-3.0-only */
/* Vulkan entry points, loaded at runtime: nothing links libvulkan. */
#ifndef VULKUI_GPU_API_H
#define VULKUI_GPU_API_H

#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>

/* clang-format off */
#define VK_INSTANCE_FUNCTIONS(X) \
        X(DestroyInstance) \
        X(EnumeratePhysicalDevices) \
        X(EnumerateDeviceExtensionProperties) \
        X(GetPhysicalDeviceQueueFamilyProperties) \
        X(GetPhysicalDeviceMemoryProperties) \
        X(GetPhysicalDeviceSurfaceSupportKHR) \
        X(GetPhysicalDeviceSurfaceCapabilitiesKHR) \
        X(GetPhysicalDeviceSurfaceFormatsKHR) \
        X(CreateDevice) \
        X(GetDeviceProcAddr) \
        X(DestroySurfaceKHR)

#define VK_DEVICE_FUNCTIONS(X) \
        X(DestroyDevice) \
        X(GetDeviceQueue) \
        X(DeviceWaitIdle) \
        X(QueueWaitIdle) \
        X(CreateSwapchainKHR) \
        X(DestroySwapchainKHR) \
        X(GetSwapchainImagesKHR) \
        X(AcquireNextImageKHR) \
        X(QueuePresentKHR) \
        X(QueueSubmit) \
        X(CreateImageView) \
        X(DestroyImageView) \
        X(CreateFramebuffer) \
        X(DestroyFramebuffer) \
        X(CreateRenderPass) \
        X(DestroyRenderPass) \
        X(CreateShaderModule) \
        X(DestroyShaderModule) \
        X(CreatePipelineLayout) \
        X(DestroyPipelineLayout) \
        X(CreateGraphicsPipelines) \
        X(DestroyPipeline) \
        X(CreateDescriptorSetLayout) \
        X(DestroyDescriptorSetLayout) \
        X(CreateDescriptorPool) \
        X(DestroyDescriptorPool) \
        X(AllocateDescriptorSets) \
        X(UpdateDescriptorSets) \
        X(CreateSampler) \
        X(DestroySampler) \
        X(CreateImage) \
        X(DestroyImage) \
        X(GetImageMemoryRequirements) \
        X(BindImageMemory) \
        X(CreateBuffer) \
        X(DestroyBuffer) \
        X(GetBufferMemoryRequirements) \
        X(BindBufferMemory) \
        X(AllocateMemory) \
        X(FreeMemory) \
        X(MapMemory) \
        X(CreateCommandPool) \
        X(DestroyCommandPool) \
        X(AllocateCommandBuffers) \
        X(BeginCommandBuffer) \
        X(EndCommandBuffer) \
        X(CreateFence) \
        X(DestroyFence) \
        X(WaitForFences) \
        X(ResetFences) \
        X(CreateSemaphore) \
        X(DestroySemaphore) \
        X(CmdPipelineBarrier) \
        X(CmdCopyBufferToImage) \
        X(CmdCopyImageToBuffer) \
        X(CmdCopyImage) \
        X(CmdBlitImage) \
        X(CmdBeginRenderPass) \
        X(CmdEndRenderPass) \
        X(CmdBindPipeline) \
        X(CmdBindDescriptorSets) \
        X(CmdBindVertexBuffers) \
        X(CmdBindIndexBuffer) \
        X(CmdPushConstants) \
        X(CmdSetViewport) \
        X(CmdSetScissor) \
        X(CmdDrawIndexed)
/* clang-format on */

#endif
