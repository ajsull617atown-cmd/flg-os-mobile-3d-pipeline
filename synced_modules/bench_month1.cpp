#include "flg_formats.hpp"
#include "../belt9_thermal/flg_thermal_shm.hpp"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <string>
#include <sys/mman.h>
#include <unistd.h>

int main() {
    using namespace std::chrono;

    // 1. Read live Belt 9 thermal throttle cap from shared memory
    const char* shmPath = "/data/data/com.termux/files/usr/tmp/flg_belt9_shm.bin";
    int shmFd = ::open(shmPath, O_RDONLY);
    uint32_t activeCap = 20;
    float tempC = 0.0f;
    if (shmFd >= 0) {
        auto* shm = static_cast<const Belt9ThermalState*>(
            ::mmap(nullptr, sizeof(Belt9ThermalState), PROT_READ, MAP_SHARED, shmFd, 0));
        ::close(shmFd);
        if (shm != MAP_FAILED && shm->magic == 0x464C4739u) {
            activeCap = shm->maxDispatchesPerFrame.load(std::memory_order_acquire);
            tempC = shm->peakMilliC.load(std::memory_order_relaxed) / 1000.0f;
        }
    }

    // 2. Write a 4 KB page-aligned test chunk to vault_80x.bin and benchmark 1,000 pread() calls
    std::string fullVault = std::string(std::getenv("HOME")) + "/FLG-OS/core/belt8_vault/vault_80x.bin";
    int vfd = ::open(fullVault.c_str(), O_RDWR | O_CREAT, 0644);
    if (vfd < 0) {
        std::perror("Failed to open vault_80x.bin");
        return 1;
    }

    alignas(4096) uint8_t writePage[flg::kFlashPageBytes] = {0};
    auto* hdr = reinterpret_cast<flg::VaultChunkHeader*>(writePage);
    hdr->magic = 0x464C4738u;
    hdr->schemaVersion = flg::kFormatSchemaVersion;
    hdr->beltDomain = 1;
    hdr->chunkHash = 0x123456789ABCDEF0ULL;
    hdr->compressedBytes = 3200;
    hdr->uncompressedBytes = flg::kMicroChunkOutBytes;

    ::pwrite(vfd, writePage, flg::kFlashPageBytes, 0);

    alignas(4096) uint8_t dmaStaging[flg::kFlashPageBytes];
    constexpr int kIters = 1000;
    auto t0 = high_resolution_clock::now();
    for (int i = 0; i < kIters; ++i) {
        ssize_t r = ::pread(vfd, dmaStaging, 3264, 0);
        if (r != 3264) break;
    }
    auto t1 = high_resolution_clock::now();
    ::close(vfd);

    double avgUs = duration_cast<nanoseconds>(t1 - t0).count() / (1000.0 * kIters);
    std::printf("[Month 1 Verify] Belt 9 Live Peak Temp: %.1fC | Frame Cap: %u chunks/frame\n", tempC, activeCap);
    std::printf("[Month 1 Verify] UFS 3.1 pread(3.2 KB) avg latency: %.2f us (Target: < 50.00 us)\n", avgUs);
    return 0;
}
