#pragma once
#include <atomic>
#include <cstdint>
#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>

#define FLG_BELT9_SHM_PATH "/data/data/com.termux/files/usr/tmp/flg_belt9_shm.bin"
#define FLG_BELT9_MAGIC    0x464C4739u

struct alignas(64) Belt9ThermalState {
    uint32_t magic;                               // 0x464C4739u ("FLG9")
    std::atomic<uint32_t> maxDispatchesPerFrame;  // Thermal chunk cap (e.g. 20 -> 10 -> 4)
    std::atomic<uint32_t> peakMilliC;             // SoC/Battery temp in millidegrees C
    std::atomic<uint32_t> activeGlyphProfile;     // 0=SPen, 1=Xbox, 2=PS5, 3=Nintendo
    std::atomic<float>    emitterX;               // Normalized [0.0, 1.0] S Pen / Stick X
    std::atomic<float>    emitterY;               // Normalized [0.0, 1.0] S Pen / Stick Y
    std::atomic<float>    triggerLoad;            // Normalized [0.0, 1.0] R2/RT boost
    uint8_t               _pad[36];               // Pad to exact 64-byte L1 cache line
};

static_assert(sizeof(Belt9ThermalState) == 64, "Belt9ThermalState must be 64 bytes");

inline Belt9ThermalState* flg_open_belt9_shm(bool writable) {
    int flags = writable ? (O_CREAT | O_RDWR) : O_RDONLY;
    int fd = ::open(FLG_BELT9_SHM_PATH, flags, 0600);
    if (fd < 0) return nullptr;
    if (writable && ::ftruncate(fd, sizeof(Belt9ThermalState)) != 0) {
        ::close(fd);
        return nullptr;
    }
    int prot = writable ? (PROT_READ | PROT_WRITE) : PROT_READ;
    void* ptr = ::mmap(nullptr, sizeof(Belt9ThermalState), prot, MAP_SHARED, fd, 0);
    ::close(fd);
    if (ptr == MAP_FAILED) return nullptr;
    auto* state = static_cast<Belt9ThermalState*>(ptr);
    if (writable && state->magic != FLG_BELT9_MAGIC) {
        state->magic = FLG_BELT9_MAGIC;
        state->maxDispatchesPerFrame.store(20u, std::memory_order_relaxed);
        state->peakMilliC.store(36000u, std::memory_order_relaxed);
        state->activeGlyphProfile.store(0u, std::memory_order_relaxed);
        state->emitterX.store(0.5f, std::memory_order_relaxed);
        state->emitterY.store(0.5f, std::memory_order_relaxed);
        state->triggerLoad.store(0.25f, std::memory_order_relaxed);
    }
    return state;
}
