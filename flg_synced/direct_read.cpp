#include <fcntl.h>
#include <unistd.h>
#include <cstdlib>
#include <chrono>
#include <iostream>

int main(int argc, char** argv) {
    const char* path = argv[1];
    constexpr size_t BS = 1024 * 1024; // 1 MB aligned buffer
    void* buf = nullptr;
    if (posix_memalign(&buf, 4096, BS) != 0) return 1;

    int fd = open(path, O_RDONLY | O_DIRECT);
    if (fd < 0) { perror("open O_DIRECT"); return 1; }

    size_t total = 0;
    auto t0 = std::chrono::high_resolution_clock::now();
    ssize_t n;
    while ((n = read(fd, buf, BS)) > 0) total += n;
    auto t1 = std::chrono::high_resolution_clock::now();

    double sec = std::chrono::duration<double>(t1 - t0).count();
    double mbs = (total / 1e6) / sec;
    std::cout << "COLD_UFS3_READ=" << mbs << " MB/s (" << total / 1e6 << " MB in " << sec << " s)\n";
    close(fd);
    free(buf);
    return 0;
}
