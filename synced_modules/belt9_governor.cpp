#include "flg_thermal_shm.hpp"

#include <algorithm>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <iostream>
#include <sched.h>
#include <string>
#include <sys/mman.h>
#include <thread>
#include <unistd.h>
#include <vector>

namespace {
volatile std::sig_atomic_t gRunning = 1;

void handleSignal(int) { gRunning = 0; }

void pinToEfficiencyCore() {
    cpu_set_t cpuset;
    CPU_ZERO(&cpuset);
    CPU_SET(0, &cpuset);
    CPU_SET(1, &cpuset);
    sched_setaffinity(0, sizeof(cpu_set_t), &cpuset);
}

uint64_t nowMs() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

enum class SensorDomain { Ignore, SkinOrBattery, SiliconJunction };

struct ThermalSensor {
    std::string type;
    std::string tempPath;
    SensorDomain domain;
};

SensorDomain classifySensor(const std::string& t) {
    // Exterior skin / battery thermistors (38C / 42C thresholds)
    if (t.find("battery") != std::string::npos ||
        t.find("skin") != std::string::npos ||
        t.find("quiet-therm") != std::string::npos ||
        t.find("xo-therm") != std::string::npos) {
        return SensorDomain::SkinOrBattery;
    }
    // Internal Snapdragon 865+ CPU/GPU die junctions (68C / 78C thresholds)
    if (t.find("cpu-") != std::string::npos ||
        t.find("gpuss-") != std::string::npos ||
        t.find("cpuss-") != std::string::npos) {
        return SensorDomain::SiliconJunction;
    }
    return SensorDomain::Ignore;
}

std::vector<ThermalSensor> discoverSensors() {
    std::vector<ThermalSensor> sensors;
    DIR* dir = opendir("/sys/class/thermal");
    if (!dir) return sensors;

    struct dirent* ent = nullptr;
    while ((ent = readdir(dir)) != nullptr) {
        if (std::strncmp(ent->d_name, "thermal_zone", 12) != 0) continue;

        std::string base = std::string("/sys/class/thermal/") + ent->d_name;
        FILE* fType = std::fopen((base + "/type").c_str(), "r");
        if (!fType) continue;

        char typeBuf[128] = {0};
        if (std::fgets(typeBuf, sizeof(typeBuf), fType)) {
            size_t len = std::strlen(typeBuf);
            while (len > 0 && (typeBuf[len - 1] == '\n' || typeBuf[len - 1] == '\r')) {
                typeBuf[--len] = '\0';
            }
        }
        std::fclose(fType);

        SensorDomain dom = classifySensor(typeBuf);
        if (dom == SensorDomain::Ignore) continue;

        std::string tempPath = base + "/temp";
        FILE* fTemp = std::fopen(tempPath.c_str(), "r");
        if (fTemp) {
            std::fclose(fTemp);
            sensors.push_back({typeBuf, tempPath, dom});
        }
    }
    closedir(dir);
    return sensors;
}

void readTemperatures(const std::vector<ThermalSensor>& sensors,
                      int32_t& outPeakSkinMilliC, std::string& outSkinZone,
                      int32_t& outPeakDieMilliC, std::string& outDieZone) {
    outPeakSkinMilliC = -1;
    outPeakDieMilliC = -1;

    for (const auto& s : sensors) {
        FILE* f = std::fopen(s.tempPath.c_str(), "r");
        if (!f) continue;

        long raw = 0;
        if (std::fscanf(f, "%ld", &raw) == 1) {
            int32_t milliC = (raw > 1000) ? static_cast<int32_t>(raw) : static_cast<int32_t>(raw * 1000);
            if (milliC <= 0 || milliC >= 115000) {
                std::fclose(f);
                continue;
            }
            if (s.domain == SensorDomain::SkinOrBattery && milliC > outPeakSkinMilliC) {
                outPeakSkinMilliC = milliC;
                outSkinZone = s.type;
            } else if (s.domain == SensorDomain::SiliconJunction && milliC > outPeakDieMilliC) {
                outPeakDieMilliC = milliC;
                outDieZone = s.type;
            }
        }
        std::fclose(f);
    }
}
} // namespace

