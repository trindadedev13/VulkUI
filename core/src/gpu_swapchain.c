/* SPDX-License-Identifier: GPL-3.0-only */
#include "gpu.h"

void vulkui_gpu_destroy_images(VulkUIGPU *vk)
{
        uint32_t i;
        for (i = 0; i < vk->image_count; ++i) {
                vk->DestroyFramebuffer(vk->dev, vk->framebuffers[i], NULL);
                vk->DestroyImageView(vk->dev, vk->views[i], NULL);
                vk->DestroySemaphore(vk->dev, vk->rendered[i], NULL);
                vk->framebuffers[i] = VK_NULL_HANDLE;
                vk->views[i] = VK_NULL_HANDLE;
                vk->rendered[i] = VK_NULL_HANDLE;
        }
        vk->image_count = 0;
}

static VkCompositeAlphaFlagBitsKHR
pick_alpha(VulkUIGPU *vk, VkCompositeAlphaFlagsKHR supported)
{
        VkCompositeAlphaFlagBitsKHR wanted =
                vk->transparent ? VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR :
                                  VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;

        if (supported & wanted)
                return wanted;
        /* in Android the window decides */
        if (supported & VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR)
                return VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR;
        vk->transparent = false; /* it would be black */
        return VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
}

bool vulkui_gpu_create_swapchain(VulkUIGPU *vk)
{
        VkSurfaceCapabilitiesKHR caps;
        VkSwapchainCreateInfoKHR info = {
                .sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
                .surface = vk->surface,
                .imageFormat = vk->format.format,
                .imageColorSpace = vk->format.colorSpace,
                .imageArrayLayers = 1,
                .imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,
                .imageSharingMode = VK_SHARING_MODE_EXCLUSIVE,
                .presentMode = VK_PRESENT_MODE_FIFO_KHR,
                .clipped = VK_TRUE,
                .oldSwapchain = vk->swapchain
        };
        VkSemaphoreCreateInfo si = {
                .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO
        };
        VkSwapchainKHR fresh = VK_NULL_HANDLE;
        VkResult r;
        uint32_t i, n;

        vk->DeviceWaitIdle(vk->dev);
        VK_TRY(vk->GetPhysicalDeviceSurfaceCapabilitiesKHR(vk->gpu, vk->surface,
                                                           &caps),
               "vkGetPhysicalDeviceSurfaceCapabilitiesKHR");

        vk->extent = caps.currentExtent;
        if (vk->sized || vk->extent.width == UINT32_MAX) {
                vk->extent.width = vk->width;
                vk->extent.height = vk->height;
        }
        if (vk->extent.width == 0 || vk->extent.height == 0)
                return vulkui_gpu_fail(vk, "Window without size", 0);

        info.imageExtent = vk->extent;
        info.minImageCount = caps.minImageCount + 1;
        if (caps.maxImageCount && info.minImageCount > caps.maxImageCount)
                info.minImageCount = caps.maxImageCount;
        /* IDENTITY: Android rotates the image for us when needed */
        info.preTransform =
                caps.supportedTransforms &
                                VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR ?
                        VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR :
                        caps.currentTransform;
        info.compositeAlpha = pick_alpha(vk, caps.supportedCompositeAlpha);
        if (vk->capture)
                info.imageUsage |= VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
        /* Only for who has glasses: it may be slower. The smaller versions can
         * always be made of these formats. */
        vk->readable =
                vk->glass &&
                (caps.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_SRC_BIT) &&
                (vk->format.format == VK_FORMAT_R8G8B8A8_UNORM ||
                 vk->format.format == VK_FORMAT_B8G8R8A8_UNORM);
        if (vk->readable)
                info.imageUsage |= VK_IMAGE_USAGE_TRANSFER_SRC_BIT;

        r = vk->CreateSwapchainKHR(vk->dev, &info, NULL, &fresh);
        vulkui_gpu_destroy_images(vk);
        vk->DestroySwapchainKHR(vk->dev, vk->swapchain, NULL);
        vk->swapchain = fresh;
        VK_TRY(r, "vkCreateSwapchainKHR");

        VK_TRY(vk->GetSwapchainImagesKHR(vk->dev, vk->swapchain, &n, NULL),
               "vkGetSwapchainImagesKHR");
        if (n > MAX_IMAGES)
                return vulkui_gpu_fail(vk, "Too many swapchain images",
                                       (VkResult)n);
        VK_TRY(vk->GetSwapchainImagesKHR(vk->dev, vk->swapchain, &n,
                                         vk->images),
               "vkGetSwapchainImagesKHR");
        vk->image_count = n;

        for (i = 0; i < n; ++i) {
                VkFramebufferCreateInfo fi = {
                        .sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
                        .renderPass = vk->render_passes[0][0],
                        .attachmentCount = 1,
                        .pAttachments = &vk->views[i],
                        .width = vk->extent.width,
                        .height = vk->extent.height,
                        .layers = 1
                };
                vk->views[i] = vulkui_gpu_create_view(vk, vk->images[i],
                                                      vk->format.format);
                if (!vk->views[i])
                        return vulkui_gpu_fail(vk, "vkCreateImageView", 0);
                VK_TRY(vk->CreateFramebuffer(vk->dev, &fi, NULL,
                                             &vk->framebuffers[i]),
                       "vkCreateFramebuffer");
                VK_TRY(vk->CreateSemaphore(vk->dev, &si, NULL,
                                           &vk->rendered[i]),
                       "vkCreateSemaphore");
        }
        vk->rebuild = false;
        if (!vk->readable) {
                vulkui_gpu_destroy_backdrop(vk);
                return true;
        }
        return vulkui_gpu_create_backdrop(vk);
}
