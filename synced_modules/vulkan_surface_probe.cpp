#include <jni.h>
#include <android/native_window.h>
#include <android/native_window_jni.h>
#include <vulkan/vulkan.h>
#include <vulkan/vulkan_android.h>

#include <sstream>
#include <string>
#include <vector>

namespace {

std::string result(const char* status, bool surface, bool present,
                   uint32_t devices, uint32_t formats, uint32_t modes) {
    std::ostringstream out;
    out << "{"
        << "\"component\":\"FLG-Android-Vulkan-Surface\","
        << "\"status\":\"" << status << "\","
        << "\"surface_created\":" << (surface ? "true" : "false") << ","
        << "\"presentation_supported\":" << (present ? "true" : "false") << ","
        << "\"physical_devices_found\":" << devices << ","
        << "\"surface_formats_found\":" << formats << ","
        << "\"present_modes_found\":" << modes << ","
        << "\"swapchain_created\":false,"
        << "\"frame_presented\":false,"
        << "\"gpu_dispatch_enabled\":false,"
        << "\"gpu_workloads_submitted\":false"
        << "}";
    return out.str();
}

jstring javaString(JNIEnv* env, const std::string& value) {
    return env->NewStringUTF(value.c_str());
}

}  // namespace

extern "C" JNIEXPORT jstring JNICALL
Java_com_factoryline_flgforge_VulkanSurfaceProbe_nativeProbeSurface(
    JNIEnv* env, jclass, jobject javaSurface) {

    if (javaSurface == nullptr) {
        return javaString(env, result("surface_argument_missing", false,
                                      false, 0, 0, 0));
    }

    ANativeWindow* window = ANativeWindow_fromSurface(env, javaSurface);
    if (window == nullptr) {
        return javaString(env, result("native_window_unavailable", false,
                                      false, 0, 0, 0));
    }

    VkInstance instance = VK_NULL_HANDLE;
    VkSurfaceKHR surface = VK_NULL_HANDLE;
    bool surfaceCreated = false;
    bool presentationSupported = false;
    uint32_t physicalCount = 0;
    uint32_t formatCount = 0;
    uint32_t modeCount = 0;
    const char* status = "initialization_failed";

    const char* extensions[] = {
        VK_KHR_SURFACE_EXTENSION_NAME,
        VK_KHR_ANDROID_SURFACE_EXTENSION_NAME
    };

    VkApplicationInfo appInfo{};
    appInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    appInfo.pApplicationName = "FLG Forge";
    appInfo.applicationVersion = VK_MAKE_VERSION(1, 0, 0);
    appInfo.pEngineName = "FLG Runtime";
    appInfo.engineVersion = VK_MAKE_VERSION(1, 0, 0);
    appInfo.apiVersion = VK_API_VERSION_1_0;

    VkInstanceCreateInfo instanceInfo{};
    instanceInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    instanceInfo.pApplicationInfo = &appInfo;
    instanceInfo.enabledExtensionCount = 2;
    instanceInfo.ppEnabledExtensionNames = extensions;

    VkResult vr = vkCreateInstance(&instanceInfo, nullptr, &instance);
    if (vr != VK_SUCCESS) {
        status = "vkCreateInstance_failed";
        goto cleanup;
    }

    {
        VkAndroidSurfaceCreateInfoKHR surfaceInfo{};
        surfaceInfo.sType =
            VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR;
        surfaceInfo.window = window;

        auto createSurface =
            reinterpret_cast<PFN_vkCreateAndroidSurfaceKHR>(
                vkGetInstanceProcAddr(instance,
                                      "vkCreateAndroidSurfaceKHR"));

        if (createSurface == nullptr ||
            createSurface(instance, &surfaceInfo, nullptr, &surface)
                != VK_SUCCESS) {
            status = "android_surface_creation_failed";
            goto cleanup;
        }
        surfaceCreated = true;
    }

    if (vkEnumeratePhysicalDevices(instance, &physicalCount, nullptr)
            != VK_SUCCESS || physicalCount == 0) {
        status = "no_vulkan_physical_devices";
        goto cleanup;
    }

    {
        std::vector<VkPhysicalDevice> devices(physicalCount);
        if (vkEnumeratePhysicalDevices(instance, &physicalCount,
                                        devices.data()) != VK_SUCCESS) {
            status = "physical_device_enumeration_failed";
            goto cleanup;
        }

        for (VkPhysicalDevice device : devices) {
            uint32_t queueCount = 0;
            vkGetPhysicalDeviceQueueFamilyProperties(
                device, &queueCount, nullptr);
            if (queueCount == 0) continue;

            std::vector<VkQueueFamilyProperties> queues(queueCount);
            vkGetPhysicalDeviceQueueFamilyProperties(
                device, &queueCount, queues.data());

            for (uint32_t i = 0; i < queueCount; ++i) {
                if (queues[i].queueCount == 0) continue;

                VkBool32 supported = VK_FALSE;
                if (vkGetPhysicalDeviceSurfaceSupportKHR(
                        device, i, surface, &supported) != VK_SUCCESS) {
                    continue;
                }
                if (supported != VK_TRUE) continue;

                uint32_t f = 0;
                uint32_t m = 0;
                if (vkGetPhysicalDeviceSurfaceFormatsKHR(
                        device, surface, &f, nullptr) != VK_SUCCESS) {
                    continue;
                }
                if (vkGetPhysicalDeviceSurfacePresentModesKHR(
                        device, surface, &m, nullptr) != VK_SUCCESS) {
                    continue;
                }

                VkSurfaceCapabilitiesKHR capabilities{};
                if (vkGetPhysicalDeviceSurfaceCapabilitiesKHR(
                        device, surface, &capabilities) != VK_SUCCESS) {
                    continue;
                }

                formatCount = f;
                modeCount = m;
                presentationSupported = (f > 0 && m > 0);
                if (presentationSupported) {
                    status = "surface_and_presentation_support_verified";
                    goto cleanup;
                }
            }
        }
        status = "surface_created_no_present_queue";
    }

cleanup:
    if (instance != VK_NULL_HANDLE && surface != VK_NULL_HANDLE) {
        vkDestroySurfaceKHR(instance, surface, nullptr);
    }
    if (instance != VK_NULL_HANDLE) {
        vkDestroyInstance(instance, nullptr);
    }
    ANativeWindow_release(window);

    return javaString(env, result(status, surfaceCreated,
                                  presentationSupported, physicalCount,
                                  formatCount, modeCount));
}
