#pragma once
#include <cstdio>
#include <cstring>
#include <chrono>
#include <thread>

namespace flg {

struct FanGovernorState {
    int gear = 1;
    int target_fps = 60;
    bool dirty_rect_only = false;
    float tsr_scale = 0.75f;
    bool bloom_enabled = true;
    int hud_hz = 30;
};

inline bool readFanStateJson(const char* path, FanGovernorState& out) {
    FILE* f = std::fopen(path, "rb");
    if (!f) return false;
    char buf[1024] = {0};
    std::size_t n = std::fread(buf, 1, sizeof(buf) - 1, f);
    std::fclose(f);
    if (n == 0) return false;

    if (const char* p = std::strstr(buf, "\"gear\":")) std::sscanf(p + 7, "%d", &out.gear);
    if (const char* p = std::strstr(buf, "\"target_fps\":")) std::sscanf(p + 13, "%d", &out.target_fps);
    if (const char* p = std::strstr(buf, "\"tsr_scale\":")) std::sscanf(p + 12, "%f", &out.tsr_scale);
    if (const char* p = std::strstr(buf, "\"hud_hz\":")) std::sscanf(p + 9, "%d", &out.hud_hz);
    out.dirty_rect_only = (std::strstr(buf, "\"dirty_rect_only\": true") != nullptr);
    out.bloom_enabled   = (std::strstr(buf, "\"bloom_enabled\": true") != nullptr);
    return true;
}

// Call once per main-loop iteration; returns false when GPU should sleep (0-FPS cryo idle)
inline bool shouldRenderFrame(
    const char* statePath,
    FanGovernorState& st,
    bool hasSpenOrCameraEvent,
    std::chrono::steady_clock::time_point& lastFrameTime
) {
    readFanStateJson(statePath, st);
    if (st.dirty_rect_only && !hasSpenOrCameraEvent) {
        std::this_thread::sleep_for(std::chrono::milliseconds(33));
        return false;
    }
    auto now = std::chrono::steady_clock::now();
    long minFrameUs = 1000000L / (st.target_fps > 0 ? st.target_fps : 30);
    auto elapsedUs = std::chrono::duration_cast<std::chrono::microseconds>(now - lastFrameTime).count();
    if (elapsedUs < minFrameUs) {
        std::this_thread::sleep_for(std::chrono::microseconds(minFrameUs - elapsedUs));
    }
    lastFrameTime = std::chrono::steady_clock::now();
    return true;
}

} // namespace flg
