#include <vulkan/vulkan.h>
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <vector>

static void vkcheck(VkResult res, const char* step) {
    if (res != VK_SUCCESS) {
        std::cerr << "VK_ERROR at " << step << ": " << res << "\n";
        std::exit(1);
    }
}

static std::vector<uint32_t> loadSpv(const char* path) {
    std::ifstream f(path, std::ios::ate | std::ios::binary);
    if (!f) { std::cerr << "Missing SPIR-V: " << path << "\n"; std::exit(1); }
    size_t sz = static_cast<size_t>(f.tellg());
    std::vector<uint32_t> code(sz / sizeof(uint32_t));
    f.seekg(0);
    f.read(reinterpret_cast<char*>(code.data()), sz);
    return code;
}

struct PushConstants { float x, y, z, seed; };

int main(int argc, char** argv) {
    const char* spvPath = (argc > 1) ? argv[1] : "world_chunk.comp.spv";
    constexpr uint32_t RING_SLOTS = 4;
    constexpr uint32_t VERTS_PER_CHUNK = 1048576;
    constexpr VkDeviceSize SLOT_BYTES = VERTS_PER_CHUNK * sizeof(float) * 4;
    constexpr VkDeviceSize TOTAL_RING_BYTES = SLOT_BYTES * RING_SLOTS;
    constexpr uint32_t TOTAL_FRAMES = 120;
    constexpr double FRAME_BUDGET_MS = 16.67;

    VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    app.pApplicationName = "FLG-OS-Ring-Buffer-Streamer";
    app.apiVersion = VK_API_VERSION_1_1;

    VkInstanceCreateInfo ici{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    ici.pApplicationInfo = &app;
    VkInstance instance;
    vkcheck(vkCreateInstance(&ici, nullptr, &instance), "vkCreateInstance");

    uint32_t gpuCount = 0;
    vkEnumeratePhysicalDevices(instance, &gpuCount, nullptr);
    std::vector<VkPhysicalDevice> gpus(gpuCount);
    vkEnumeratePhysicalDevices(instance, &gpuCount, gpus.data());
    VkPhysicalDevice phys = gpus[0];

    VkPhysicalDeviceProperties props{};
    vkGetPhysicalDeviceProperties(phys, &props);

    uint32_t qfCount = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(phys, &qfCount, nullptr);
    std::vector<VkQueueFamilyProperties> qfs(qfCount);
    vkGetPhysicalDeviceQueueFamilyProperties(phys, &qfCount, qfs.data());
    uint32_t family = 0;
    for (uint32_t i = 0; i < qfCount; ++i) {
        if (qfs[i].queueFlags & VK_QUEUE_COMPUTE_BIT) { family = i; break; }
    }

    float prio = 1.0f;
    VkDeviceQueueCreateInfo dqci{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
    dqci.queueFamilyIndex = family;
    dqci.queueCount = 1;
    dqci.pQueuePriorities = &prio;

    VkDeviceCreateInfo dci{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
    dci.queueCreateInfoCount = 1;
    dci.pQueueCreateInfos = &dqci;
    VkDevice device;
    vkcheck(vkCreateDevice(phys, &dci, nullptr, &device), "vkCreateDevice");
    VkQueue queue;
    vkGetDeviceQueue(device, family, 0, &queue);

    VkBufferCreateInfo bci{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    bci.size = TOTAL_RING_BYTES;
    bci.usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_VERTEX_BUFFER_BIT;
    bci.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    VkBuffer ringBuffer;
    vkcheck(vkCreateBuffer(device, &bci, nullptr, &ringBuffer), "create ringBuffer");

    VkMemoryRequirements req{};
    vkGetBufferMemoryRequirements(device, ringBuffer, &req);
    VkPhysicalDeviceMemoryProperties memProps{};
    vkGetPhysicalDeviceMemoryProperties(phys, &memProps);
    uint32_t memIdx = 0;
    for (uint32_t i = 0; i < memProps.memoryTypeCount; ++i) {
        if ((req.memoryTypeBits & (1u << i)) &&
            (memProps.memoryTypes[i].propertyFlags & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT)) {
            memIdx = i; break;
        }
    }

    VkMemoryAllocateInfo mai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    mai.allocationSize = req.size;
    mai.memoryTypeIndex = memIdx;
    VkDeviceMemory ringMem;
    vkcheck(vkAllocateMemory(device, &mai, nullptr, &ringMem), "alloc ringMem");
    vkcheck(vkBindBufferMemory(device, ringBuffer, ringMem, 0), "bind ringMem");
    VkDescriptorSetLayoutBinding binding{0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr};
    VkDescriptorSetLayoutCreateInfo dslci{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, nullptr, 0, 1, &binding};
    VkDescriptorSetLayout dsLayout;
    vkcheck(vkCreateDescriptorSetLayout(device, &dslci, nullptr, &dsLayout), "dsLayout");

    VkPushConstantRange pcr{VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(PushConstants)};
    VkPipelineLayoutCreateInfo plci{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, nullptr, 0, 1, &dsLayout, 1, &pcr};
    VkPipelineLayout pipeLayout;
    vkcheck(vkCreatePipelineLayout(device, &plci, nullptr, &pipeLayout), "pipeLayout");

    auto code = loadSpv(spvPath);
    VkShaderModuleCreateInfo smci{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, nullptr, 0, code.size() * sizeof(uint32_t), code.data()};
    VkShaderModule shaderMod;
    vkcheck(vkCreateShaderModule(device, &smci, nullptr, &shaderMod), "shaderMod");

    VkComputePipelineCreateInfo cpci{VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO};
    cpci.stage = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_COMPUTE_BIT, shaderMod, "main", nullptr};
    cpci.layout = pipeLayout;
    VkPipeline pipeline;
    vkcheck(vkCreateComputePipelines(device, VK_NULL_HANDLE, 1, &cpci, nullptr, &pipeline), "computePipeline");

    VkDescriptorPoolSize poolSize{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, RING_SLOTS};
    VkDescriptorPoolCreateInfo dpci{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, nullptr, 0, RING_SLOTS, 1, &poolSize};
    VkDescriptorPool descPool;
    vkcheck(vkCreateDescriptorPool(device, &dpci, nullptr, &descPool), "descPool");

    std::vector<VkDescriptorSetLayout> layouts(RING_SLOTS, dsLayout);
    VkDescriptorSetAllocateInfo dsai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, nullptr, descPool, RING_SLOTS, layouts.data()};
    std::vector<VkDescriptorSet> slotSets(RING_SLOTS);
    vkcheck(vkAllocateDescriptorSets(device, &dsai, slotSets.data()), "allocSlotSets");

    for (uint32_t s = 0; s < RING_SLOTS; ++s) {
        VkDescriptorBufferInfo dbi{ringBuffer, s * SLOT_BYTES, SLOT_BYTES};
        VkWriteDescriptorSet wds{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, slotSets[s], 0, 0, 1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, nullptr, &dbi, nullptr};
        vkUpdateDescriptorSets(device, 1, &wds, 0, nullptr);
    }

    VkCommandPoolCreateInfo cmdPoolInfo{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, nullptr, VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT, family};
    VkCommandPool cmdPool;
    vkcheck(vkCreateCommandPool(device, &cmdPoolInfo, nullptr, &cmdPool), "cmdPool");

    VkCommandBufferAllocateInfo cbai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, nullptr, cmdPool, VK_COMMAND_BUFFER_LEVEL_PRIMARY, RING_SLOTS};
    std::vector<VkCommandBuffer> cmdBufs(RING_SLOTS);
    vkcheck(vkAllocateCommandBuffers(device, &cbai, cmdBufs.data()), "allocCmdBufs");

    std::vector<VkFence> fences(RING_SLOTS);
    VkFenceCreateInfo fci{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO, nullptr, VK_FENCE_CREATE_SIGNALED_BIT};
    for (uint32_t s = 0; s < RING_SLOTS; ++s) vkcheck(vkCreateFence(device, &fci, nullptr, &fences[s]), "createFence");

    std::cout << "GPU: " << props.deviceName << " | Ring Pool: 67.11 MB (4x16.78 MB)\n";
    std::vector<double> frameTimes;
    uint32_t withinBudget = 0;

    for (uint32_t frame = 0; frame < TOTAL_FRAMES; ++frame) {
        uint32_t slot = frame % RING_SLOTS;
        auto t0 = std::chrono::high_resolution_clock::now();

        vkWaitForFences(device, 1, &fences[slot], VK_TRUE, UINT64_MAX);
        vkResetFences(device, 1, &fences[slot]);
        vkResetCommandBuffer(cmdBufs[slot], 0);

        VkCommandBufferBeginInfo cbbi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, nullptr, VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT, nullptr};
        vkBeginCommandBuffer(cmdBufs[slot], &cbbi);
        vkCmdBindPipeline(cmdBufs[slot], VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
        vkCmdBindDescriptorSets(cmdBufs[slot], VK_PIPELINE_BIND_POINT_COMPUTE, pipeLayout, 0, 1, &slotSets[slot], 0, nullptr);

        PushConstants pc{static_cast<float>(frame * 128), 0.0f, static_cast<float>((frame / 10) * 128), static_cast<float>(frame) * 0.13f};
        vkCmdPushConstants(cmdBufs[slot], pipeLayout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(PushConstants), &pc);

        VkBufferMemoryBarrier barrier{VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER, nullptr, VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT, VK_ACCESS_SHADER_WRITE_BIT, VK_QUEUE_FAMILY_IGNORED, VK_QUEUE_FAMILY_IGNORED, ringBuffer, slot * SLOT_BYTES, SLOT_BYTES};
        vkCmdPipelineBarrier(cmdBufs[slot], VK_PIPELINE_STAGE_VERTEX_INPUT_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 0, nullptr, 1, &barrier, 0, nullptr);

        vkCmdDispatch(cmdBufs[slot], VERTS_PER_CHUNK / 256, 1, 1);
        vkEndCommandBuffer(cmdBufs[slot]);

        VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO, nullptr, 0, nullptr, nullptr, 1, &cmdBufs[slot], 0, nullptr};
        vkQueueSubmit(queue, 1, &si, fences[slot]);
        vkWaitForFences(device, 1, &fences[slot], VK_TRUE, UINT64_MAX);
        auto t1 = std::chrono::high_resolution_clock::now();

        double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
        frameTimes.push_back(ms);
        if (ms <= FRAME_BUDGET_MS) withinBudget++;

        if (frame % 20 == 0 || frame == TOTAL_FRAMES - 1) {
            std::cout << "Frame " << std::setw(3) << frame << " | Slot [" << slot << "] | Swap: "
                      << std::fixed << std::setprecision(3) << ms << " ms "
                      << (ms <= FRAME_BUDGET_MS ? "[OK]" : "[OVER]") << "\n";
        }
    }

    double avg = std::accumulate(frameTimes.begin(), frameTimes.end(), 0.0) / frameTimes.size();
    double maxMs = *std::max_element(frameTimes.begin(), frameTimes.end());
    std::cout << "\n===== SUMMARY =====\n"
              << "Streamed: 120 Chunks (2.01 GB virtual) inside 67.11 MB VRAM\n"
              << "Avg Swap: " << avg << " ms | Max Swap: " << maxMs << " ms\n"
              << "60 FPS Budget Pass: " << withinBudget << "/120 frames <= 16.67 ms\n";
    return 0;
}
