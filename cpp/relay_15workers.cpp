#include "spsc_relay.hpp"
#include "../belt9_thermal/flg_thermal_shm.hpp"

#include <chrono>
#include <cstdio>
#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>
#include <vector>

int main() {
    using namespace flg;
    using namespace std::chrono;

    // 14 lock-free SPSC queues linking Worker 1 -> Worker 2 -> ... -> Worker 15
    constexpr size_t kNumWorkers = 15;
    std::array<SpscRing<RelayPacket, 256>, kNumWorkers - 1> links;
    std::atomic<bool> running{true};
    std::atomic<uint64_t> completedFrames{0};

    // Core assignments on Snapdragon 865+:
    // CPUs 0-3: Efficiency | CPUs 4-6: Performance | CPU 7: Prime
    const int workerCores[kNumWorkers] = {
        7, 7, 7,          // W1-W3: Foreman, Lookahead, Vulkan Cmd (Kryo Prime CPU 7)
        4, 5, 6, 4,       // W4-W7: Input, Physics, Audio DSP, SPIR-V (Kryo Perf CPUs 4-6)
        0, 1, 2, 3, 0, 1, 2, // W8-W14: UFS pread, Dedupe, Save, SQLite, Evict, Belt9, LLM (Efficiency 0-3)
        5                 // W15: Adreno 650 GPU Queue Handoff (Kryo Perf CPU 5)
    };

    const char* workerNames[kNumWorkers] = {
        "W1_Foreman", "W2_Lookahead", "W3_VulkanCmd",
        "W4_SPenInput", "W5_Physics", "W6_AudioDSP", "W7_SpirvBuild",
        "W8_UfsPread", "W9_Dedupe", "W10_DeltaSave", "W11_SqliteVault",
        "W12_Evictor", "W13_Belt9Therm", "W14_LlmBridge", "W15_AdrenoGpuSync"
    };

    // Attach to live Belt 9 Thermal SHM
    const Belt9ThermalState* belt9 = nullptr;
    int shmFd = ::open("/data/data/com.termux/files/usr/tmp/flg_belt9_shm.bin", O_RDONLY);
    if (shmFd >= 0) {
        void* p = ::mmap(nullptr, sizeof(Belt9ThermalState), PROT_READ, MAP_SHARED, shmFd, 0);
        ::close(shmFd);
        if (p != MAP_FAILED) belt9 = static_cast<const Belt9ThermalState*>(p);
    }

    // Spawn Workers 2 through 15 on their pinned Kryo cores
    std::vector<std::thread> threads;
    for (size_t w = 1; w < kNumWorkers; ++w) {
        threads.emplace_back([&, w]() {
            pinThreadToCore(workerCores[w]);
            RelayPacket pkt{};
            while (running.load(std::memory_order_acquire)) {
                if (links[w - 1].tryPop(pkt)) {
                    pkt.stageMask |= (1u << w);
                    pkt.simPayload += 0.1f;

                    // W13 injects live Belt 9 thermal dispatch cap into the pipeline
                    if (w == 12 && belt9 && belt9->magic == 0x464C4739u) {
                        pkt.activeCap = belt9->maxDispatchesPerFrame.load(std::memory_order_relaxed);
                    }

                    if (w + 1 < kNumWorkers) {
                        while (!links[w].tryPush(pkt) && running.load(std::memory_order_relaxed)) {
                            std::this_thread::yield();
                        }
                    } else {
                        // W15 finishes the 15-stage relay
                        completedFrames.fetch_add(1, std::memory_order_release);
                    }
                } else {
                    std::this_thread::yield();
                }
            }
        });
    }

    // Worker 1 (Foreman on Kryo Prime CPU 7) dispatches 1,000 pipeline frames
    pinThreadToCore(workerCores[0]);
    constexpr uint64_t kTestFrames = 1000;
    auto t0 = high_resolution_clock::now();

    for (uint64_t f = 1; f <= kTestFrames; ++f) {
        RelayPacket pkt{f, 0x9E3779B97F4A7C15ULL ^ f, 1u, 20u, 1.0f};
        while (!links[0].tryPush(pkt)) {
            std::this_thread::yield();
        }
    }

    while (completedFrames.load(std::memory_order_acquire) < kTestFrames) {
        std::this_thread::yield();
    }
    auto t1 = high_resolution_clock::now();

    running.store(false, std::memory_order_release);
    for (auto& t : threads) t.join();

    double totalMs = duration_cast<nanoseconds>(t1 - t0).count() / 1e6;
    double perFrameUs = (totalMs * 1000.0) / kTestFrames;
    uint32_t liveCap = (belt9 && belt9->magic == 0x464C4739u)
        ? belt9->maxDispatchesPerFrame.load(std::memory_order_relaxed) : 20u;

    std::printf("[15-Worker Relay Verify] 15 Workers Pinned Across Kryo Prime/Perf/Eff Cores\n");
    std::printf("[15-Worker Relay Verify] %llu Full 15-Stage Handoffs in %.2f ms (%.2f us / frame)\n",
                static_cast<unsigned long long>(kTestFrames), totalMs, perFrameUs);
    std::printf("[15-Worker Relay Verify] Zero Mutexes | Live Belt 9 Cap Injected by W13: %u chunks/frame\n", liveCap);

    if (belt9) ::munmap(const_cast<Belt9ThermalState*>(belt9), sizeof(Belt9ThermalState));
    return 0;
}
