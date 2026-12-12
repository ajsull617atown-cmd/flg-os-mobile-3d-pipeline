#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>

namespace flg {

struct AudioControlState {
    std::atomic<float> thrusterThrottle{0.0f}; // [0.0 .. 1.0]
    std::atomic<float> weldIntensity{0.0f};    // [0.0 .. 1.0] driven by S Pen pressure
    std::atomic<float> impactImpulse{0.0f};    // [0.0 .. 1.0] decayed automatically on hit
};

class ProceduralAudioSynth {
public:
    static constexpr uint32_t kSampleRate = 48000;
    static constexpr float kTwoPi = 6.28318530718f;

    // Synthesizes `numFrames` stereo int16 samples (2 * numFrames int16_t values)
    void renderStereoBlock(int16_t* outInterleaved, uint32_t numFrames, AudioControlState& ctrl) noexcept {
        const float targetThrust = std::clamp(ctrl.thrusterThrottle.load(std::memory_order_relaxed), 0.0f, 1.0f);
        const float targetWeld   = std::clamp(ctrl.weldIntensity.load(std::memory_order_relaxed), 0.0f, 1.0f);
        float impact             = std::clamp(ctrl.impactImpulse.exchange(0.0f, std::memory_order_relaxed), 0.0f, 1.0f);
        if (impact > impactEnv_) impactEnv_ = impact;

        constexpr float dt = 1.0f / static_cast<float>(kSampleRate);

        for (uint32_t i = 0; i < numFrames; ++i) {
            // Smooth control envelopes to eliminate zipper noise
            thrustEnv_ += (targetThrust - thrustEnv_) * 0.0025f;
            weldEnv_   += (targetWeld - weldEnv_) * 0.008f;

            // Fast xorshift32 white noise [-1..1]
            rng_ ^= rng_ << 13; rng_ ^= rng_ >> 17; rng_ ^= rng_ << 5;
            float white = (static_cast<int32_t>(rng_) / 2147483648.0f);

            // 1. Zero-G Thruster: 42 Hz + 63 Hz sub-harmonics + brown-filtered exhaust roar
            brownNoise_ = (brownNoise_ + 0.04f * white) * 0.96f;
            float sub1 = std::sin(phaseSub1_);
            float sub2 = std::sin(phaseSub2_);
            phaseSub1_ = std::fmod(phaseSub1_ + kTwoPi * (42.0f + 18.0f * thrustEnv_) * dt, kTwoPi);
            phaseSub2_ = std::fmod(phaseSub2_ + kTwoPi * (63.0f + 27.0f * thrustEnv_) * dt, kTwoPi);
            float thrusterSig = thrustEnv_ * (0.45f * sub1 + 0.25f * sub2 + 1.8f * brownNoise_);

            // 2. S Pen Plasma Welding Arc: 120 Hz hum + high-freq plasma crackle impulses
            float hum = std::sin(phaseWeld_) * 0.35f + std::sin(phaseWeld_ * 2.0f) * 0.15f;
            phaseWeld_ = std::fmod(phaseWeld_ + kTwoPi * 120.0f * dt, kTwoPi);
            float crackle = (std::fabs(white) > (0.94f - 0.18f * weldEnv_)) ? (white * 1.4f) : (white * 0.12f);
            float weldSig = weldEnv_ * (hum + crackle);

            // 3. Hull / Bridge Capsule Contact Chime (metallic FM decay)
            float fmMod = std::sin(phaseImpact_ * 2.41f) * 2.2f * impactEnv_;
            float impactSig = impactEnv_ * std::sin(phaseImpact_ + fmMod) * 0.65f;
            phaseImpact_ = std::fmod(phaseImpact_ + kTwoPi * 310.0f * dt, kTwoPi);
            impactEnv_ *= 0.99935f; // ~320 ms metallic ring decay

            // Stereo width pan + soft limiter
            float mixL = thrusterSig * 0.95f + weldSig * 1.05f + impactSig * 0.90f;
            float mixR = thrusterSig * 1.05f + weldSig * 0.95f + impactSig * 1.10f;

            outInterleaved[i * 2 + 0] = static_cast<int16_t>(std::tanh(mixL) * 28000.0f);
            outInterleaved[i * 2 + 1] = static_cast<int16_t>(std::tanh(mixR) * 28000.0f);
        }
    }

private:
    uint32_t rng_ = 0x9E3779B9u;
    float phaseSub1_ = 0.0f, phaseSub2_ = 0.0f, phaseWeld_ = 0.0f, phaseImpact_ = 0.0f;
    float thrustEnv_ = 0.0f, weldEnv_ = 0.0f, impactEnv_ = 0.0f, brownNoise_ = 0.0f;
};

} // namespace flg
