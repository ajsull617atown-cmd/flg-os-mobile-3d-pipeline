#include "vulkan_ring_buffer.hpp"
#include <cstdio>
#include <cstdlib>
#include <vector>

#define VK_CHECK(x) do { VkResult r = (x); if (r != VK_SUCCESS) { std::fprintf(stderr, "VK_ERR %d at %d\n", r, __LINE__); std::exit(1); } } while(0)

int main() {
    VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO, nullptr, "FLG-RB", 1, "FLG-OS", 1, VK_API_VERSION_1_2};
    VkInstanceCreateInfo ici{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, nullptr, 0, &app, 0, nullptr, 0, nullptr};
    VkInstance inst; VK_CHECK(vkCreateInstance(&ici, nullptr, &inst));

    uint32_t cnt = 0; vkEnumeratePhysicalDevices(inst, &cnt, nullptr);
    std::vector<VkPhysicalDevice> gpus(cnt); vkEnumeratePhysicalDevices(inst, &cnt, gpus.data());
    VkPhysicalDevice phys = gpus[0];
    VkPhysicalDeviceProperties props{}; vkGetPhysicalDeviceProperties(phys, &props);

    VkPhysicalDeviceVulkan12Features f12{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES};
    f12.timelineSemaphore = VK_TRUE;
    float prio = 1.0f;
    VkDeviceQueueCreateInfo qci{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, nullptr, 0, 0, 1, &prio};
    VkDeviceCreateInfo dci{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, &f12, 0, 1, &qci, 0, nullptr, 0, nullptr, nullptr};
    VkDevice dev; VK_CHECK(vkCreateDevice(phys, &dci, nullptr, &dev));

    flg::VulkanUmaRingBuffer ring;
    if (!ring.init(phys, dev)) { std::fprintf(stderr, "Ring init failed\n"); return 1; }

    bool res = false;
    int s0 = ring.acquireSlotForChunk(0x123456789ABCDEF0ULL, 1, 1, res);
    VkSemaphoreSignalInfo sig{VK_STRUCTURE_TYPE_SEMAPHORE_SIGNAL_INFO, nullptr, ring.timelineSemaphore(), 1};
    VK_CHECK(vkSignalSemaphore(dev, &sig));
    ring.pollCompletedSlots();
    int s1 = ring.acquireSlotForChunk(0x123456789ABCDEF0ULL, 2, 2, res);

    std::printf("[Months 3-4 Verify] GPU: %s\n", props.deviceName);
    std::printf("[Months 3-4 Verify] 540 MB Ring Buffer Ready | Staging Ptr: %p | Belt 9 Live Cap: %u/frame\n",
                ring.stagingPtr(), ring.currentThermalDispatchCap());
    std::printf("[Months 3-4 Verify] Slot Acquire: %d -> Timeline Complete -> Cache Hit: %s (Slot %d)\n",
                s0, res ? "YES" : "NO", s1);

    ring.destroy();
    vkDestroyDevice(dev, nullptr);
    vkDestroyInstance(inst, nullptr);
    return 0;
}
