#include <jni.h>
#include <android/native_window.h>
#include <android/native_window_jni.h>
#include <vulkan/vulkan.h>
#include <vulkan/vulkan_android.h>

#include <algorithm>
#include <cstdint>
#include <sstream>
#include <string>
#include <vector>

namespace {
struct State {
    VkInstance instance = VK_NULL_HANDLE;
    VkSurfaceKHR surface = VK_NULL_HANDLE;
    VkDevice device = VK_NULL_HANDLE;
    VkSwapchainKHR swapchain = VK_NULL_HANDLE;
    VkCommandPool commandPool = VK_NULL_HANDLE;
    VkCommandBuffer command = VK_NULL_HANDLE;
    VkSemaphore acquired = VK_NULL_HANDLE;
    VkSemaphore complete = VK_NULL_HANDLE;
    VkFence fence = VK_NULL_HANDLE;
    VkQueue queue = VK_NULL_HANDLE;
    ANativeWindow* window = nullptr;
    uint32_t imageCount = 0;
    uint32_t width = 0;
    uint32_t height = 0;
    bool surfaceCreated = false;
    bool deviceCreated = false;
    bool swapchainCreated = false;
    bool submitted = false;
    bool presented = false;
    int result = VK_SUCCESS;
};

std::string json(const State& s, const char* status) {
    std::ostringstream o;
    o << "{"
      << "\"component\":\"FLG-Forge-Build08\","
      << "\"status\":\"" << status << "\","
      << "\"surface_created\":" << (s.surfaceCreated ? "true" : "false") << ","
      << "\"logical_device_created\":" << (s.deviceCreated ? "true" : "false") << ","
      << "\"swapchain_created\":" << (s.swapchainCreated ? "true" : "false") << ","
      << "\"command_submitted\":" << (s.submitted ? "true" : "false") << ","
      << "\"frame_presented\":" << (s.presented ? "true" : "false") << ","
      << "\"swapchain_images\":" << s.imageCount << ","
      << "\"width\":" << s.width << ","
      << "\"height\":" << s.height << ","
      << "\"vk_result\":" << s.result << ","
      << "\"gpu_dispatch_enabled\":false,"
      << "\"gpu_workloads_submitted\":false"
      << "}";
    return o.str();
}

jstring toJava(JNIEnv* env, const std::string& value) {
    return env->NewStringUTF(value.c_str());
}

void cleanup(State& s) {
    if (s.device != VK_NULL_HANDLE) {
        vkDeviceWaitIdle(s.device);
        if (s.fence) vkDestroyFence(s.device, s.fence, nullptr);
        if (s.acquired) vkDestroySemaphore(s.device, s.acquired, nullptr);
        if (s.complete) vkDestroySemaphore(s.device, s.complete, nullptr);
        if (s.commandPool) vkDestroyCommandPool(s.device, s.commandPool, nullptr);
        if (s.swapchain) vkDestroySwapchainKHR(s.device, s.swapchain, nullptr);
        vkDestroyDevice(s.device, nullptr);
    }
    if (s.instance != VK_NULL_HANDLE) {
        if (s.surface) vkDestroySurfaceKHR(s.instance, s.surface, nullptr);
        vkDestroyInstance(s.instance, nullptr);
    }
    if (s.window) ANativeWindow_release(s.window);
}

bool makeSemaphore(VkDevice d, VkSemaphore* out) {
    VkSemaphoreCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
    return vkCreateSemaphore(d, &info, nullptr, out) == VK_SUCCESS;
}

}  // namespace

