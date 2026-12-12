#include "../core/ring_buffer/flg_formats.hpp"
#include "../core/belt9_thermal/flg_thermal_shm.hpp"

#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fcntl.h>
#include <fstream>
#include <sys/mman.h>
#include <unistd.h>
#include <vector>

struct Vec3 {
    float x, y, z;
    Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
    float dot(const Vec3& o) const { return x * o.x + y * o.y + z * o.z; }
};

struct Capsule {
    Vec3 a; float r;
    Vec3 b; float mat;
};

// Fast exact point-to-capsule distance test for zero-G player/drone collision
float distSqPointSegment(Vec3 p, Vec3 a, Vec3 b, Vec3& outClosest) {
    Vec3 ab = b - a;
    float denom = ab.dot(ab);
    float t = (denom > 1e-6f) ? std::fmax(0.0f, std::fmin(1.0f, (p - a).dot(ab) / denom)) : 0.0f;
    outClosest = a + ab * t;
    Vec3 diff = p - outClosest;
    return diff.dot(diff);
}

// Read live RSS RAM in MB from /proc/self/status
float readProcessRssMb() {
    std::ifstream f("/proc/self/status");
    std::string line;
    while (std::getline(f, line)) {
        if (line.rfind("VmRSS:", 0) == 0) {
            long kb = 0;
            std::sscanf(line.c_str(), "VmRSS: %ld kB", &kb);
            return kb / 1024.0f;
        }
    }
    return 0.0f;
}

int main() {
    using namespace std::chrono;

    // 1. Build shared 196 KB static index buffer (511 rings x 32 sides x 6 indices)
    constexpr uint32_t kNumIndices = 511 * 32 * 6;
    std::vector<uint16_t> sharedIndices(kNumIndices);
    uint32_t ptr = 0;
    for (uint32_t r = 0; r < 511; ++r) {
        for (uint32_t s = 0; s < 32; ++s) {
            uint32_t sn = (s + 1) & 31u;
            uint16_t i0 = r * 32 + s, i1 = (r + 1) * 32 + s;
            uint16_t i2 = (r + 1) * 32 + sn, i3 = r * 32 + sn;
            sharedIndices[ptr++] = i0; sharedIndices[ptr++] = i1; sharedIndices[ptr++] = i2;
            sharedIndices[ptr++] = i0; sharedIndices[ptr++] = i2; sharedIndices[ptr++] = i3;
        }
    }

    // 2. Attach to live Belt 9 Thermal Governor SHM
    const Belt9ThermalState* belt9 = nullptr;
    int shmFd = ::open("/data/data/com.termux/files/usr/tmp/flg_belt9_shm.bin", O_RDONLY);
    if (shmFd >= 0) {
        void* p = ::mmap(nullptr, sizeof(Belt9ThermalState), PROT_READ, MAP_SHARED, shmFd, 0);
        ::close(shmFd);
        if (p != MAP_FAILED) belt9 = static_cast<const Belt9ThermalState*>(p);
    }

    // 3. Populate 64 capsules matching the S Pen sculpted bridge
    std::vector<Capsule> bridgeCapsules(64);
    for (int i = 0; i < 64; ++i) {
        float t0 = i / 64.0f, t1 = (i + 1) / 64.0f;
        bridgeCapsules[i] = {{t0 * 12.0f, std::sin(t0 * 3.14159f) * 2.0f, 0.0f}, 1.0f,
                             {t1 * 12.0f, std::sin(t1 * 3.14159f) * 2.0f, 0.0f}, 2.0f};
    }

    // 4. Run 240-frame (4.0 second @ 60 FPS) simulation across all 4 Vertical Slice Beats
    const char* beatNames[4] = {
        "Beat 1: Hangar Boot",
        "Beat 2: 10km Canyon Run",
        "Beat 3: S Pen Bridge Build",
        "Beat 4: Reactor Meltdown"
    };

    uint32_t totalCollisions = 0;
    uint32_t totalChunksStreamed = 0;
    auto simStart = high_resolution_clock::now();

    for (int frame = 0; frame < 240; ++frame) {
        int beat = frame / 60;
        uint32_t cap = (belt9 && belt9->magic == 0x464C4739u)
            ? belt9->maxDispatchesPerFrame.load(std::memory_order_relaxed) : 20u;

        // Simulate predictive chunk streaming bounded by Belt 9 thermal cap
        uint32_t desiredChunks = (beat == 1 || beat == 3) ? 18u : 6u;
        uint32_t dispatched = std::min(desiredChunks, cap);
        totalChunksStreamed += dispatched;

        // Simulate zero-G player capsule traversal across the sculpted S Pen bridge
        float t = (frame % 60) / 59.0f;
        Vec3 playerPos{t * 12.0f, std::sin(t * 3.14159f) * 2.0f + 0.8f, 0.0f};
        for (const auto& c : bridgeCapsules) {
            Vec3 closest{};
            if (distSqPointSegment(playerPos, c.a, c.b, closest) <= (c.r + 0.5f) * (c.r + 0.5f)) {
                ++totalCollisions;
                break;
            }
        }

        if (frame % 60 == 59) {
            float tempC = (belt9 && belt9->magic == 0x464C4739u)
                ? (belt9->peakMilliC.load(std::memory_order_relaxed) / 1000.0f) : 0.0f;
            std::printf("[Months 10-12 HUD] %-26s | Cap: %2u/f | Temp: %.1fC | RSS: %.1f MB | Bridge Hits: %u\n",
                        beatNames[beat], cap, tempC, readProcessRssMb(), totalCollisions);
        }
    }

    double elapsedMs = duration_cast<microseconds>(high_resolution_clock::now() - simStart).count() / 1000.0;
    std::printf("[Months 10-12 Verify] Shared Index Buffer: %zu KB | 240 Frames CPU Time: %.2f ms | Chunks Streamed: %u\n",
                (sharedIndices.size() * sizeof(uint16_t)) / 1024, elapsedMs, totalChunksStreamed);

    if (belt9) ::munmap(const_cast<Belt9ThermalState*>(belt9), sizeof(Belt9ThermalState));
    return 0;
}
