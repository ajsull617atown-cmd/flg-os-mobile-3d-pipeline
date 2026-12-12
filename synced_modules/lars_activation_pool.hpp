#pragma once
#include <cmath>
#include <cstdint>
#include <vector>

// MIT CSAIL LARS-inspired Low-Rank Activation Subspace Pooler
// Compresses [seq_len x hidden_dim] activation matrices into [seq_len x rank] + basis [rank x hidden_dim]
class LarsActivationPool {
public:
    LarsActivationPool(size_t seq_len, size_t hidden_dim, size_t rank = 32)
        : seq_(seq_len), dim_(hidden_dim), rank_(rank),
          projected_(seq_len * rank, 0.0f),
          basis_(rank * hidden_dim, 0.0f) {
        // Initialize deterministic orthogonal-like Rademacher projection basis (+/- 1/sqrt(rank))
        float inv_sqrt_r = 1.0f / std::sqrt(static_cast<float>(rank_));
        uint64_t seed = 0x9E3779B97F4A7C15ULL;
        for (size_t i = 0; i < basis_.size(); ++i) {
            seed ^= seed << 13;
            seed ^= seed >> 7;
            seed ^= seed << 17;
            basis_[i] = (seed & 1ULL) ? inv_sqrt_r : -inv_sqrt_r;
        }
    }

    // Project full activation matrix X [seq x dim] into low-rank buffer Z [seq x rank]
    void compress(const float* x_full) {
        for (size_t t = 0; t < seq_; ++t) {
            const float* x_row = x_full + t * dim_;
            float* z_row = projected_.data() + t * rank_;
            for (size_t r = 0; r < rank_; ++r) {
                const float* b_row = basis_.data() + r * dim_;
                float acc = 0.0f;
                for (size_t d = 0; d < dim_; ++d) {
                    acc += x_row[d] * b_row[d];
                }
                z_row[r] = acc;
            }
        }
    }

    // Reconstruct approximate activation row on demand without holding full matrix in RAM
    void reconstruct_row(size_t token_idx, std::vector<float>& out_row) const {
        out_row.assign(dim_, 0.0f);
        const float* z_row = projected_.data() + token_idx * rank_;
        for (size_t r = 0; r < rank_; ++r) {
            float z = z_row[r];
            const float* b_row = basis_.data() + r * dim_;
            for (size_t d = 0; d < dim_; ++d) {
                out_row[d] += z * b_row[d];
            }
        }
    }

    size_t full_bytes() const { return seq_ * dim_ * sizeof(float); }
    size_t compressed_bytes() const { return (projected_.size() + basis_.size()) * sizeof(float); }

private:
    size_t seq_;
    size_t dim_;
    size_t rank_;
    std::vector<float> projected_;
    std::vector<float> basis_;
};