extern "C" JNIEXPORT jstring JNICALL
Java_com_factoryline_flgforge_FlgFirstFrame_nativeRenderAndPresent(
    JNIEnv* env, jclass, jobject androidSurface) {

    State s;
    const char* status = "initialization_failed";

    if (!androidSurface)
        return toJava(env, json(s, "surface_argument_missing"));

    s.window = ANativeWindow_fromSurface(env, androidSurface);
    if (!s.window)
        return toJava(env, json(s, "native_window_unavailable"));

    do {
        const char* instanceExtensions[] = {
            VK_KHR_SURFACE_EXTENSION_NAME,
            VK_KHR_ANDROID_SURFACE_EXTENSION_NAME
        };

        VkApplicationInfo app{};
        app.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
        app.pApplicationName = "FLG Forge";
        app.applicationVersion = VK_MAKE_VERSION(1, 0, 0);
        app.pEngineName = "FLG Runtime";
        app.engineVersion = VK_MAKE_VERSION(1, 0, 0);
        app.apiVersion = VK_API_VERSION_1_0;

        VkInstanceCreateInfo ici{};
        ici.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
        ici.pApplicationInfo = &app;
        ici.enabledExtensionCount = 2;
        ici.ppEnabledExtensionNames = instanceExtensions;

        s.result = vkCreateInstance(&ici, nullptr, &s.instance);
        if (s.result != VK_SUCCESS) { status = "instance_creation_failed"; break; }

        auto createSurface = reinterpret_cast<PFN_vkCreateAndroidSurfaceKHR>(
            vkGetInstanceProcAddr(s.instance, "vkCreateAndroidSurfaceKHR"));
        if (!createSurface) { status = "android_surface_extension_missing"; break; }

        VkAndroidSurfaceCreateInfoKHR asi{};
        asi.sType = VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR;
        asi.window = s.window;
        s.result = createSurface(s.instance, &asi, nullptr, &s.surface);
        if (s.result != VK_SUCCESS) { status = "surface_creation_failed"; break; }
        s.surfaceCreated = true;

        uint32_t physicalCount = 0;
        s.result = vkEnumeratePhysicalDevices(s.instance, &physicalCount, nullptr);
        if (s.result != VK_SUCCESS || physicalCount == 0) {
            status = "no_physical_devices"; break;
        }

        std::vector<VkPhysicalDevice> physicals(physicalCount);
        s.result = vkEnumeratePhysicalDevices(
            s.instance, &physicalCount, physicals.data());
        if (s.result != VK_SUCCESS) { status = "physical_device_query_failed"; break; }

        VkPhysicalDevice physical = VK_NULL_HANDLE;
        uint32_t queueIndex = UINT32_MAX;

        for (auto candidate : physicals) {
            uint32_t extensionCount = 0;
            if (vkEnumerateDeviceExtensionProperties(
                    candidate, nullptr, &extensionCount, nullptr) != VK_SUCCESS)
                continue;

            std::vector<VkExtensionProperties> extensions(extensionCount);
            if (vkEnumerateDeviceExtensionProperties(
                    candidate, nullptr, &extensionCount, extensions.data()) != VK_SUCCESS)
                continue;

            bool swapchainExtension = false;
            for (const auto& ext : extensions) {
                if (std::string(ext.extensionName) == VK_KHR_SWAPCHAIN_EXTENSION_NAME)
                    swapchainExtension = true;
            }
            if (!swapchainExtension) continue;

            uint32_t queueCount = 0;
            vkGetPhysicalDeviceQueueFamilyProperties(candidate, &queueCount, nullptr);
            std::vector<VkQueueFamilyProperties> queues(queueCount);
            vkGetPhysicalDeviceQueueFamilyProperties(candidate, &queueCount, queues.data());

            for (uint32_t i = 0; i < queueCount; ++i) {
                VkBool32 canPresent = VK_FALSE;
                if (queues[i].queueCount == 0 ||
                    ((queues[i].queueFlags & (VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT)) != (VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT)))
                    continue;

                VkResult support = vkGetPhysicalDeviceSurfaceSupportKHR(
                    candidate, i, s.surface, &canPresent);
                if (support == VK_SUCCESS && canPresent) {
                    physical = candidate;
                    queueIndex = i;
                    break;
                }
            }
            if (physical != VK_NULL_HANDLE) break;
        }

        if (physical == VK_NULL_HANDLE) {
            status = "no_transfer_capable_present_queue"; break;
        }

        VkSurfaceCapabilitiesKHR caps{};
        s.result = vkGetPhysicalDeviceSurfaceCapabilitiesKHR(
            physical, s.surface, &caps);
        if (s.result != VK_SUCCESS) { status = "surface_capabilities_failed"; break; }

        const VkImageUsageFlags requiredUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
        if ((caps.supportedUsageFlags & requiredUsage) != requiredUsage) {
            status = "surface_transfer_destination_unsupported"; break;
        }

        uint32_t formatCount = 0;
        s.result = vkGetPhysicalDeviceSurfaceFormatsKHR(
            physical, s.surface, &formatCount, nullptr);
        if (s.result != VK_SUCCESS || formatCount == 0) {
            status = "surface_formats_unavailable"; break;
        }
        std::vector<VkSurfaceFormatKHR> formats(formatCount);
        s.result = vkGetPhysicalDeviceSurfaceFormatsKHR(
            physical, s.surface, &formatCount, formats.data());
        if (s.result != VK_SUCCESS) { status = "surface_format_query_failed"; break; }

        uint32_t modeCount = 0;
        s.result = vkGetPhysicalDeviceSurfacePresentModesKHR(
            physical, s.surface, &modeCount, nullptr);
        if (s.result != VK_SUCCESS || modeCount == 0) {
            status = "present_modes_unavailable"; break;
        }
        std::vector<VkPresentModeKHR> modes(modeCount);
        s.result = vkGetPhysicalDeviceSurfacePresentModesKHR(
            physical, s.surface, &modeCount, modes.data());
        if (s.result != VK_SUCCESS) { status = "present_mode_query_failed"; break; }

        VkSurfaceFormatKHR chosenFormat = formats.front();
        for (const auto& f : formats) {
            if (f.format == VK_FORMAT_R8G8B8A8_UNORM &&
                f.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
                chosenFormat = f;
                break;
            }
        }

        VkExtent2D extent = caps.currentExtent;
        if (extent.width == UINT32_MAX) {
            extent.width = static_cast<uint32_t>(ANativeWindow_getWidth(s.window));
            extent.height = static_cast<uint32_t>(ANativeWindow_getHeight(s.window));
            extent.width = std::max(caps.minImageExtent.width,
                std::min(extent.width, caps.maxImageExtent.width));
            extent.height = std::max(caps.minImageExtent.height,
                std::min(extent.height, caps.maxImageExtent.height));
        }
        s.width = extent.width;
        s.height = extent.height;
        if (!s.width || !s.height) { status = "invalid_surface_extent"; break; }

        const float priority = 1.0f;
        VkDeviceQueueCreateInfo qci{};
        qci.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
        qci.queueFamilyIndex = queueIndex;
        qci.queueCount = 1;
        qci.pQueuePriorities = &priority;

        const char* deviceExtensions[] = {VK_KHR_SWAPCHAIN_EXTENSION_NAME};
        VkDeviceCreateInfo dci{};
        dci.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
        dci.queueCreateInfoCount = 1;
        dci.pQueueCreateInfos = &qci;
        dci.enabledExtensionCount = 1;
        dci.ppEnabledExtensionNames = deviceExtensions;

        s.result = vkCreateDevice(physical, &dci, nullptr, &s.device);
        if (s.result != VK_SUCCESS) { status = "logical_device_creation_failed"; break; }
        s.deviceCreated = true;
        vkGetDeviceQueue(s.device, queueIndex, 0, &s.queue);

        uint32_t desiredImages = std::max(caps.minImageCount, 2u);
        if (caps.maxImageCount && desiredImages > caps.maxImageCount)
            desiredImages = caps.maxImageCount;

        VkCompositeAlphaFlagBitsKHR alpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
        const VkCompositeAlphaFlagBitsKHR alphaOptions[] = {
            VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
            VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR,
            VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR,
            VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR
        };
        for (auto option : alphaOptions) {
            if (caps.supportedCompositeAlpha & option) { alpha = option; break; }
        }

        VkSwapchainCreateInfoKHR sci{};
        sci.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
        sci.surface = s.surface;
        sci.minImageCount = desiredImages;
        sci.imageFormat = chosenFormat.format;
        sci.imageColorSpace = chosenFormat.colorSpace;
        sci.imageExtent = extent;
        sci.imageArrayLayers = 1;
        sci.imageUsage = requiredUsage;
        sci.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
        sci.preTransform = caps.currentTransform;
        sci.compositeAlpha = alpha;
        sci.presentMode = VK_PRESENT_MODE_FIFO_KHR;
        sci.clipped = VK_TRUE;

        s.result = vkCreateSwapchainKHR(s.device, &sci, nullptr, &s.swapchain);
        if (s.result != VK_SUCCESS) { status = "swapchain_creation_failed"; break; }
        s.swapchainCreated = true;

        s.result = vkGetSwapchainImagesKHR(
            s.device, s.swapchain, &s.imageCount, nullptr);
        if (s.result != VK_SUCCESS || !s.imageCount) {
            status = "swapchain_image_enumeration_failed"; break;
        }
        std::vector<VkImage> images(s.imageCount);
        s.result = vkGetSwapchainImagesKHR(
            s.device, s.swapchain, &s.imageCount, images.data());
        if (s.result != VK_SUCCESS) { status = "swapchain_image_query_failed"; break; }

        if (!makeSemaphore(s.device, &s.acquired) ||
            !makeSemaphore(s.device, &s.complete)) {
            status = "semaphore_creation_failed"; break;
        }

        VkFenceCreateInfo fci{};
        fci.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
        s.result = vkCreateFence(s.device, &fci, nullptr, &s.fence);
        if (s.result != VK_SUCCESS) { status = "fence_creation_failed"; break; }

        VkCommandPoolCreateInfo pci{};
        pci.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
        pci.queueFamilyIndex = queueIndex;
        s.result = vkCreateCommandPool(s.device, &pci, nullptr, &s.commandPool);
        if (s.result != VK_SUCCESS) { status = "command_pool_creation_failed"; break; }

        VkCommandBufferAllocateInfo cai{};
        cai.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
        cai.commandPool = s.commandPool;
        cai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        cai.commandBufferCount = 1;
        s.result = vkAllocateCommandBuffers(s.device, &cai, &s.command);
        if (s.result != VK_SUCCESS) { status = "command_buffer_allocation_failed"; break; }

        uint32_t imageIndex = 0;
        s.result = vkAcquireNextImageKHR(
            s.device, s.swapchain, UINT64_MAX, s.acquired, VK_NULL_HANDLE, &imageIndex);
        if (s.result != VK_SUCCESS && s.result != VK_SUBOPTIMAL_KHR) {
            status = "swapchain_image_acquisition_failed"; break;
        }

        VkCommandBufferBeginInfo begin{};
        begin.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
        begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        s.result = vkBeginCommandBuffer(s.command, &begin);
        if (s.result != VK_SUCCESS) { status = "command_buffer_begin_failed"; break; }

        VkImageMemoryBarrier toTransfer{};
        toTransfer.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        toTransfer.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        toTransfer.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        toTransfer.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        toTransfer.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        toTransfer.image = images[imageIndex];
        toTransfer.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        toTransfer.subresourceRange.levelCount = 1;
        toTransfer.subresourceRange.layerCount = 1;
        toTransfer.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;

        vkCmdPipelineBarrier(s.command, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
            VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr,
            1, &toTransfer);

        VkClearColorValue clear{};
        clear.float32[0] = 0.035f;
        clear.float32[1] = 0.005f;
        clear.float32[2] = 0.012f;
        clear.float32[3] = 1.0f;
        VkImageSubresourceRange range{};
        range.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        range.levelCount = 1;
        range.layerCount = 1;
        vkCmdClearColorImage(s.command, images[imageIndex],
            VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &clear, 1, &range);

        VkImageMemoryBarrier toPresent{};
        toPresent.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        toPresent.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        toPresent.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        toPresent.newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
        toPresent.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        toPresent.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        toPresent.image = images[imageIndex];
        toPresent.subresourceRange = range;

        vkCmdPipelineBarrier(s.command, VK_PIPELINE_STAGE_TRANSFER_BIT,
            VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, 0, 0, nullptr, 0, nullptr,
            1, &toPresent);

        s.result = vkEndCommandBuffer(s.command);
        if (s.result != VK_SUCCESS) { status = "command_buffer_end_failed"; break; }

        const VkPipelineStageFlags waitStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
        VkSubmitInfo submit{};
        submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
        submit.waitSemaphoreCount = 1;
        submit.pWaitSemaphores = &s.acquired;
        submit.pWaitDstStageMask = &waitStage;
        submit.commandBufferCount = 1;
        submit.pCommandBuffers = &s.command;
        submit.signalSemaphoreCount = 1;
        submit.pSignalSemaphores = &s.complete;

        s.result = vkQueueSubmit(s.queue, 1, &submit, s.fence);
        if (s.result != VK_SUCCESS) { status = "queue_submission_failed"; break; }
        s.submitted = true;

        s.result = vkWaitForFences(s.device, 1, &s.fence, VK_TRUE, UINT64_MAX);
        if (s.result != VK_SUCCESS) { status = "frame_completion_wait_failed"; break; }

        VkPresentInfoKHR present{};
        present.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
        present.waitSemaphoreCount = 1;
        present.pWaitSemaphores = &s.complete;
        present.swapchainCount = 1;
        present.pSwapchains = &s.swapchain;
        present.pImageIndices = &imageIndex;

        s.result = vkQueuePresentKHR(s.queue, &present);
        if (s.result == VK_SUCCESS || s.result == VK_SUBOPTIMAL_KHR) {
            s.presented = true;
            status = "clear_frame_presented";
        } else {
            status = "queue_presentation_failed";
        }
    } while (false);

    cleanup(s);
    return toJava(env, json(s, status));
}

#include "flg_android_indirect.inc"
