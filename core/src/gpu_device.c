/* SPDX-License-Identifier: GPL-3.0-only */
/* Instance, GPU, queue and surface format. */
#include "gpu.h"

#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#undef CreateSemaphore /* a macro for its own function */
#else
#include <dlfcn.h>
#endif

static PFN_vkGetInstanceProcAddr find_loader(void)
{
#ifdef _WIN32
        /* never unloaded: the driver does not like it, and it is only one */
        HMODULE lib = LoadLibraryA("vulkan-1.dll");

        return lib ? (PFN_vkGetInstanceProcAddr)(void (*)(void))GetProcAddress(
                             lib, "vkGetInstanceProcAddr") :
                     NULL;
#else
        static const char *const names[] = {
#ifdef __APPLE__
                "libvulkan.1.dylib", "libMoltenVK.dylib",
                "/usr/local/lib/libvulkan.1.dylib",
                "/opt/homebrew/lib/libvulkan.1.dylib"
#else
                "libvulkan.so", "libvulkan.so.1"
#endif
        };
        void *lib = NULL;
        size_t i;

        for (i = 0; i < sizeof names / sizeof *names && !lib; ++i)
                lib = dlopen(names[i], RTLD_NOW | RTLD_LOCAL);
        return lib ? (PFN_vkGetInstanceProcAddr)dlsym(lib,
                                                      "vkGetInstanceProcAddr") :
                     NULL;
#endif
}

#ifdef __APPLE__
static bool has_extension(PFN_vkGetInstanceProcAddr gipa, const char *name)
{
        VkExtensionProperties list[64];
        uint32_t n = 64, i;
        PFN_vkEnumerateInstanceExtensionProperties enumerate =
                (PFN_vkEnumerateInstanceExtensionProperties)gipa(
                        NULL, "vkEnumerateInstanceExtensionProperties");

        if (!enumerate || enumerate(NULL, &n, list) < 0)
                return false;
        for (i = 0; i < n; ++i)
                if (strcmp(list[i].extensionName, name) == 0)
                        return true;
        return false;
}
#endif

