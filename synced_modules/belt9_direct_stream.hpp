#pragma once
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <unistd.h>

// Zero-page-cache O_DIRECT aligned block streamer for mobile LPDDR5 conservation
class Belt9DirectStream {
public:
    static constexpr size_t ALIGN = 4096; // UFS 3.1 physical logical block alignment

    Belt9DirectStream() = default;
    ~Belt9DirectStream() { close_stream(); }

    bool open_file(const char* path, size_t ring_bytes) {
        ring_size_ = (ring_bytes + ALIGN - 1) & ~(ALIGN - 1);
        if (::posix_memalign(&ring_buf_, ALIGN, ring_size_) != 0) return false;

        // O_DIRECT bypasses Android OS page cache so streamed weights never bloat RAM
        fd_ = ::open(path, O_RDONLY | O_DIRECT);
        if (fd_ < 0) {
            // Fallback for filesystems that restrict O_DIRECT + posix_fadvise DONTNEED
            fd_ = ::open(path, O_RDONLY);
            direct_active_ = false;
        } else {
            direct_active_ = true;
        }
        return fd_ >= 0;
    }

    ssize_t read_aligned_chunk(off_t aligned_offset, size_t bytes) {
        size_t req = (bytes + ALIGN - 1) & ~(ALIGN - 1);
        if (req > ring_size_) req = ring_size_;
        ssize_t n = ::pread(fd_, ring_buf_, req, aligned_offset);
        if (n > 0 && !direct_active_) {
            // Explicitly evict from Linux page cache immediately after read
            ::posix_fadvise(fd_, aligned_offset, req, POSIX_FADV_DONTNEED);
        }
        return n;
    }

    void* buffer() const { return ring_buf_; }
    bool is_o_direct() const { return direct_active_; }

    void close_stream() {
        if (fd_ >= 0) { ::close(fd_); fd_ = -1; }
        if (ring_buf_) { ::free(ring_buf_); ring_buf_ = nullptr; }
    }

private:
    int fd_ = -1;
    void* ring_buf_ = nullptr;
    size_t ring_size_ = 0;
    bool direct_active_ = false;
};