int main(int argc, char** argv) {
    std::signal(SIGINT, handleSignal);
    std::signal(SIGTERM, handleSignal);
    pinToEfficiencyCore();

    const char* shmPath = (argc > 1) ? argv[1] : "/data/data/com.termux/files/usr/tmp/flg_belt9_shm.bin";
    int fd = ::open(shmPath, O_RDWR | O_CREAT, 0666);
    if (fd < 0 || ::ftruncate(fd, sizeof(Belt9ThermalState)) != 0) {
        std::perror("SHM setup failed");
        return 1;
    }

    void* ptr = ::mmap(nullptr, sizeof(Belt9ThermalState), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    ::close(fd);
    if (ptr == MAP_FAILED) return 1;

    auto* state = new (ptr) Belt9ThermalState{};
    state->magic = 0x464C4739u;
    state->version = 1u;

    auto sensors = discoverSensors();
    std::cout << "[Belt 9] Active | Filtered Sensors: " << sensors.size() << " | SHM: " << shmPath << "\n";

    uint32_t currentTier = 0;

    while (gRunning) {
        int32_t skinMilliC = -1, dieMilliC = -1;
        std::string skinZone = "n/a", dieZone = "n/a";
        readTemperatures(sensors, skinMilliC, skinZone, dieMilliC, dieZone);

        // Compute tier independently for Skin (38C/42C) and Die Junction (68C/78C), take worst
        uint32_t targetTier = 0;
        if (skinMilliC >= 42000 || dieMilliC >= 78000) targetTier = 2;
        else if (skinMilliC >= 38000 || dieMilliC >= 68000) targetTier = 1;

        // 1.5C hysteresis on step-down
        if (targetTier > currentTier) {
            currentTier = targetTier;
        } else if (targetTier < currentTier) {
            bool safeToDropTo0 = (skinMilliC < 36500 && dieMilliC < 66000);
            bool safeToDropTo1 = (skinMilliC < 40500 && dieMilliC < 76000);
            if (currentTier == 2 && safeToDropTo0) currentTier = 0;
            else if (currentTier == 2 && safeToDropTo1) currentTier = 1;
            else if (currentTier == 1 && safeToDropTo0) currentTier = 0;
        }

        uint32_t maxDispatches = (currentTier == 0) ? 20u : (currentTier == 1 ? 8u : 2u);
        uint32_t learningStride = (currentTier == 0) ? 1u : (currentTier == 1 ? 4u : 0u);
        uint32_t fanDuty = (currentTier == 0) ? 90u : (currentTier == 1 ? 180u : 255u);

        state->peakMilliC.store(std::max(skinMilliC, dieMilliC), std::memory_order_relaxed);
        state->thermalTier.store(currentTier, std::memory_order_relaxed);
        state->maxDispatchesPerFrame.store(maxDispatches, std::memory_order_relaxed);
        state->aiLearningStride.store(learningStride, std::memory_order_relaxed);
        state->fanPwmDuty.store(fanDuty, std::memory_order_relaxed);
        state->heartbeatMs.store(nowMs(), std::memory_order_release);

        std::printf("\r\033[K[Belt 9] Skin: %.1fC (%s) | Die: %.1fC (%s) | Tier: %u | Cap: %u/f",
                    skinMilliC / 1000.0, skinZone.c_str(),
                    dieMilliC / 1000.0, dieZone.c_str(),
                    currentTier, maxDispatches);
        std::fflush(stdout);

        std::this_thread::sleep_for(std::chrono::milliseconds(250));
    }

    std::cout << "\n[Belt 9] Stopped.\n";
    ::munmap(ptr, sizeof(Belt9ThermalState));
    return 0;
}
