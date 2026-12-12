#include "../../core/belt9_thermal/belt9_direct_stream.hpp"
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <string>

int main() {
    std::string db_path = std::string(std::getenv("HOME")) + "/FLG-OS/flg-attention-engine/data/flg_attention.sqlite3";
    Belt9DirectStream stream;
    constexpr size_t CHUNK = 1024 * 1024; // 1 MB 4KB-aligned ring buffer

    if (!stream.open_file(db_path.c_str(), CHUNK)) {
        std::cerr << "Failed to open stream\n";
        return 1;
    }

    auto t0 = std::chrono::steady_clock::now();
    size_t total = 0;
    for (int i = 0; i < 32; ++i) { // Stream 32 MB with zero OS page cache footprint
        ssize_t n = stream.read_aligned_chunk(static_cast<off_t>(i) * CHUNK, CHUNK);
        if (n <= 0) break;
        total += static_cast<size_t>(n);
    }
    auto t1 = std::chrono::steady_clock::now();
    double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
    double mb = total / (1024.0 * 1024.0);

    std::cout << "[Module 2: Belt9DirectStream] Mode: " << (stream.is_o_direct() ? "O_DIRECT (Zero Page Cache)" : "FADV_DONTNEED")
              << " | Streamed " << mb << " MB in " << ms << " ms (" << (mb / (ms / 1000.0)) << " MB/s)\n";
    return 0;
}
