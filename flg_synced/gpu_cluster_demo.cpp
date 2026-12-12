#include <vulkan/vulkan.h>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <vector>

static void vkcheck(VkResult res, const char* step) {
    if (res != VK_SUCCESS) { std::cerr << "VK_ERROR at " << step << ": " << res << "\n"; std::exit(1); }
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

static VkShaderModule createMod(VkDevice dev, const char* path) {
    auto code = loadSpv(path);
    VkShaderModuleCreateInfo smci{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, nullptr, 0, code.size() * 4, code.data()};
    VkShaderModule m;
    vkcheck(vkCreateShaderModule(dev, &smci, nullptr, &m), path);
    return m;
}

static uint32_t findMem(VkPhysicalDevice phys, uint32_t bits, VkMemoryPropertyFlags props) {
    VkPhysicalDeviceMemoryProperties mp{};
    vkGetPhysicalDeviceMemoryProperties(phys, &mp);
    for (uint32_t i = 0; i < mp.memoryTypeCount; ++i)
        if ((bits & (1u << i)) && (mp.memoryTypes[i].propertyFlags & props) == props) return i;
    std::exit(1);
}

struct GenPC { float x, y, z, seed; };
struct ClusterPC { float frustumBounds[4]; float slotCenters[4][4]; };

int main() {
    constexpr uint32_t SLOTS = 4;
    constexpr uint32_t VERTS_PER_SLOT = 1048576;
    constexpr VkDeviceSize SLOT_BYTES = VERTS_PER_SLOT * 16;
    constexpr VkDeviceSize RING_BYTES = SLOT_BYTES * SLOTS; // 67.11 MB total VRAM

    VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO, nullptr, "FLG-Cluster-Indirect", 1, "FLG", 1, VK_API_VERSION_1_1};
    VkInstanceCreateInfo ici{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, nullptr, 0, &app, 0, nullptr, 0, nullptr};
    VkInstance instance;
    vkcheck(vkCreateInstance(&ici, nullptr, &instance), "vkCreateInstance");

    uint32_t gpuCount = 0;
    vkEnumeratePhysicalDevices(instance, &gpuCount, nullptr);
    std::vector<VkPhysicalDevice> gpus(gpuCount);
    vkEnumeratePhysicalDevices(instance, &gpuCount, gpus.data());
    VkPhysicalDevice phys = gpus[0];

    // Enable multiDrawIndirect if supported by Turnip Adreno 650
    VkPhysicalDeviceFeatures supportedFeat{}, enabledFeat{};
    vkGetPhysicalDeviceFeatures(phys, &supportedFeat);
    enabledFeat.multiDrawIndirect = supportedFeat.multiDrawIndirect;

    uint32_t qfCount = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(phys, &qfCount, nullptr);
    std::vector<VkQueueFamilyProperties> qfs(qfCount);
    vkGetPhysicalDeviceQueueFamilyProperties(phys, &qfCount, qfs.data());
    uint32_t family = 0;
    for (uint32_t i = 0; i < qfCount; ++i)
        if ((qfs[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) && (qfs[i].queueFlags & VK_QUEUE_COMPUTE_BIT)) { family = i; break; }

    float prio = 1.0f;
    VkDeviceQueueCreateInfo dqci{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, nullptr, 0, family, 1, &prio};
    VkDeviceCreateInfo dci{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, nullptr, 0, 1, &dqci, 0, nullptr, 0, nullptr, &enabledFeat};
    VkDevice device;
    vkcheck(vkCreateDevice(phys, &dci, nullptr, &device), "vkCreateDevice");
    VkQueue queue;
    vkGetDeviceQueue(device, family, 0, &queue);

    auto makeBuf = [&](VkDeviceSize sz, VkBufferUsageFlags usage, VkMemoryPropertyFlags props, VkDeviceMemory& outMem) {
        VkBufferCreateInfo bci{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, nullptr, 0, sz, usage, VK_SHARING_MODE_EXCLUSIVE, 0, nullptr};
        VkBuffer buf;
        vkcheck(vkCreateBuffer(device, &bci, nullptr, &buf), "createBuffer");
        VkMemoryRequirements req{};
        vkGetBufferMemoryRequirements(device, buf, &req);
        VkMemoryAllocateInfo mai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, nullptr, req.size, findMem(phys, req.memoryTypeBits, props)};
        vkcheck(vkAllocateMemory(device, &mai, nullptr, &outMem), "allocMem");
        vkcheck(vkBindBufferMemory(device, buf, outMem, 0), "bindMem");
        return buf;
    };

    // Zero-Copy: ringBuf serves BOTH Compute Output and Vertex Input directly
    VkDeviceMemory ringMem, indMem;
    VkBuffer ringBuf = makeBuf(RING_BYTES, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, ringMem);
    VkBuffer indBuf  = makeBuf(sizeof(VkDrawIndirectCommand) * SLOTS,
                               VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT,
                               VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, indMem);

    VkImageCreateInfo imgInfo{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, nullptr, 0, VK_IMAGE_TYPE_2D, VK_FORMAT_R8G8B8A8_UNORM, {64, 64, 1}, 1, 1, VK_SAMPLE_COUNT_1_BIT, VK_IMAGE_TILING_OPTIMAL, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT, VK_SHARING_MODE_EXCLUSIVE, 0, nullptr, VK_IMAGE_LAYOUT_UNDEFINED};
    VkImage fbImg;
    vkcheck(vkCreateImage(device, &imgInfo, nullptr, &fbImg), "createImg");
    VkMemoryRequirements imgReq{};
    vkGetImageMemoryRequirements(device, fbImg, &imgReq);
    VkMemoryAllocateInfo imgAlloc{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, nullptr, imgReq.size, findMem(phys, imgReq.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT)};
    VkDeviceMemory fbMem;
    vkcheck(vkAllocateMemory(device, &imgAlloc, nullptr, &fbMem), "allocImgMem");
    vkcheck(vkBindImageMemory(device, fbImg, fbMem, 0), "bindImgMem");

    VkImageViewCreateInfo ivci{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, nullptr, 0, fbImg, VK_IMAGE_VIEW_TYPE_2D, VK_FORMAT_R8G8B8A8_UNORM, {}, {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
    VkImageView fbView;
    vkcheck(vkCreateImageView(device, &ivci, nullptr, &fbView), "createView");

    VkAttachmentDescription att{0, VK_FORMAT_R8G8B8A8_UNORM, VK_SAMPLE_COUNT_1_BIT, VK_ATTACHMENT_LOAD_OP_CLEAR, VK_ATTACHMENT_STORE_OP_STORE, VK_ATTACHMENT_LOAD_OP_DONT_CARE, VK_ATTACHMENT_STORE_OP_DONT_CARE, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkAttachmentReference ref{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkSubpassDescription sub{0, VK_PIPELINE_BIND_POINT_GRAPHICS, 0, nullptr, 1, &ref, nullptr, nullptr, 0, nullptr};
    VkRenderPassCreateInfo rpci{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO, nullptr, 0, 1, &att, 1, &sub, 0, nullptr};
    VkRenderPass rp;
    vkcheck(vkCreateRenderPass(device, &rpci, nullptr, &rp), "createRP");

    VkFramebufferCreateInfo fbci{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO, nullptr, 0, rp, 1, &fbView, 64, 64, 1};
    VkFramebuffer fb;
    vkcheck(vkCreateFramebuffer(device, &fbci, nullptr, &fb), "createFB");
    VkDescriptorSetLayoutBinding bSingle{0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr};
    VkDescriptorSetLayoutCreateInfo dslCI{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, nullptr, 0, 1, &bSingle};
    VkDescriptorSetLayout dslSingle;
    vkcheck(vkCreateDescriptorSetLayout(device, &dslCI, nullptr, &dslSingle), "dslSingle");

    VkPushConstantRange pcrGen{VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(GenPC)};
    VkPipelineLayoutCreateInfo plGenCI{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, nullptr, 0, 1, &dslSingle, 1, &pcrGen};
    VkPipelineLayout plGen;
    vkcheck(vkCreatePipelineLayout(device, &plGenCI, nullptr, &plGen), "plGen");

    VkPushConstantRange pcrCull{VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(ClusterPC)};
    VkPipelineLayoutCreateInfo plCullCI{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, nullptr, 0, 1, &dslSingle, 1, &pcrCull};
    VkPipelineLayout plCull;
    vkcheck(vkCreatePipelineLayout(device, &plCullCI, nullptr, &plCull), "plCull");

    VkShaderModule modGen  = createMod(device, "../ring_stream/world_chunk.comp.spv");
    VkShaderModule modCull = createMod(device, "cull_cluster.comp.spv");

    VkComputePipelineCreateInfo cpGenCI{VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO, nullptr, 0, {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_COMPUTE_BIT, modGen, "main", nullptr}, plGen, VK_NULL_HANDLE, 0};
    VkComputePipelineCreateInfo cpCullCI{VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO, nullptr, 0, {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_COMPUTE_BIT, modCull, "main", nullptr}, plCull, VK_NULL_HANDLE, 0};
    VkPipeline pipeGen, pipeCull;
    vkcheck(vkCreateComputePipelines(device, VK_NULL_HANDLE, 1, &cpGenCI, nullptr, &pipeGen), "pipeGen");
    vkcheck(vkCreateComputePipelines(device, VK_NULL_HANDLE, 1, &cpCullCI, nullptr, &pipeCull), "pipeCull");

    VkShaderModule modVert = createMod(device, "indirect_draw.vert.spv");
    VkShaderModule modFrag = createMod(device, "indirect_draw.frag.spv");
    VkPipelineShaderStageCreateInfo gStages[2] = {
        {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_VERTEX_BIT, modVert, "main", nullptr},
        {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_FRAGMENT_BIT, modFrag, "main", nullptr}
    };
    VkVertexInputBindingDescription vBind{0, 16, VK_VERTEX_INPUT_RATE_VERTEX};
    VkVertexInputAttributeDescription vAttr{0, 0, VK_FORMAT_R32G32B32A32_SFLOAT, 0};
    VkPipelineVertexInputStateCreateInfo viState{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO, nullptr, 0, 1, &vBind, 1, &vAttr};
    VkPipelineInputAssemblyStateCreateInfo iaState{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO, nullptr, 0, VK_PRIMITIVE_TOPOLOGY_POINT_LIST, VK_FALSE};
    VkViewport vp{0, 0, 64, 64, 0.0f, 1.0f};
    VkRect2D sc{{0, 0}, {64, 64}};
    VkPipelineViewportStateCreateInfo vpState{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO, nullptr, 0, 1, &vp, 1, &sc};
    VkPipelineRasterizationStateCreateInfo rsState{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO, nullptr, 0, VK_FALSE, VK_FALSE, VK_POLYGON_MODE_FILL, VK_CULL_MODE_NONE, VK_FRONT_FACE_COUNTER_CLOCKWISE, VK_FALSE, 0, 0, 0, 1.0f};
    VkPipelineMultisampleStateCreateInfo msState{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO, nullptr, 0, VK_SAMPLE_COUNT_1_BIT, VK_FALSE, 1.0f, nullptr, VK_FALSE, VK_FALSE};
    VkPipelineColorBlendAttachmentState cbAtt{VK_FALSE, VK_BLEND_FACTOR_ONE, VK_BLEND_FACTOR_ZERO, VK_BLEND_OP_ADD, VK_BLEND_FACTOR_ONE, VK_BLEND_FACTOR_ZERO, VK_BLEND_OP_ADD, 0xF};
    VkPipelineColorBlendStateCreateInfo cbState{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO, nullptr, 0, VK_FALSE, VK_LOGIC_OP_COPY, 1, &cbAtt, {0,0,0,0}};
    VkPipelineLayoutCreateInfo gPlCI{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, nullptr, 0, 0, nullptr, 0, nullptr};
    VkPipelineLayout gPl;
    vkcheck(vkCreatePipelineLayout(device, &gPlCI, nullptr, &gPl), "gPl");
    VkGraphicsPipelineCreateInfo gpCI{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO, nullptr, 0, 2, gStages, &viState, &iaState, nullptr, &vpState, &rsState, &msState, nullptr, &cbState, nullptr, gPl, rp, 0, VK_NULL_HANDLE, 0};
    VkPipeline pipeGfx;
    vkcheck(vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &gpCI, nullptr, &pipeGfx), "pipeGfx");

    VkDescriptorPoolSize poolSz{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 5};
    VkDescriptorPoolCreateInfo dpCI{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, nullptr, 0, 5, 1, &poolSz};
    VkDescriptorPool descPool;
    vkcheck(vkCreateDescriptorPool(device, &dpCI, nullptr, &descPool), "descPool");

    std::vector<VkDescriptorSetLayout> layouts(5, dslSingle);
    VkDescriptorSetAllocateInfo dsai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, nullptr, descPool, 5, layouts.data()};
    std::vector<VkDescriptorSet> sets(5);
    vkcheck(vkAllocateDescriptorSets(device, &dsai, sets.data()), "allocSets");

    for (uint32_t s = 0; s < SLOTS; ++s) {
        VkDescriptorBufferInfo dbi{ringBuf, s * SLOT_BYTES, SLOT_BYTES};
        VkWriteDescriptorSet wds{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, sets[s], 0, 0, 1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, nullptr, &dbi, nullptr};
        vkUpdateDescriptorSets(device, 1, &wds, 0, nullptr);
    }
    VkDescriptorBufferInfo indDBI{indBuf, 0, sizeof(VkDrawIndirectCommand) * SLOTS};
    VkWriteDescriptorSet indWDS{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, sets[4], 0, 0, 1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, nullptr, &indDBI, nullptr};
    vkUpdateDescriptorSets(device, 1, &indWDS, 0, nullptr);

    VkCommandPoolCreateInfo cpInfo{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, nullptr, VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT, family};
    VkCommandPool cmdPool;
    vkcheck(vkCreateCommandPool(device, &cpInfo, nullptr, &cmdPool), "cmdPool");
    VkCommandBufferAllocateInfo cbAI{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, nullptr, cmdPool, VK_COMMAND_BUFFER_LEVEL_PRIMARY, 1};
    VkCommandBuffer cmd;
    vkcheck(vkAllocateCommandBuffers(device, &cbAI, &cmd), "allocCmd");

    VkDrawIndirectCommand* mappedCmds = nullptr;
    vkMapMemory(device, indMem, 0, sizeof(VkDrawIndirectCommand) * SLOTS, 0, reinterpret_cast<void**>(&mappedCmds));

    ClusterPC cpc{};
    for (int s = 0; s < 4; ++s) { cpc.slotCenters[s][0] = -9999.0f; }

    std::cout << "=================================================================\n";
    std::cout << "FLG-OS ZERO-COPY CLUSTER INDIRECT STREAMING (MULTI-DRAW INDIRECT)\n";
    std::cout << "=================================================================\n";

    std::vector<double> times;
    uint32_t pass60 = 0;

    for (uint32_t frame = 0; frame < 60; ++frame) {
        uint32_t activeSlot = frame % SLOTS;
        float chunkX = static_cast<float>(frame * 128);
        cpc.slotCenters[activeSlot][0] = chunkX;
        cpc.slotCenters[activeSlot][2] = 0.0f;
        // Camera frustum sees current chunk + previous chunk (2 of 4 slots visible)
        cpc.frustumBounds[0] = chunkX - 150.0f;
        cpc.frustumBounds[1] = -150.0f;
        cpc.frustumBounds[2] = chunkX + 100.0f;
        cpc.frustumBounds[3] = 150.0f;

        auto t0 = std::chrono::high_resolution_clock::now();
        vkResetCommandBuffer(cmd, 0);
        VkCommandBufferBeginInfo cbbi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, nullptr, VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT, nullptr};
        vkBeginCommandBuffer(cmd, &cbbi);

        // 1. Stream 1M procedural vertices into evicted slot
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipeGen);
        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, plGen, 0, 1, &sets[activeSlot], 0, nullptr);
        GenPC gpc{chunkX, 0.0f, 0.0f, static_cast<float>(frame) * 0.1f};
        vkCmdPushConstants(cmd, plGen, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(GenPC), &gpc);
        vkCmdDispatch(cmd, VERTS_PER_SLOT / 256, 1, 1);

        // 2. 4-thread GPU Cluster Culling -> writes 4 VkDrawIndirectCommands
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipeCull);
        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, plCull, 0, 1, &sets[4], 0, nullptr);
        vkCmdPushConstants(cmd, plCull, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(ClusterPC), &cpc);
        vkCmdDispatch(cmd, 1, 1, 1);

        // Barrier: Compute Writes -> Indirect Draw + Vertex Input directly from ringBuf
        VkMemoryBarrier mb{VK_STRUCTURE_TYPE_MEMORY_BARRIER, nullptr, VK_ACCESS_SHADER_WRITE_BIT, VK_ACCESS_INDIRECT_COMMAND_READ_BIT | VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT};
        vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_DRAW_INDIRECT_BIT | VK_PIPELINE_STAGE_VERTEX_INPUT_BIT, 0, 1, &mb, 0, nullptr, 0, nullptr);

        // 3. Zero-Copy Multi-Draw Indirect directly from ringBuf
        VkClearValue clearVal{{{0.04f, 0.05f, 0.06f, 1.0f}}};
        VkRenderPassBeginInfo rpbi{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO, nullptr, rp, fb, {{0, 0}, {64, 64}}, 1, &clearVal};
        vkCmdBeginRenderPass(cmd, &rpbi, VK_SUBPASS_CONTENTS_INLINE);
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeGfx);
        VkDeviceSize offset = 0;
        vkCmdBindVertexBuffers(cmd, 0, 1, &ringBuf, &offset);
        if (enabledFeat.multiDrawIndirect) {
            vkCmdDrawIndirect(cmd, indBuf, 0, SLOTS, sizeof(VkDrawIndirectCommand));
        } else {
            for (uint32_t s = 0; s < SLOTS; ++s)
                vkCmdDrawIndirect(cmd, indBuf, s * sizeof(VkDrawIndirectCommand), 1, sizeof(VkDrawIndirectCommand));
        }
        vkCmdEndRenderPass(cmd);

        vkEndCommandBuffer(cmd);
        VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO, nullptr, 0, nullptr, nullptr, 1, &cmd, 0, nullptr};
        vkQueueSubmit(queue, 1, &si, VK_NULL_HANDLE);
        vkQueueWaitIdle(queue);
        auto t1 = std::chrono::high_resolution_clock::now();

        double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
        times.push_back(ms);
        if (ms <= 16.67) pass60++;

        uint32_t visibleChunks = 0, drawnVerts = 0;
        for (uint32_t s = 0; s < SLOTS; ++s) {
            if (mappedCmds[s].vertexCount > 0) { visibleChunks++; drawnVerts += mappedCmds[s].vertexCount; }
        }

        if (frame % 10 == 0 || frame == 59) {
            std::cout << "Frame " << std::setw(2) << frame
                      << " | Visible Clusters: " << visibleChunks << "/4 (" << drawnVerts << " verts)"
                      << " | Zero-Copy Frame: " << std::fixed << std::setprecision(3) << ms << " ms"
                      << (ms <= 16.67 ? " [60 FPS OK]" : " [OVER]") << "\n";
        }
    }

    double avg = std::accumulate(times.begin(), times.end(), 0.0) / times.size();
    std::cout << "\n===== ZERO-COPY INDIRECT SUMMARY =====\n"
              << "VRAM Pool: 67.11 MB (Zero Copy Buffer) | MultiDrawIndirect: " << (enabledFeat.multiDrawIndirect ? "YES" : "NO") << "\n"
              << "Avg Frame Time: " << avg << " ms | 60 FPS Budget Pass: " << pass60 << "/60 frames <= 16.67 ms\n";
    return 0;
}
