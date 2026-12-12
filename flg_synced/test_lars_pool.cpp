#include "../../core/belt9_thermal/lars_activation_pool.hpp"
#include <chrono>
#include <iostream>

int main() {
    constexpr size_t SEQ = 512;
    constexpr size_t DIM = 2048;
    constexpr size_t RANK = 32;

    std::vector<float> full_act(SEQ * DIM, 0.25f);
    LarsActivationPool pool(SEQ, DIM, RANK);

    auto t0 = std::chrono::steady_clock::now();
    pool.compress(full_act.data());
    std::vector<float> row0;
    pool.reconstruct_row(0, row0);
    auto t1 = std::chrono::steady_clock::now();

    double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
    double full_mb = pool.full_bytes() / (1024.0 * 1024.0);
    double comp_mb = pool.compressed_bytes() / (1024.0 * 1024.0);
    double saved_pct = (1.0 - (comp_mb / full_mb)) * 100.0;

    std::cout << "[Module 4: LarsActivationPool] Full RAM: " << full_mb << " MB -> LARS Subspace: "
              << comp_mb << " MB (" << saved_pct << "% RAM saved) | Pass time: " << ms << " ms\n";
    return 0;
}