static bool create_instance(VulkUIGPU *vk, const VulkUISurface *p)
{
        PFN_vkGetInstanceProcAddr gipa;
        PFN_vkCreateInstance vkCreateInstance;
        const char *extensions[] = { VK_KHR_SURFACE_EXTENSION_NAME,
                                     p->extension, NULL, NULL };
        const char *layer = "VK_LAYER_KHRONOS_validation";
        VkApplicationInfo app = { .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
                                  .pEngineName = "VulkUI",
                                  .apiVersion = VK_API_VERSION_1_0 };
        VkInstanceCreateInfo info = {
                .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
                .pApplicationInfo = &app,
                .enabledExtensionCount = 2,
                .ppEnabledExtensionNames = extensions,
                .enabledLayerCount = p->validate ? 1 : 0,
                .ppEnabledLayerNames = &layer
        };

        gipa = p->loader ? p->loader : find_loader();
        if (!gipa)
                return vulkui_gpu_fail(vk, "This device has no Vulkan", 0);
#ifdef __APPLE__
        /* MoltenVK is only listed for who says to know that it does not have
         * all of Vulkan */
        if (has_extension(gipa, "VK_KHR_portability_enumeration")) {
                extensions[info.enabledExtensionCount++] =
                        "VK_KHR_portability_enumeration";
                info.flags = 1; /* ENUMERATE_PORTABILITY_BIT_KHR */
        }
        /* VK_KHR_portability_subset, of the device, needs it */
        if (has_extension(gipa, "VK_KHR_get_physical_device_properties2"))
                extensions[info.enabledExtensionCount++] =
                        "VK_KHR_get_physical_device_properties2";
#endif
        vkCreateInstance = (PFN_vkCreateInstance)gipa(NULL, "vkCreateInstance");
        if (!vkCreateInstance)
                return vulkui_gpu_fail(vk, "vkGetInstanceProcAddr", 0);
        VK_TRY(vkCreateInstance(&info, NULL, &vk->instance),
               "vkCreateInstance");

#define LOAD(n)                                         \
        vk->n = (PFN_vk##n)gipa(vk->instance, "vk" #n); \
        if (!vk->n)                                     \
                return vulkui_gpu_fail(vk, "vk" #n, 0);
        VK_INSTANCE_FUNCTIONS(LOAD)
#undef LOAD

        VK_TRY(p->create(vk->instance, gipa, p->arg, &vk->surface),
               "Surface creation");
        return true;
}

/* a device that has this extension demands that it is enabled */
static bool has_subset(VulkUIGPU *vk)
{
        VkExtensionProperties *list;
        uint32_t n = 0, i;
        bool found = false;

        vk->EnumerateDeviceExtensionProperties(vk->gpu, NULL, &n, NULL);
        list = calloc(n + 1, sizeof *list);
        if (list && vk->EnumerateDeviceExtensionProperties(vk->gpu, NULL, &n,
                                                           list) >= 0)
                for (i = 0; i < n && !found; ++i)
                        found = strcmp(list[i].extensionName,
                                       "VK_KHR_portability_subset") == 0;
        free(list);
        return found;
}

static bool create_device(VulkUIGPU *vk)
{
        VkPhysicalDevice fis[8];
        uint32_t n = 8, i, j;
        float prio = 1;
        const char *extensions[] = { VK_KHR_SWAPCHAIN_EXTENSION_NAME,
                                     "VK_KHR_portability_subset" };
        VkDeviceQueueCreateInfo qi = {
                .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
                .queueCount = 1,
                .pQueuePriorities = &prio
        };
        VkDeviceCreateInfo di = { .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
                                  .queueCreateInfoCount = 1,
                                  .pQueueCreateInfos = &qi,
                                  .ppEnabledExtensionNames = extensions };
        VkResult r = vk->EnumeratePhysicalDevices(vk->instance, &n, fis);

        if (r != VK_SUCCESS && r != VK_INCOMPLETE)
                return vulkui_gpu_fail(vk, "vkEnumeratePhysicalDevices", r);
        for (i = 0; i < n && !vk->gpu; ++i) {
                VkQueueFamilyProperties families[16];
                uint32_t nf = 16;
                vk->GetPhysicalDeviceQueueFamilyProperties(fis[i], &nf,
                                                           families);
                for (j = 0; j < nf; ++j) {
                        VkBool32 supported = VK_FALSE;
                        if (!(families[j].queueFlags & VK_QUEUE_GRAPHICS_BIT))
                                continue;
                        vk->GetPhysicalDeviceSurfaceSupportKHR(
                                fis[i], j, vk->surface, &supported);
                        if (supported) {
                                vk->gpu = fis[i];
                                vk->family = j;
                                break;
                        }
                }
        }
        if (!vk->gpu) {
                return vulkui_gpu_fail(
                        vk, "No Vulkan GPU can draw to this screen", 0);
        }

        vk->GetPhysicalDeviceMemoryProperties(vk->gpu, &vk->mem);
        qi.queueFamilyIndex = vk->family;
        di.enabledExtensionCount = has_subset(vk) ? 2 : 1;
        VK_TRY(vk->CreateDevice(vk->gpu, &di, NULL, &vk->dev),
               "vkCreateDevice");
#define LOAD(n)                                                     \
        vk->n = (PFN_vk##n)vk->GetDeviceProcAddr(vk->dev, "vk" #n); \
        if (!vk->n)                                                 \
                return vulkui_gpu_fail(vk, "vk" #n, 0);
        VK_DEVICE_FUNCTIONS(LOAD)
#undef LOAD
        vk->GetDeviceQueue(vk->dev, vk->family, 0, &vk->queue);
        return true;
}

static bool pick_format(VulkUIGPU *vk)
{
        VkSurfaceFormatKHR f[64];
        uint32_t n = 64, i;
        VkResult r = vk->GetPhysicalDeviceSurfaceFormatsKHR(vk->gpu,
                                                            vk->surface, &n, f);

        if ((r != VK_SUCCESS && r != VK_INCOMPLETE) || n == 0)
                return vulkui_gpu_fail(
                        vk, "vkGetPhysicalDeviceSurfaceFormatsKHR", r);
        vk->format = f[0];
        /* UNORM: colors are already sRGB and must reach the screen unchanged */
        for (i = 0; i < n; ++i) {
                if ((f[i].format == VK_FORMAT_R8G8B8A8_UNORM ||
                     f[i].format == VK_FORMAT_B8G8R8A8_UNORM) &&
                    f[i].colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
                        vk->format = f[i];
                        break;
                }
        }
        return true;
}

bool vulkui_gpu_open_device(VulkUIGPU *vk, const VulkUISurface *p)
{
        return create_instance(vk, p) && create_device(vk) && pick_format(vk);
}
