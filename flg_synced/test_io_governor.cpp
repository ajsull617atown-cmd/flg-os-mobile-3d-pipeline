#include "../../core/belt9_thermal/belt9_io_governor.hpp"
#include <iostream>
#include <cstdlib>

int main() {
    std::string db_path = std::string(std::getenv("HOME")) + "/FLG-OS/flg-attention-engine/data/flg_attention.sqlite3";
    int fd = ::open(db_path.c_str(), O_RDONLY);
    if (fd < 0) {
        std::cerr << "Failed to open master DB for read test\n";
        return 1;
    }

    Belt9IOGovernor gov(1200.0, 5.0);
    constexpr size_t CHUNK = 256 * 1024; // 256 KB aligned UFS block reads
    std::vector<uint8_t> buf(CHUNK);

    auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < 64; ++i) { // Stream 16 MB in 256 KB chunks
        if (gov.paced_pread(fd, buf.data(), CHUNK, static_cast<off_t>(i) * CHUNK) <= 0) break;
    }
    auto end = std::chrono::steady_clock::now();
    ::close(fd);

    double sec = std::chrono::duration<double>(end - start).count();
    double mb = gov.total_bytes() / (1024.0 * 1024.0);
    std::cout << "[Module 1: Belt9IOGovernor] Streamed " << mb << " MB in " << sec * 1000.0
              << " ms (" << (mb / sec) << " MB/s) | EMA Latency: " << gov.ema_latency_ms()
              << " ms | GC Throttle Events: " << gov.throttle_events() << "\n";
    return 0;
}
