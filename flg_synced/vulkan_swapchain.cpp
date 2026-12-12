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
std::string report(const char* status, bool surface, bool device,
                   bool swapchain, bool acquired, uint32_t images,
                   uint32_t width, uint32_t height, int result) {
    std::ostringstream s;
    s << "{\"component\":\"FLG-Forge-Build07\","
      << "\"status\":\"" << status << "\","
      << "\"surface_created\":" << (surface ? "true" : "false") << ","
      << "\"logical_device_created\":" << (device ? "true" : "false") << ","
      << "\"swapchain_created\":" << (swapchain ? "true" : "false") << ","
      << "\"image_acquired\":" << (acquired ? "true" : "false") << ","
      << "\"image_count\":" << images << ","
      << "\"width\":" << width << ",\"height\":" << height << ","
      << "\"vk_result\":" << result << ","
      << "\"frame_submitted\":false,\"frame_presented\":false,"
      << "\"gpu_dispatch_enabled\":false,"
      << "\"gpu_workloads_submitted\":false}";
    return s.str();
}
jstring js(JNIEnv* e, const std::string& s) { return e->NewStringUTF(s.c_str()); }

bool extensionAvailable(VkPhysicalDevice p, const char* name) {
    uint32_t n = 0;
    if (vkEnumerateDeviceExtensionProperties(p, nullptr, &n, nullptr) != VK_SUCCESS)
        return false;
    std::vector<VkExtensionProperties> ext(n);
    if (vkEnumerateDeviceExtensionProperties(p, nullptr, &n, ext.data()) != VK_SUCCESS)
        return false;
    for (const auto& x : ext)
        if (std::string(x.extensionName) == name) return true;
    return false;
}
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_factoryline_flgforge_VulkanSwapchain_nativeCreateAndAcquire(
    JNIEnv* env, jclass, jobject javaSurface) {

    if (!javaSurface)
        return js(env, report("surface_argument_missing", false, false,
                              false, false, 0, 0, 0, VK_ERROR_SURFACE_LOST_KHR));

    ANativeWindow* window = ANativeWindow_fromSurface(env, javaSurface);
    if (!window)
        return js(env, report("native_window_unavailable", false, false,
                              false, false, 0, 0, 0, VK_ERROR_SURFACE_LOST_KHR));

    VkInstance instance = VK_NULL_HANDLE;
    VkSurfaceKHR surface = VK_NULL_HANDLE;
    VkDevice device = VK_NULL_HANDLE;
    VkSwapchainKHR swapchain = VK_NULL_HANDLE;
    VkSemaphore semaphore = VK_NULL_HANDLE;
    VkPhysicalDevice physical = VK_NULL_HANDLE;
    VkQueue queue = VK_NULL_HANDLE;
    bool surfaceOK = false, deviceOK = false;
    bool swapchainOK = false, acquired = false;
    uint32_t imageCount = 0, width = 0, height = 0, queueIndex = UINT32_MAX;
    int result = VK_SUCCESS;
    const char* status = "initialization_failed";

    do {
        const char* ie[] = {
            VK_KHR_SURFACE_EXTENSION_NAME,
            VK_KHR_ANDROID_SURFACE_EXTENSION_NAME
        };
        VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
        app.pApplicationName = "FLG Forge";
        app.apiVersion = VK_API_VERSION_1_0;
        VkInstanceCreateInfo ici{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
        ici.pApplicationInfo = &app;
        ici.enabledExtensionCount = 2;
        ici.ppEnabledExtensionNames = ie;

        result = vkCreateInstance(&ici, nullptr, &instance);
        if (result != VK_SUCCESS) { status = "instance_creation_failed"; break; }

        auto createSurface = reinterpret_cast<PFN_vkCreateAndroidSurfaceKHR>(
            vkGetInstanceProcAddr(instance, "vkCreateAndroidSurfaceKHR"));
        if (!createSurface) { status = "android_surface_extension_missing"; break; }

        VkAndroidSurfaceCreateInfoKHR asi{
            VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR};
        asi.window = window;
        result = createSurface(instance, &asi, nullptr, &surface);
        if (result != VK_SUCCESS) { status = "surface_creation_failed"; break; }
        surfaceOK = true;

        uint32_t count = 0;
        result = vkEnumeratePhysicalDevices(instance, &count, nullptr);
        if (result != VK_SUCCESS || count == 0) {
            status = "no_physical_devices"; break;
        }
        std::vector<VkPhysicalDevice> devices(count);
        result = vkEnumeratePhysicalDevices(instance, &count, devices.data());
        if (result != VK_SUCCESS) { status = "device_enumeration_failed"; break; }

        for (auto candidate : devices) {
            if (!extensionAvailable(candidate, VK_KHR_SWAPCHAIN_EXTENSION_NAME))
                continue;
            uint32_t qn = 0;
            vkGetPhysicalDeviceQueueFamilyProperties(candidate, &qn, nullptr);
            std::vector<VkQueueFamilyProperties> q(qn);
            vkGetPhysicalDeviceQueueFamilyProperties(candidate, &qn, q.data());
            for (uint32_t i = 0; i < qn; ++i) {
                VkBool32 supported = VK_FALSE;
                if (q[i].queueCount &&
                    vkGetPhysicalDeviceSurfaceSupportKHR(
                        candidate, i, surface, &supported) == VK_SUCCESS &&
                    supported) {
                    physical = candidate;
                    queueIndex = i;
                    break;
                }
            }
            if (physical != VK_NULL_HANDLE) break;
        }
        if (physical == VK_NULL_HANDLE) {
            status = "no_swapchain_capable_present_queue"; break;
        }

        const float priority = 1.0f;
        VkDeviceQueueCreateInfo qci{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
        qci.queueFamilyIndex = queueIndex;
        qci.queueCount = 1;
        qci.pQueuePriorities = &priority;
        const char* de[] = {VK_KHR_SWAPCHAIN_EXTENSION_NAME};
        VkDeviceCreateInfo dci{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
        dci.queueCreateInfoCount = 1;
        dci.pQueueCreateInfos = &qci;
        dci.enabledExtensionCount = 1;
        dci.ppEnabledExtensionNames = de;
        result = vkCreateDevice(physical, &dci, nullptr, &device);
        if (result != VK_SUCCESS) { status = "logical_device_creation_failed"; break; }
        deviceOK = true;
        vkGetDeviceQueue(device, queueIndex, 0, &queue);

        VkSurfaceCapabilitiesKHR caps{};
        result = vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physical, surface, &caps);
        if (result != VK_SUCCESS) { status = "surface_capabilities_failed"; break; }

        uint32_t fn = 0, mn = 0;
        result = vkGetPhysicalDeviceSurfaceFormatsKHR(physical, surface, &fn, nullptr);
        if (result != VK_SUCCESS || !fn) { status = "surface_formats_unavailable"; break; }
        std::vector<VkSurfaceFormatKHR> formats(fn);
        result = vkGetPhysicalDeviceSurfaceFormatsKHR(
            physical, surface, &fn, formats.data());
        if (result != VK_SUCCESS) { status = "surface_format_query_failed"; break; }

        result = vkGetPhysicalDeviceSurfacePresentModesKHR(
            physical, surface, &mn, nullptr);
        if (result != VK_SUCCESS || !mn) { status = "present_modes_unavailable"; break; }
        std::vector<VkPresentModeKHR> modes(mn);
        result = vkGetPhysicalDeviceSurfacePresentModesKHR(
            physical, surface, &mn, modes.data());
        if (result != VK_SUCCESS) { status = "present_mode_query_failed"; break; }

        VkSurfaceFormatKHR format = formats.front();
        for (const auto& f : formats) {
            if (f.format == VK_FORMAT_R8G8B8A8_UNORM &&
                f.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
                format = f; break;
            }
        }
        VkPresentModeKHR mode = VK_PRESENT_MODE_FIFO_KHR;
        VkExtent2D extent = caps.currentExtent;
        if (extent.width == UINT32_MAX) {
            extent.width = static_cast<uint32_t>(ANativeWindow_getWidth(window));
            extent.height = static_cast<uint32_t>(ANativeWindow_getHeight(window));
            extent.width = std::clamp(extent.width,
                caps.minImageExtent.width, caps.maxImageExtent.width);
            extent.height = std::clamp(extent.height,
                caps.minImageExtent.height, caps.maxImageExtent.height);
        }
        width = extent.width;
        height = extent.height;
        if (!width || !height) { status = "invalid_surface_extent"; break; }

        uint32_t wanted = std::max(caps.minImageCount, 2u);
        if (caps.maxImageCount && wanted > caps.maxImageCount)
            wanted = caps.maxImageCount;

        VkCompositeAlphaFlagBitsKHR alpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
        const VkCompositeAlphaFlagBitsKHR choices[] = {
            VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
            VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR,
            VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR,
            VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR
        };
        for (auto choice : choices) {
            if (caps.supportedCompositeAlpha & choice) { alpha = choice; break; }
        }

        VkSwapchainCreateInfoKHR sci{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
        sci.surface = surface;
        sci.minImageCount = wanted;
        sci.imageFormat = format.format;
        sci.imageColorSpace = format.colorSpace;
        sci.imageExtent = extent;
        sci.imageArrayLayers = 1;
        sci.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
        if (!(caps.supportedUsageFlags & sci.imageUsage)) {
            sci.imageUsage = VK_IMAGE_USAGE_TRANSFER_DST_BIT;
            if (!(caps.supportedUsageFlags & sci.imageUsage)) {
                status = "no_supported_swapchain_image_usage"; break;
            }
        }
        sci.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
        sci.preTransform = caps.currentTransform;
        sci.compositeAlpha = alpha;
        sci.presentMode = mode;
        sci.clipped = VK_TRUE;

        result = vkCreateSwapchainKHR(device, &sci, nullptr, &swapchain);
        if (result != VK_SUCCESS) { status = "swapchain_creation_failed"; break; }
        swapchainOK = true;

        result = vkGetSwapchainImagesKHR(device, swapchain, &imageCount, nullptr);
        if (result != VK_SUCCESS || !imageCount) {
            status = "swapchain_image_enumeration_failed"; break;
        }
        std::vector<VkImage> images(imageCount);
        result = vkGetSwapchainImagesKHR(
            device, swapchain, &imageCount, images.data());
        if (result != VK_SUCCESS) { status = "swapchain_image_query_failed"; break; }

        VkSemaphoreCreateInfo semInfo{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        result = vkCreateSemaphore(device, &semInfo, nullptr, &semaphore);
        if (result != VK_SUCCESS) { status = "acquire_semaphore_creation_failed"; break; }

        uint32_t imageIndex = 0;
        result = vkAcquireNextImageKHR(
            device, swapchain, 1000000000ULL, semaphore, VK_NULL_HANDLE, &imageIndex);
        if (result == VK_SUCCESS || result == VK_SUBOPTIMAL_KHR) {
            acquired = true;
            status = "swapchain_created_image_acquired";
        } else {
            status = "swapchain_created_image_acquisition_failed";
        }
    } while (false);

    if (device != VK_NULL_HANDLE) {
        vkDeviceWaitIdle(device);
        if (semaphore != VK_NULL_HANDLE)
            vkDestroySemaphore(device, semaphore, nullptr);
        if (swapchain != VK_NULL_HANDLE)
            vkDestroySwapchainKHR(device, swapchain, nullptr);
        vkDestroyDevice(device, nullptr);
    }
    if (instance != VK_NULL_HANDLE) {
        if (surface != VK_NULL_HANDLE)
            vkDestroySurfaceKHR(instance, surface, nullptr);
        vkDestroyInstance(instance, nullptr);
    }
    ANativeWindow_release(window);

    return js(env, report(status, surfaceOK, deviceOK, swapchainOK,
                          acquired, imageCount, width, height, result));
}
