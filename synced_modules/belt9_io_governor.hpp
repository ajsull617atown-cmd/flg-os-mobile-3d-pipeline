#pragma once
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <fcntl.h>
#include <unistd.h>
#include <vector>

// MIT-inspired Dynamic Flash Latency & Thermal-Aware I/O Pacer
class Belt9IOGovernor {
public:
    explicit Belt9IOGovernor(double target_mbps = 1200.0, double spike_threshold_ms = 8.0)
        : target_mbps_(target_mbps), spike_threshold_ms_(spike_threshold_ms), ema_latency_ms_(1.0) {}

    // Reads a chunk via pread() while monitoring NAND tail-latency spikes
    ssize_t paced_pread(int fd, void* buf, size_t count, off_t offset) {
        auto t0 = std::chrono::steady_clock::now();
        ssize_t bytes = ::pread(fd, buf, count, offset);
        auto t1 = std::chrono::steady_clock::now();

        if (bytes > 0) {
            double elapsed_ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
            ema_latency_ms_ = 0.85 * ema_latency_ms_ + 0.15 * elapsed_ms;

            // If UFS flash controller hits a GC latency spike, back off briefly to save power/heat
            if (elapsed_ms > spike_threshold_ms_ || elapsed_ms > ema_latency_ms_ * 2.5) {
                uint32_t backoff_us = static_cast<uint32_t>((elapsed_ms - ema_latency_ms_) * 250.0);
                if (backoff_us > 15000) backoff_us = 15000; // cap at 15ms
                ::usleep(backoff_us);
                throttle_events_++;
            }
            total_bytes_ += static_cast<uint64_t>(bytes);
        }
        return bytes;
    }

    double ema_latency_ms() const { return ema_latency_ms_; }
    uint64_t throttle_events() const { return throttle_events_; }
    uint64_t total_bytes() const { return total_bytes_; }

private:
    double target_mbps_;
    double spike_threshold_ms_;
    double ema_latency_ms_;
    uint64_t throttle_events_ = 0;
    uint64_t total_bytes_ = 0;
};
