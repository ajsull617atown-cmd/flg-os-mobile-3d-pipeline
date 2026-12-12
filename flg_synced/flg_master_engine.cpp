#include "spsc_relay.hpp"
#include "../ring_buffer/flg_formats.hpp"
#include "../belt9_thermal/flg_thermal_shm.hpp"
#include "../audio_dsp/flg_audio_dsp.hpp"

#include <vulkan/vulkan.h>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <fstream>
#include <string>
#include <sys/mman.h>
#include <unistd.h>
#include <vector>

#define VK_CHECK(x) do { VkResult r = (x); if (r != VK_SUCCESS) { std::fprintf(stderr, "VK_ERR %d at %d\n", r, __LINE__); std::exit(1); } } while(0)

struct Capsule { float ax, ay, az, r, bx, by, bz, mat; };

bool hitCapsule(float px, float py, float pz, const Capsule& c, float playerR) {
    float abx = c.bx - c.ax, aby = c.by - c.ay, abz = c.bz - c.az;
    float denom = abx * abx + aby * aby + abz * abz;
    float t = (denom > 1e-6f) ? std::fmax(0.0f, std::fmin(1.0f, ((px - c.ax) * abx + (py - c.ay) * aby + (pz - c.az) * abz) / denom)) : 0.0f;
    float dx = px - (c.ax + abx * t), dy = py - (c.ay + aby * t), dz = pz - (c.az + abz * t);
    float radSum = c.r + playerR;
    return (dx * dx + dy * dy + dz * dz) <= (radSum * radSum);
}

uint32_t findMem(VkPhysicalDevice phys, uint32_t bits, VkMemoryPropertyFlags props) {
    VkPhysicalDeviceMemoryProperties mp{}; vkGetPhysicalDeviceMemoryProperties(phys, &mp);
    for (uint32_t i = 0; i < mp.memoryTypeCount; ++i)
        if ((bits & (1u << i)) && (mp.memoryTypes[i].propertyFlags & props) == props) return i;
    return UINT32_MAX;
}

