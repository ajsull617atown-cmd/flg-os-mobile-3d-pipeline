#pragma once
#include <atomic>
#include <cstdint>

// 64-byte cache-line aligned shared memory block read by Vulkan & Belts 1-8
struct alignas(64) Belt9ThermalState {
    uint32_t magic;                     // 0x464C4739 ("FLG9")
    uint32_t version;                   // 1
    std::atomic<uint64_t> heartbeatMs;  // Updated every 250 ms by Belt 9
    std::atomic<int32_t>  peakMilliC;   // Peak SoC/skin temp in millidegrees C (e.g., 38500 = 38.5 C)
    std::atomic<uint32_t> thermalTier;  // 0=COOL (<38C), 1=WARM (38-42C), 2=HOT (>42C)
    std::atomic<uint32_t> maxDispatchesPerFrame; // 20 (Cool), 8 (Warm), 2 (Hot)
    std::atomic<uint32_t> aiLearningStride;      // 1 (every frame), 4 (every 4th), 0 (paused)
    std::atomic<uint32_t> fanPwmDuty;            // 0..255 external USB-C/GPIO cooler target
    uint8_t  reserved[24];
};
static_assert(sizeof(Belt9ThermalState) == 64, "Belt9ThermalState must fit in one 64B cache line");
