#pragma once
#include <array>
#include <atomic>
#include <cstdint>
#include <sched.h>
#include <thread>

namespace flg {

// Cache-line aligned (64B) SPSC ring queue: zero mutexes, zero syscalls, zero false sharing
template <typename T, size_t Capacity>
class alignas(64) SpscRing {
    static_assert((Capacity & (Capacity - 1)) == 0, "Capacity must be a power of 2");
public:
    bool tryPush(const T& item) noexcept {
        const size_t head = head_.load(std::memory_order_relaxed);
        const size_t next = (head + 1) & (Capacity - 1);
        if (next == tail_.load(std::memory_order_acquire)) return false; // Full
        buf_[head] = item;
        head_.store(next, std::memory_order_release);
        return true;
    }

    bool tryPop(T& out) noexcept {
        const size_t tail = tail_.load(std::memory_order_relaxed);
        if (tail == head_.load(std::memory_order_acquire)) return false; // Empty
        out = buf_[tail];
        tail_.store((tail + 1) & (Capacity - 1), std::memory_order_release);
        return true;
    }

private:
    alignas(64) std::atomic<size_t> head_{0};
    alignas(64) std::atomic<size_t> tail_{0};
    alignas(64) std::array<T, Capacity> buf_{};
};

// Pin calling thread to exact Snapdragon 865+ Kryo 585 core cluster
inline bool pinThreadToCore(int cpuId) noexcept {
    cpu_set_t set;
    CPU_ZERO(&set);
    CPU_SET(cpuId, &set);
    return ::sched_setaffinity(0, sizeof(cpu_set_t), &set) == 0;
}

struct RelayPacket {
    uint64_t frameId;
    uint64_t chunkHash;
    uint32_t stageMask;     // Bitmask of completed workers (bits 0..14)
    uint32_t activeCap;     // Live Belt 9 dispatch cap
    float    simPayload;    // Carries physics/audio/lookahead state down the line
};

} // namespace flg
