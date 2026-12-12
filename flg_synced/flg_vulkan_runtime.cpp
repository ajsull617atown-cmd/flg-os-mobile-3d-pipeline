#include <iostream>
#include <vector>
#include <string>
#include <cstdint>

#ifdef FLG_HAS_VULKAN
#include <vulkan/vulkan.h>
#endif

namespace flg {

struct DeviceReport {
    std::string name = "unavailable";
    uint32_t apiVersion = 0;
    uint32_t queueFamilies = 0;
    bool graphicsQueue = false;
    bool computeQueue = false;
};

#ifdef FLG_HAS_VULKAN

DeviceReport discoverDevice() {
    DeviceReport report;
    VkApplicationInfo app{};
    app.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    app.pApplicationName = "FLG-OS";
    app.applicationVersion = VK_MAKE_VERSION(1, 0, 0);
    app.pEngineName = "FLG Vulkan Runtime";
    app.engineVersion = VK_MAKE_VERSION(1, 0, 0);
    app.apiVersion = VK_API_VERSION_1_0;

    VkInstanceCreateInfo create{};
    create.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    create.pApplicationInfo = &app;

    VkInstance instance = VK_NULL_HANDLE;
    VkResult result = vkCreateInstance(&create, nullptr, &instance);
    if (result != VK_SUCCESS) {
        report.name = "vkCreateInstance failed";
        return report;
    }

    uint32_t count = 0;
    vkEnumeratePhysicalDevices(instance, &count, nullptr);
    std::vector<VkPhysicalDevice> devices(count);
    if (count) vkEnumeratePhysicalDevices(instance, &count, devices.data());

    if (!devices.empty()) {
        VkPhysicalDeviceProperties properties{};
        vkGetPhysicalDeviceProperties(devices[0], &properties);
        report.name = properties.deviceName;
        report.apiVersion = properties.apiVersion;

        uint32_t qcount = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(
            devices[0], &qcount, nullptr
        );
        std::vector<VkQueueFamilyProperties> queues(qcount);
        vkGetPhysicalDeviceQueueFamilyProperties(
            devices[0], &qcount, queues.data()
        );

        report.queueFamilies = qcount;
        for (const auto& q : queues) {
            if (q.queueFlags & VK_QUEUE_GRAPHICS_BIT)
                report.graphicsQueue = true;
            if (q.queueFlags & VK_QUEUE_COMPUTE_BIT)
                report.computeQueue = true;
        }
    }

    vkDestroyInstance(instance, nullptr);
    return report;
}
#endif

void printStatus() {
#ifdef FLG_HAS_VULKAN
    DeviceReport d = discoverDevice();
    std::cout << "FLG Vulkan device: " << d.name << "\n";
    std::cout << "API version: " << d.apiVersion << "\n";
    std::cout << "Queue families: " << d.queueFamilies << "\n";
    std::cout << "Graphics queue: " << d.graphicsQueue << "\n";
    std::cout << "Compute queue: " << d.computeQueue << "\n";
#else
    std::cout << "FLG runtime compiled without Vulkan headers.\n";
    std::cout << "Install/locate Vulkan development headers to enable device discovery.\n";
#endif
}

}

int main() {
    std::cout << "FLG-OS Vulkan Runtime — Build 10\n";
    flg::printStatus();
    return 0;
}
