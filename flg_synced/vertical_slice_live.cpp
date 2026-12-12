#include "../core/belt9_thermal/flg_belt9_unified.hpp"
#include "../core/belt9_thermal/flg_rss_meter.hpp"
#include <SDL2/SDL.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

struct Vec3 {
    float x, y, z;
    Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
    float dot(const Vec3& o) const { return x * o.x + y * o.y + z * o.z; }
};

struct Capsule { Vec3 a; float r; Vec3 b; float mat; };

static float distSqPointSegment(Vec3 p, Vec3 a, Vec3 b, Vec3& outClosest) {
    Vec3 ab = b - a;
    float denom = ab.dot(ab);
    float t = (denom > 1e-6f) ? std::clamp((p - a).dot(ab) / denom, 0.0f, 1.0f) : 0.0f;
    outClosest = a + ab * t;
    Vec3 diff = p - outClosest;
    return diff.dot(diff);
}

int main() {
    using namespace std::chrono;

    // 1. Prebuild shared 196 KB static index topology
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

    // 2. Attach to unified Belt 9 + Input Shared Memory
    Belt9ThermalState* belt9 = flg_open_belt9_shm(true);
    FlgRssMeter rssMeter;

    // 3. Init SDL2 Hot-Plug GameController
    SDL_Init(SDL_INIT_GAMECONTROLLER | SDL_INIT_TIMER);
    SDL_GameController* pad = nullptr;
    for (int i = 0; i < SDL_NumJoysticks(); ++i) {
        if (SDL_IsGameController(i)) {
            pad = SDL_GameControllerOpen(i);
            if (pad && SDL_GameControllerHasLED(pad)) SDL_GameControllerSetLED(pad, 255, 59, 31);
            break;
        }
    }

    // 4. Populate 64 S Pen bridge capsules
    std::vector<Capsule> bridgeCapsules(64);
    for (int i = 0; i < 64; ++i) {
        float t0 = i / 64.0f, t1 = (i + 1) / 64.0f;
        bridgeCapsules[i] = {{t0 * 12.0f, std::sin(t0 * 3.14159f) * 2.0f, 0.0f}, 1.0f,
                             {t1 * 12.0f, std::sin(t1 * 3.14159f) * 2.0f, 0.0f}, 2.0f};
    }

    const char* beatNames[4] = {
        "Beat 1: Hangar Boot", "Beat 2: 10km Canyon Run",
        "Beat 3: S Pen Bridge Build", "Beat 4: Reactor Meltdown"
    };

    uint32_t totalCollisions = 0, totalChunksStreamed = 0;
    float navT = 0.0f, navYOffset = 0.8f;
    auto simStart = high_resolution_clock::now();

    for (int frame = 0; frame < 240; ++frame) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_CONTROLLERDEVICEADDED && !pad) {
                pad = SDL_GameControllerOpen(ev.cdevice.which);
                if (pad && SDL_GameControllerHasLED(pad)) SDL_GameControllerSetLED(pad, 255, 59, 31);
            } else if (ev.type == SDL_CONTROLLERDEVICEREMOVED && pad) {
                SDL_GameControllerClose(pad);
                pad = nullptr;
            }
        }

        int beat = frame / 60;
        uint32_t cap = (belt9 && belt9->magic == FLG_BELT9_MAGIC)
            ? belt9->maxDispatchesPerFrame.load(std::memory_order_relaxed) : 20u;

        uint32_t desiredChunks = (beat == 1 || beat == 3) ? 18u : 6u;
        totalChunksStreamed += std::min(desiredChunks, cap);

        // Drive playerPos from live SDL2 stick or SHM S Pen coordinates (fallback to auto-sweep)
        if (pad) {
            float lx = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTX) / 32767.0f;
            float ly = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTY) / 32767.0f;
            if (std::fabs(lx) > 0.08f) navT = std::clamp(navT + lx * 0.02f, 0.0f, 1.0f);
            if (std::fabs(ly) > 0.08f) navYOffset = std::clamp(navYOffset - ly * 0.05f, -1.5f, 2.5f);
            if (belt9) {
                belt9->emitterX.store(navT, std::memory_order_relaxed);
                belt9->emitterY.store(std::clamp(0.5f + navYOffset * 0.2f, 0.0f, 1.0f), std::memory_order_relaxed);
            }
        } else if (belt9 && std::fabs(belt9->emitterX.load(std::memory_order_relaxed) - 0.5f) > 0.01f) {
            navT = belt9->emitterX.load(std::memory_order_relaxed);
        } else {
            navT = (frame % 60) / 59.0f;
        }

        Vec3 playerPos{navT * 12.0f, std::sin(navT * 3.14159f) * 2.0f + navYOffset, 0.0f};
        for (const auto& c : bridgeCapsules) {
            Vec3 closest{};
            if (distSqPointSegment(playerPos, c.a, c.b, closest) <= (c.r + 0.5f) * (c.r + 0.5f)) {
                ++totalCollisions;
                break;
            }
        }

        if (frame % 60 == 59) {
            float tempC = (belt9 && belt9->magic == FLG_BELT9_MAGIC)
                ? (belt9->peakMilliC.load(std::memory_order_relaxed) / 1000.0f) : 0.0f;
            std::printf("[FLG-SLICE] %-26s | Cap: %2u/f | Temp: %.1fC | RSS: %.1f MB | Hits: %u\n",
                        beatNames[beat], cap, tempC, rssMeter.readMb(), totalCollisions);
        }
    }

    double elapsedMs = duration_cast<microseconds>(high_resolution_clock::now() - simStart).count() / 1000.0;
    std::printf("[VERIFY] IndexBuf: %zu KB | 240f CPU: %.2f ms | Chunks: %u\n",
                (sharedIndices.size() * sizeof(uint16_t)) / 1024, elapsedMs, totalChunksStreamed);

    if (pad) SDL_GameControllerClose(pad);
    if (belt9) ::munmap(belt9, sizeof(Belt9ThermalState));
    SDL_Quit();
    return 0;
}
