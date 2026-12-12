#include "gmem_subpass.hpp"
#include <cstdio>
#include <cstdlib>
#include <vector>

#define VK_CHECK(x) do { VkResult r = (x); if (r != VK_SUCCESS) { std::fprintf(stderr, "VK_ERR %d at %d\n", r, __LINE__); std::exit(1); } } while(0)

int main() {
    VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO, nullptr, "FLG-GMEM", 1, "FLG-OS", 1, VK_API_VERSION_1_2};
    VkInstanceCreateInfo ici{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, nullptr, 0, &app, 0, nullptr, 0, nullptr};
    VkInstance inst; VK_CHECK(vkCreateInstance(&ici, nullptr, &inst));

    uint32_t cnt = 0; vkEnumeratePhysicalDevices(inst, &cnt, nullptr);
    std::vector<VkPhysicalDevice> gpus(cnt); vkEnumeratePhysicalDevices(inst, &cnt, gpus.data());
    VkPhysicalDevice phys = gpus[0];

    float prio = 1.0f;
    VkDeviceQueueCreateInfo qci{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, nullptr, 0, 0, 1, &prio};
    VkDeviceCreateInfo dci{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, nullptr, 0, 1, &qci, 0, nullptr, 0, nullptr, nullptr};
    VkDevice dev; VK_CHECK(vkCreateDevice(phys, &dci, nullptr, &dev));

    flg::AdrenoGmemRenderPass gmem;
    if (!gmem.init(phys, dev, 1920, 1080, VK_FORMAT_R8G8B8A8_UNORM)) { std::fprintf(stderr, "GMEM init failed\n"); return 1; }

    std::printf("[Months 5-6 Verify] 1080p 2-Subpass GMEM RenderPass Created | Lazily-Allocated RAM: %s\n",
                gmem.usedLazyAllocation() ? "YES (0 MB Physical RAM for G-Buffer+Depth)" : "Fallback DEVICE_LOCAL");

    gmem.destroy();
    vkDestroyDevice(dev, nullptr);
    vkDestroyInstance(inst, nullptr);
    return 0;
}