std::vector<uint32_t> loadSpv(const std::string& path) {
    std::ifstream f(path, std::ios::ate | std::ios::binary);
    if (!f) { std::fprintf(stderr, "Missing SPV: %s\n", path.c_str()); std::exit(1); }
    size_t sz = static_cast<size_t>(f.tellg());
    std::vector<uint32_t> d(sz / 4);
    f.seekg(0); f.read(reinterpret_cast<char*>(d.data()), sz);
    return d;
}
int main() {
    using namespace flg;
    using namespace std::chrono;

    std::string home = std::getenv("HOME");
    int vaultFd = ::open((home + "/FLG-OS/core/belt8_vault/vault_80x.bin").c_str(), O_RDONLY);
    if (vaultFd < 0) { std::perror("vault_80x.bin"); return 1; }

    const Belt9ThermalState* belt9 = nullptr;
    int shmFd = ::open("/data/data/com.termux/files/usr/tmp/flg_belt9_shm.bin", O_RDONLY);
    if (shmFd >= 0) {
        void* p = ::mmap(nullptr, sizeof(Belt9ThermalState), PROT_READ, MAP_SHARED, shmFd, 0);
        ::close(shmFd);
        if (p != MAP_FAILED) belt9 = static_cast<const Belt9ThermalState*>(p);
    }

    VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO, nullptr, "FLG-Master", 1, "FLG-OS", 1, VK_API_VERSION_1_2};
    VkInstanceCreateInfo ici{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, nullptr, 0, &app, 0, nullptr, 0, nullptr};
    VkInstance inst; VK_CHECK(vkCreateInstance(&ici, nullptr, &inst));

    uint32_t cnt = 0; vkEnumeratePhysicalDevices(inst, &cnt, nullptr);
    std::vector<VkPhysicalDevice> gpus(cnt); vkEnumeratePhysicalDevices(inst, &cnt, gpus.data());
    VkPhysicalDevice phys = gpus[0];

    VkPhysicalDeviceVulkan12Features f12{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES};
    f12.timelineSemaphore = VK_TRUE;
    VkPhysicalDevice16BitStorageFeatures f16{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_16BIT_STORAGE_FEATURES, &f12};
    f16.storageBuffer16BitAccess = VK_TRUE;

    float prio = 1.0f;
    VkDeviceQueueCreateInfo qci{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, nullptr, 0, 0, 1, &prio};
    VkDeviceCreateInfo dci{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, &f16, 0, 1, &qci, 0, nullptr, 0, nullptr, nullptr};
    VkDevice dev; VK_CHECK(vkCreateDevice(phys, &dci, nullptr, &dev));
    VkQueue queue; vkGetDeviceQueue(dev, 0, 0, &queue);

    auto makeBuf = [&](VkDeviceSize sz, VkBuffer& b, VkDeviceMemory& m, VkMemoryPropertyFlags flags, void** mapOut) {
        VkBufferCreateInfo bci{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, nullptr, 0, sz,
                               VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, VK_SHARING_MODE_EXCLUSIVE, 0, nullptr};
        VK_CHECK(vkCreateBuffer(dev, &bci, nullptr, &b));
        VkMemoryRequirements mr{}; vkGetBufferMemoryRequirements(dev, b, &mr);
        VkMemoryAllocateInfo mai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, nullptr, mr.size, findMem(phys, mr.memoryTypeBits, flags)};
        VK_CHECK(vkAllocateMemory(dev, &mai, nullptr, &m));
        VK_CHECK(vkBindBufferMemory(dev, b, m, 0));
        if (mapOut) vkMapMemory(dev, m, 0, sz, 0, mapOut);
    };

    void* umaStagingPtr = nullptr;
    VkBuffer stageBuf, ringSlotBuf, colBuf; VkDeviceMemory stageMem, ringSlotMem, colMem;
    makeBuf(8208, stageBuf, stageMem, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, &umaStagingPtr);
    makeBuf(kMicroChunkOutBytes, ringSlotBuf, ringSlotMem, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, nullptr);
    makeBuf(2048, colBuf, colMem, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, nullptr);

    auto* u = static_cast<uint32_t*>(umaStagingPtr); auto* flt = static_cast<float*>(umaStagingPtr);
    u[0] = 32; u[1] = 1; flt[2] = 0.8f; flt[3] = 1.0f;

    VkDescriptorSetLayoutBinding binds[3] = {
        {0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr},
        {1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr},
        {2, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr}
    };
    VkDescriptorSetLayoutCreateInfo dslci{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, nullptr, 0, 3, binds};
    VkDescriptorSetLayout dsl; VK_CHECK(vkCreateDescriptorSetLayout(dev, &dslci, nullptr, &dsl));
    VkPushConstantRange pcr{VK_SHADER_STAGE_COMPUTE_BIT, 0, 32};
    VkPipelineLayoutCreateInfo plci{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, nullptr, 0, 1, &dsl, 1, &pcr};
    VkPipelineLayout pl; VK_CHECK(vkCreatePipelineLayout(dev, &plci, nullptr, &pl));

    auto spv = loadSpv(home + "/FLG-OS/core/shaders/spv/spen_extrude.comp.spv");
    VkShaderModuleCreateInfo smci{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, nullptr, 0, spv.size() * 4, spv.data()};
    VkShaderModule sm; VK_CHECK(vkCreateShaderModule(dev, &smci, nullptr, &sm));
    VkComputePipelineCreateInfo cpci{VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO, nullptr, 0,
                                     {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_COMPUTE_BIT, sm, "main", nullptr}, pl, VK_NULL_HANDLE, 0};
    VkPipeline pipe; VK_CHECK(vkCreateComputePipelines(dev, VK_NULL_HANDLE, 1, &cpci, nullptr, &pipe));

    VkDescriptorPoolSize dps{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 3};
    VkDescriptorPoolCreateInfo dpci{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, nullptr, 0, 1, 1, &dps};
    VkDescriptorPool dp; VK_CHECK(vkCreateDescriptorPool(dev, &dpci, nullptr, &dp));
    VkDescriptorSetAllocateInfo dsai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, nullptr, dp, 1, &dsl};
    VkDescriptorSet ds; VK_CHECK(vkAllocateDescriptorSets(dev, &dsai, &ds));

    VkDescriptorBufferInfo dbi[3] = {{stageBuf, 0, 8208}, {ringSlotBuf, 0, kMicroChunkOutBytes}, {colBuf, 0, 2048}};
    VkWriteDescriptorSet wds[3] = {
        {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, ds, 0, 0, 1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, nullptr, &dbi[0], nullptr},
        {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, ds, 1, 0, 1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, nullptr, &dbi[1], nullptr},
        {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, ds, 2, 0, 1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, nullptr, &dbi[2], nullptr}
    };
    vkUpdateDescriptorSets(dev, 3, wds, 0, nullptr);
    VkSemaphoreTypeCreateInfo ti{VK_STRUCTURE_TYPE_SEMAPHORE_TYPE_CREATE_INFO, nullptr, VK_SEMAPHORE_TYPE_TIMELINE, 0};
    VkSemaphoreCreateInfo sci{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO, &ti, 0};
    VkSemaphore timelineSem; VK_CHECK(vkCreateSemaphore(dev, &sci, nullptr, &timelineSem));

    VkCommandPoolCreateInfo cmdPci{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, nullptr, VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT, 0};
    VkCommandPool cmdPool; VK_CHECK(vkCreateCommandPool(dev, &cmdPci, nullptr, &cmdPool));
    VkCommandBufferAllocateInfo cbai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, nullptr, cmdPool, VK_COMMAND_BUFFER_LEVEL_PRIMARY, 1};
    VkCommandBuffer cmd; VK_CHECK(vkAllocateCommandBuffers(dev, &cbai, &cmd));

    VkCommandBufferBeginInfo cbbi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    VK_CHECK(vkBeginCommandBuffer(cmd, &cbbi));
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipe);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pl, 0, 1, &ds, 0, nullptr);
    struct { uint32_t vOff, cOff, p0, p1; float ox, oy, oz, invExt; } pc{0, 0, 0, 0, 0.0f, 0.0f, 0.0f, 0.05f};
    vkCmdPushConstants(cmd, pl, VK_SHADER_STAGE_COMPUTE_BIT, 0, 32, &pc);
    vkCmdDispatch(cmd, 128, 1, 1);
    VK_CHECK(vkEndCommandBuffer(cmd));

    std::vector<Capsule> capsules(64);
    for (int i = 0; i < 64; ++i) {
        float t0 = i / 64.0f, t1 = (i + 1) / 64.0f;
        capsules[i] = {t0 * 12.0f, std::sin(t0 * 3.14159f) * 2.0f, 0.0f, 1.0f,
                       t1 * 12.0f, std::sin(t1 * 3.14159f) * 2.0f, 0.0f, 2.0f};
    }

    constexpr size_t kWorkers = 15;
    std::array<SpscRing<RelayPacket, 64>, kWorkers - 1> links;
    std::atomic<bool> running{true};
    std::atomic<uint64_t> doneFrames{0}, physicsHits{0}, bytesStreamed{0}, audioFramesSynth{0};

    AudioControlState audioCtrl;
    audioCtrl.thrusterThrottle.store(0.75f, std::memory_order_relaxed);
    audioCtrl.weldIntensity.store(0.65f, std::memory_order_relaxed);

    const int cores[kWorkers] = {7, 7, 7, 4, 5, 6, 4, 0, 1, 2, 3, 0, 1, 2, 5};
    std::vector<std::thread> threads;

    for (size_t w = 1; w < kWorkers; ++w) {
        threads.emplace_back([&, w]() {
            pinThreadToCore(cores[w]);
            RelayPacket pkt{};
            uint8_t stagingReadBuf[4096];
            ProceduralAudioSynth audioSynth;
            int16_t stereoBlock[800 * 2]; // 800 stereo frames = 16.67ms @ 48kHz

            while (running.load(std::memory_order_acquire)) {
                if (!links[w - 1].tryPop(pkt)) { std::this_thread::yield(); continue; }
                pkt.stageMask |= (1u << w);

                if (w == 4) { // W5 (CPU 5 Perf): Physics collision -> triggers audio impact chime
                    float t = (pkt.frameId % 60) / 59.0f;
                    for (const auto& c : capsules) {
                        if (hitCapsule(t * 12.0f, std::sin(t * 3.14159f) * 2.0f + 0.5f, 0.0f, c, 0.5f)) {
                            physicsHits.fetch_add(1, std::memory_order_relaxed);
                            if ((pkt.frameId % 60) == 1) audioCtrl.impactImpulse.store(1.0f, std::memory_order_relaxed);
                            break;
                        }
                    }
                } else if (w == 5) { // W6 (CPU 6 Perf): Live 48kHz Stereo Procedural Audio DSP
                    audioSynth.renderStereoBlock(stereoBlock, 800, audioCtrl);
                    audioFramesSynth.fetch_add(800, std::memory_order_relaxed);
                } else if (w == 7) { // W8 (CPU 0 Eff): UFS 3.1 pread()
                    ssize_t r = ::pread(vaultFd, stagingReadBuf, 3264, 0);
                    if (r > 0) bytesStreamed.fetch_add(static_cast<uint64_t>(r), std::memory_order_relaxed);
                } else if (w == 12 && belt9 && belt9->magic == 0x464C4739u) { // W13 (CPU 1 Eff): Belt 9 thermal cap
                    pkt.activeCap = belt9->maxDispatchesPerFrame.load(std::memory_order_relaxed);
                }

                if (w + 1 < kWorkers) {
                    while (!links[w].tryPush(pkt) && running.load(std::memory_order_relaxed)) std::this_thread::yield();
                } else { // W15: Adreno 650 Compute Submit + Timeline Semaphore
                    uint64_t sigVal = pkt.frameId;
                    VkTimelineSemaphoreSubmitInfo tsi{VK_STRUCTURE_TYPE_TIMELINE_SEMAPHORE_SUBMIT_INFO, nullptr, 0, nullptr, 1, &sigVal};
                    VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO, &tsi, 0, nullptr, nullptr, 1, &cmd, 1, &timelineSem};
                    vkQueueSubmit(queue, 1, &si, VK_NULL_HANDLE);
                    doneFrames.fetch_add(1, std::memory_order_release);
                }
            }
        });
    }

    pinThreadToCore(cores[0]);
    constexpr uint64_t kFrames = 300;
    auto t0 = high_resolution_clock::now();

    for (uint64_t f = 1; f <= kFrames; ++f) {
        RelayPacket pkt{f, 0x123456789ABCDEF0ULL, 1u, 20u, 1.0f};
        while (!links[0].tryPush(pkt)) std::this_thread::yield();
    }
    while (doneFrames.load(std::memory_order_acquire) < kFrames) std::this_thread::yield();
    VK_CHECK(vkQueueWaitIdle(queue));
    auto t1 = high_resolution_clock::now();

    running.store(false, std::memory_order_release);
    for (auto& t : threads) t.join();

    uint64_t gpuTimeline = 0;
    vkGetSemaphoreCounterValue(dev, timelineSem, &gpuTimeline);
    double totalMs = duration_cast<microseconds>(t1 - t0).count() / 1000.0;
    double avgFrameMs = totalMs / kFrames;

    std::printf("[FLG-OS Master + Audio DSP] 300 End-to-End Frames (UFS + Physics + 48kHz DSP + Adreno 650)\n");
    std::printf("[FLG-OS Master + Audio DSP] Avg Frame Time: %.3f ms (%.0f Theoretical FPS vs 16.67 ms Target)\n",
                avgFrameMs, 1000.0 / avgFrameMs);
    std::printf("[FLG-OS Master + Audio DSP] UFS: %.1f KB | Physics Hits: %llu | Audio Samples: %llu (5.0s) | GPU: %llu\n",
                bytesStreamed.load() / 1024.0,
                static_cast<unsigned long long>(physicsHits.load()),
                static_cast<unsigned long long>(audioFramesSynth.load()),
                static_cast<unsigned long long>(gpuTimeline));

    if (belt9) ::munmap(const_cast<Belt9ThermalState*>(belt9), sizeof(Belt9ThermalState));
    ::close(vaultFd);
    vkDestroySemaphore(dev, timelineSem, nullptr); vkDestroyCommandPool(dev, cmdPool, nullptr);
    vkDestroyDescriptorPool(dev, dp, nullptr); vkDestroyPipeline(dev, pipe, nullptr);
    vkDestroyShaderModule(dev, sm, nullptr); vkDestroyPipelineLayout(dev, pl, nullptr);
    vkDestroyDescriptorSetLayout(dev, dsl, nullptr); vkDestroyBuffer(dev, colBuf, nullptr);
    vkFreeMemory(dev, colMem, nullptr); vkDestroyBuffer(dev, ringSlotBuf, nullptr);
    vkFreeMemory(dev, ringSlotMem, nullptr); vkUnmapMemory(dev, stageMem);
    vkDestroyBuffer(dev, stageBuf, nullptr); vkFreeMemory(dev, stageMem, nullptr);
    vkDestroyDevice(dev, nullptr); vkDestroyInstance(inst, nullptr);
    return 0;
}
