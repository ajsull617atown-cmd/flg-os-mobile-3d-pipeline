#include <vulkan/vulkan.h>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <numeric>
#include <thread>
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
struct SlotMeta { float x, y, z; bool active; };

struct WorkerContext {
    uint32_t id;
    VkCommandPool pool;
    VkCommandBuffer secCmd;
    uint32_t visibleMeshlets;
    uint32_t visibleVerts;
    float workerSeedSum;
};
int main() {
    constexpr uint32_t NUM_WORKERS = 16;
    constexpr uint32_t SLOTS = 4;
    constexpr uint32_t MESHLETS_PER_SLOT = 64;
    constexpr uint32_t TOTAL_MESHLETS = SLOTS * MESHLETS_PER_SLOT; // 256 meshlets (16 per worker)
    constexpr uint32_t VERTS_PER_MESHLET = 16384;
    constexpr uint32_t VERTS_PER_SLOT = MESHLETS_PER_SLOT * VERTS_PER_MESHLET;
    constexpr VkDeviceSize SLOT_BYTES = VERTS_PER_SLOT * 16;
    constexpr VkDeviceSize RING_BYTES = SLOT_BYTES * SLOTS; // 67.11 MB

    VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO, nullptr, "FLG-16Worker-Meshlet", 1, "FLG", 1, VK_API_VERSION_1_1};
    VkInstanceCreateInfo ici{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, nullptr, 0, &app, 0, nullptr, 0, nullptr};
    VkInstance instance;
    vkcheck(vkCreateInstance(&ici, nullptr, &instance), "vkCreateInstance");

    uint32_t gpuCount = 0;
    vkEnumeratePhysicalDevices(instance, &gpuCount, nullptr);
    std::vector<VkPhysicalDevice> gpus(gpuCount);
    vkEnumeratePhysicalDevices(instance, &gpuCount, gpus.data());
    VkPhysicalDevice phys = gpus[0];

    uint32_t qfCount = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(phys, &qfCount, nullptr);
    std::vector<VkQueueFamilyProperties> qfs(qfCount);
    vkGetPhysicalDeviceQueueFamilyProperties(phys, &qfCount, qfs.data());
    uint32_t family = 0;
    for (uint32_t i = 0; i < qfCount; ++i)
        if ((qfs[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) && (qfs[i].queueFlags & VK_QUEUE_COMPUTE_BIT)) { family = i; break; }

    float prio = 1.0f;
    VkDeviceQueueCreateInfo dqci{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, nullptr, 0, family, 1, &prio};
    VkDeviceCreateInfo dci{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, nullptr, 0, 1, &dqci, 0, nullptr, 0, nullptr, nullptr};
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

    VkDeviceMemory ringMem, indMem;
    VkBuffer ringBuf = makeBuf(RING_BYTES, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, ringMem);
    VkBuffer indBuf  = makeBuf(sizeof(VkDrawIndirectCommand) * TOTAL_MESHLETS, VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT,
                               VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, indMem);

    VkDrawIndirectCommand* mappedCmds = nullptr;
    vkMapMemory(device, indMem, 0, sizeof(VkDrawIndirectCommand) * TOTAL_MESHLETS, 0, reinterpret_cast<void**>(&mappedCmds));
    for (uint32_t m = 0; m < TOTAL_MESHLETS; ++m) {
        mappedCmds[m] = {VERTS_PER_MESHLET, 1, m * VERTS_PER_MESHLET, 0};
    }

    // Offscreen 64x64 Render Target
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

    // Compute & Graphics Pipelines
    VkDescriptorSetLayoutBinding bGen{0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr};
    VkDescriptorSetLayoutCreateInfo dslCI{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, nullptr, 0, 1, &bGen};
    VkDescriptorSetLayout dslGen;
    vkcheck(vkCreateDescriptorSetLayout(device, &dslCI, nullptr, &dslGen), "dslGen");

    VkPushConstantRange pcrGen{VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(GenPC)};
    VkPipelineLayoutCreateInfo plGenCI{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, nullptr, 0, 1, &dslGen, 1, &pcrGen};
    VkPipelineLayout plGen;
    vkcheck(vkCreatePipelineLayout(device, &plGenCI, nullptr, &plGen), "plGen");

    VkShaderModule modGen = createMod(device, "../meshlet_cull/meshlet_gen.comp.spv");
    VkComputePipelineCreateInfo cpGenCI{VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO, nullptr, 0, {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_COMPUTE_BIT, modGen, "main", nullptr}, plGen, VK_NULL_HANDLE, 0};
    VkPipeline pipeGen;
    vkcheck(vkCreateComputePipelines(device, VK_NULL_HANDLE, 1, &cpGenCI, nullptr, &pipeGen), "pipeGen");

    VkShaderModule modVert = createMod(device, "../gpu_indirect/indirect_draw.vert.spv");
    VkShaderModule modFrag = createMod(device, "../gpu_indirect/indirect_draw.frag.spv");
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
    VkDescriptorPoolSize poolSz{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, SLOTS};
    VkDescriptorPoolCreateInfo dpCI{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, nullptr, 0, SLOTS, 1, &poolSz};
    VkDescriptorPool descPool;
    vkcheck(vkCreateDescriptorPool(device, &dpCI, nullptr, &descPool), "descPool");

    std::vector<VkDescriptorSetLayout> layouts(SLOTS, dslGen);
    VkDescriptorSetAllocateInfo dsai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, nullptr, descPool, SLOTS, layouts.data()};
    std::vector<VkDescriptorSet> genSets(SLOTS);
    vkcheck(vkAllocateDescriptorSets(device, &dsai, genSets.data()), "allocGenSets");
    for (uint32_t s = 0; s < SLOTS; ++s) {
        VkDescriptorBufferInfo dbi{ringBuf, s * SLOT_BYTES, SLOT_BYTES};
        VkWriteDescriptorSet wds{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, genSets[s], 0, 0, 1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, nullptr, &dbi, nullptr};
        vkUpdateDescriptorSets(device, 1, &wds, 0, nullptr);
    }

    // Primary Command Pool + 16 Thread-Local Secondary Command Pools
    VkCommandPoolCreateInfo priPoolCI{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, nullptr, VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT, family};
    VkCommandPool priPool;
    vkcheck(vkCreateCommandPool(device, &priPoolCI, nullptr, &priPool), "priPool");
    VkCommandBufferAllocateInfo priCbAI{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, nullptr, priPool, VK_COMMAND_BUFFER_LEVEL_PRIMARY, 1};
    VkCommandBuffer priCmd;
    vkcheck(vkAllocateCommandBuffers(device, &priCbAI, &priCmd), "allocPriCmd");

    std::vector<WorkerContext> workers(NUM_WORKERS);
    std::vector<VkCommandBuffer> secCmdList(NUM_WORKERS);
    for (uint32_t w = 0; w < NUM_WORKERS; ++w) {
        workers[w].id = w;
        VkCommandPoolCreateInfo wPoolCI{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, nullptr, VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT, family};
        vkcheck(vkCreateCommandPool(device, &wPoolCI, nullptr, &workers[w].pool), "workerPool");
        VkCommandBufferAllocateInfo secAI{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, nullptr, workers[w].pool, VK_COMMAND_BUFFER_LEVEL_SECONDARY, 1};
        vkcheck(vkAllocateCommandBuffers(device, &secAI, &workers[w].secCmd), "allocSecCmd");
        secCmdList[w] = workers[w].secCmd;
    }

    // Shared Frame Synchronization State for 16 Workers
    std::mutex mtx;
    std::condition_variable cvStart, cvDone;
    uint32_t currentEpoch = 0;
    std::atomic<uint32_t> workersFinished{0};
    bool stopWorkers = false;

    SlotMeta slotsMeta[SLOTS]{};
    float frustum[4]{}; // minX, minZ, maxX, maxZ

    // Spawn 16 Persistent Worker Threads
    std::vector<std::thread> threads;
    for (uint32_t w = 0; w < NUM_WORKERS; ++w) {
        threads.emplace_back([&, w]() {
            uint32_t seenEpoch = 0;
            WorkerContext& ctx = workers[w];
            while (true) {
                {
                    std::unique_lock<std::mutex> lk(mtx);
                    cvStart.wait(lk, [&]() { return currentEpoch > seenEpoch || stopWorkers; });
                    if (stopWorkers) return;
                    seenEpoch = currentEpoch;
                }

                // Each worker processes 16 meshlets (256 / 16 = 16) and records its own Secondary Command Buffer
                vkResetCommandPool(device, ctx.pool, 0);
                VkCommandBufferInheritanceInfo inh{VK_STRUCTURE_TYPE_COMMAND_BUFFER_INHERITANCE_INFO, nullptr, rp, 0, fb, VK_FALSE, 0, 0};
                VkCommandBufferBeginInfo sBegin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, nullptr,
                    VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT | VK_COMMAND_BUFFER_USAGE_RENDER_PASS_CONTINUE_BIT, &inh};
                vkBeginCommandBuffer(ctx.secCmd, &sBegin);

                vkCmdBindPipeline(ctx.secCmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeGfx);
                VkDeviceSize vOffset = 0;
                vkCmdBindVertexBuffers(ctx.secCmd, 0, 1, &ringBuf, &vOffset);

                uint32_t visM = 0;
                float seedAcc = 0.0f;
                uint32_t mStart = w * 16;
                for (uint32_t m = mStart; m < mStart + 16; ++m) {
                    uint32_t slot = m / MESHLETS_PER_SLOT;
                    uint32_t localM = m % MESHLETS_PER_SLOT;
                    if (!slotsMeta[slot].active) continue;

                    float subX = static_cast<float>(localM % 8) * 16.0f - 56.0f;
                    float subZ = static_cast<float>(localM / 8) * 16.0f - 56.0f;
                    float cx = slotsMeta[slot].x + subX;
                    float cz = slotsMeta[slot].z + subZ;
                    seedAcc += std::sin(cx * 0.01f + static_cast<float>(seenEpoch));

                    if ((cx + 8.0f >= frustum[0]) && (cx - 8.0f <= frustum[2]) &&
                        (cz + 8.0f >= frustum[1]) && (cz - 8.0f <= frustum[3])) {
                        vkCmdDrawIndirect(ctx.secCmd, indBuf, m * sizeof(VkDrawIndirectCommand), 1, sizeof(VkDrawIndirectCommand));
                        visM++;
                    }
                }
                vkEndCommandBuffer(ctx.secCmd);

                ctx.visibleMeshlets = visM;
                ctx.visibleVerts = visM * VERTS_PER_MESHLET;
                ctx.workerSeedSum = seedAcc;

                if (workersFinished.fetch_add(1, std::memory_order_acq_rel) + 1 == NUM_WORKERS) {
                    std::lock_guard<std::mutex> lk(mtx);
                    cvDone.notify_one();
                }
            }
        });
    }

    std::cout << "=====================================================================\n";
    std::cout << "FLG-OS 16-WORKER PARALLEL THREAD POOL + SECONDARY VKCOMMANDBUFFERS\n";
    std::cout << "=====================================================================\n";

    std::vector<double> times;
    uint32_t pass60 = 0;

    for (uint32_t frame = 0; frame < 60; ++frame) {
        uint32_t activeSlot = frame % SLOTS;
        float chunkX = static_cast<float>(frame * 128);
        slotsMeta[activeSlot] = {chunkX, 0.0f, 0.0f, true};

        frustum[0] = chunkX - 96.0f;
        frustum[1] = -36.0f;
        frustum[2] = chunkX + 48.0f;
        frustum[3] = 36.0f;

        auto t0 = std::chrono::high_resolution_clock::now();

        // Dispatch all 16 workers concurrently
        workersFinished.store(0, std::memory_order_release);
        {
            std::lock_guard<std::mutex> lk(mtx);
            currentEpoch++;
        }
        cvStart.notify_all();

        // Meanwhile on Main Thread: Record Compute Chunk Generation into Primary Command Buffer
        vkResetCommandBuffer(priCmd, 0);
        VkCommandBufferBeginInfo pBegin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, nullptr, VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT, nullptr};
        vkBeginCommandBuffer(priCmd, &pBegin);

        vkCmdBindPipeline(priCmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipeGen);
        vkCmdBindDescriptorSets(priCmd, VK_PIPELINE_BIND_POINT_COMPUTE, plGen, 0, 1, &genSets[activeSlot], 0, nullptr);
        GenPC gpc{chunkX, 0.0f, 0.0f, static_cast<float>(frame) * 0.1f};
        vkCmdPushConstants(priCmd, plGen, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(GenPC), &gpc);
        vkCmdDispatch(priCmd, VERTS_PER_SLOT / 256, 1, 1);

        VkMemoryBarrier mb{VK_STRUCTURE_TYPE_MEMORY_BARRIER, nullptr, VK_ACCESS_SHADER_WRITE_BIT, VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT};
        vkCmdPipelineBarrier(priCmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_VERTEX_INPUT_BIT, 0, 1, &mb, 0, nullptr, 0, nullptr);

        // Wait for all 16 workers to finish recording their Secondary Command Buffers
        {
            std::unique_lock<std::mutex> lk(mtx);
            cvDone.wait(lk, [&]() { return workersFinished.load(std::memory_order_acquire) == NUM_WORKERS; });
        }

        // Execute all 16 Secondary Command Buffers inside Primary Render Pass
        VkClearValue clearVal{{{0.04f, 0.05f, 0.06f, 1.0f}}};
        VkRenderPassBeginInfo rpbi{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO, nullptr, rp, fb, {{0, 0}, {64, 64}}, 1, &clearVal};
        vkCmdBeginRenderPass(priCmd, &rpbi, VK_SUBPASS_CONTENTS_SECONDARY_COMMAND_BUFFERS);
        vkCmdExecuteCommands(priCmd, NUM_WORKERS, secCmdList.data());
        vkCmdEndRenderPass(priCmd);

        vkEndCommandBuffer(priCmd);
        VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO, nullptr, 0, nullptr, nullptr, 1, &priCmd, 0, nullptr};
        vkQueueSubmit(queue, 1, &si, VK_NULL_HANDLE);
        vkQueueWaitIdle(queue);
        auto t1 = std::chrono::high_resolution_clock::now();

        double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
        times.push_back(ms);
        if (ms <= 16.67) pass60++;

        uint32_t totalM = 0, totalV = 0;
        for (const auto& wCtx : workers) { totalM += wCtx.visibleMeshlets; totalV += wCtx.visibleVerts; }

        if (frame % 10 == 0 || frame == 59) {
            std::cout << "Frame " << std::setw(2) << frame
                      << " | 16 Workers -> " << std::setw(2) << totalM << "/256 Meshlets (" << std::setw(7) << totalV << " verts)"
                      << " | Total CPU+GPU Frame: " << std::fixed << std::setprecision(3) << ms << " ms"
                      << (ms <= 16.67 ? " [60 FPS OK]" : " [OVER]") << "\n";
        }
    }

    {
        std::lock_guard<std::mutex> lk(mtx);
        stopWorkers = true;
    }
    cvStart.notify_all();
    for (auto& t : threads) t.join();

    double avg = std::accumulate(times.begin(), times.end(), 0.0) / times.size();
    std::cout << "\n===== 16-WORKER PARALLEL SUMMARY =====\n"
              << "Workers: 16 Persistent Threads x 16 Secondary VkCommandBuffers (256 Meshlets)\n"
              << "Avg Total Frame (16-Thread CPU + Adreno 650 GPU): " << avg << " ms\n"
              << "60 FPS Budget Pass: " << pass60 << "/60 frames <= 16.67 ms\n";
    return 0;
}
