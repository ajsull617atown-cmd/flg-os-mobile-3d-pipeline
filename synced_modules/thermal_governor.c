#include "../ipc/flg_shm.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <time.h>

static float read_temp_c(void) {
    FILE *f = fopen("/sys/class/thermal/thermal_zone0/temp", "r");
    if (f) {
        int milli = 0;
        if (fscanf(f, "%d", &milli) == 1) { fclose(f); return milli / 1000.0f; }
        fclose(f);
    }
    // Fallback via termux-api if /sys thermal is restricted
    FILE *p = popen("termux-battery-status 2>/dev/null | grep -o '\"temperature\": [0-9.]*' | awk '{print $2}'", "r");
    float temp = 36.0f;
    if (p) { fscanf(p, "%f", &temp); pclose(p); }
    return temp;
}

int main(void) {
    flg_shm_block_t *shm = flg_shm_open_rw();
    if (!shm) { perror("flg_shm_open_rw"); return 1; }

    printf("[GOVERNOR] Zero-copy thermal & FPS governor active.\n");
    while (true) {
        float temp_c = read_temp_c();
        float norm_therm = (temp_c - 32.0f) / 16.0f; // 32C=0.0 -> 48C=1.0
        if (norm_therm < 0.0f) norm_therm = 0.0f;
        if (norm_therm > 1.0f) norm_therm = 1.0f;

        uint32_t fps = 120, octaves = 3;
        if (temp_c >= 45.0f)      { fps = 30; octaves = 1; }
        else if (temp_c >= 40.0f) { fps = 60; octaves = 2; }

        // Lock-free seqlock write
        uint64_t s = atomic_load_explicit(&shm->seq, memory_order_relaxed);
        atomic_store_explicit(&shm->seq, s + 1, memory_order_release);
        shm->uThermal       = norm_therm;
        shm->target_fps     = fps;
        shm->shader_octaves = octaves;
        atomic_store_explicit(&shm->seq, s + 2, memory_order_release);

        printf("[GOV] Temp: %.1fC -> Cap: %u FPS | Shader Octaves: %u\n", temp_c, fps, octaves);
        sleep(2);
    }
    return 0;
}
