#include "../core/belt9_thermal/flg_belt9_unified.hpp"
#include <cstdio>
#include <cstdlib>
#include <unistd.h>

static uint32_t read_peak_millic(void) {
    uint32_t peak = 35000u;
    // Scan readable thermal zones for peak SoC/battery millidegrees C
    for (int z = 0; z < 16; ++z) {
        char path[64];
        std::snprintf(path, sizeof(path), "/sys/class/thermal/thermal_zone%d/temp", z);
        FILE* f = std::fopen(path, "r");
        if (!f) continue;
        int val = 0;
        if (std::fscanf(f, "%d", &val) == 1) {
            if (val > 1000 && val < 110000 && static_cast<uint32_t>(val) > peak) {
                peak = static_cast<uint32_t>(val);
            }
        }
        std::fclose(f);
    }
    return peak;
}

int main() {
    Belt9ThermalState* shm = flg_open_belt9_shm(true);
    if (!shm) {
        std::perror("flg_open_belt9_shm");
        return 1;
    }

    std::printf("[BELT-9] Active Cooling & Thermal Headroom Governor Online.\n");
    while (true) {
        uint32_t milliC = read_peak_millic();
        float tempC = milliC / 1000.0f;

        uint32_t maxDispatches = 20u;
        const char* profile = "BALANCED (60 FPS)";

        if (tempC <= 36.5f) {
            // Active Peltier cooler / cold chassis detected -> unlock Turbo headroom
            maxDispatches = 24u;
            profile = "ACTIVE-COOLED TURBO (120 FPS)";
        } else if (tempC >= 45.0f) {
            maxDispatches = 6u;
            profile = "THERMAL PROTECT (30 FPS)";
        } else if (tempC >= 41.0f) {
            maxDispatches = 12u;
            profile = "THROTTLE GUARD (45 FPS)";
        }

        shm->peakMilliC.store(milliC, std::memory_order_relaxed);
        shm->maxDispatchesPerFrame.store(maxDispatches, std::memory_order_relaxed);

        std::printf("\r[BELT-9] Peak: %.1fC | Cap: %2u chunks/f | Mode: %-28s",
                    tempC, maxDispatches, profile);
        std::fflush(stdout);
        sleep(2);
    }
    return 0;
}
