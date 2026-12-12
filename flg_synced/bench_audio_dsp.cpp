#include "flg_audio_dsp.hpp"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <vector>

void writeWav48kStereo(const std::string& path, const std::vector<int16_t>& samples) {
    std::ofstream f(path, std::ios::binary);
    uint32_t dataBytes = static_cast<uint32_t>(samples.size() * sizeof(int16_t));
    uint32_t fileSize = 36 + dataBytes;
    uint16_t pcm = 1, ch = 2, align = 4, bits = 16;
    uint32_t sr = 48000, byteRate = sr * align, fmtLen = 16;

    f.write("RIFF", 4); f.write(reinterpret_cast<char*>(&fileSize), 4);
    f.write("WAVEfmt ", 8); f.write(reinterpret_cast<char*>(&fmtLen), 4);
    f.write(reinterpret_cast<char*>(&pcm), 2); f.write(reinterpret_cast<char*>(&ch), 2);
    f.write(reinterpret_cast<char*>(&sr), 4); f.write(reinterpret_cast<char*>(&byteRate), 4);
    f.write(reinterpret_cast<char*>(&align), 2); f.write(reinterpret_cast<char*>(&bits), 2);
    f.write("data", 4); f.write(reinterpret_cast<char*>(&dataBytes), 4);
    f.write(reinterpret_cast<const char*>(samples.data()), dataBytes);
}

int main() {
    using namespace flg;
    using namespace std::chrono;

    ProceduralAudioSynth synth;
    AudioControlState ctrl;

    // Synthesize 3.0 seconds (180 frames @ 60 FPS = 800 samples/frame = 144,000 stereo frames)
    constexpr uint32_t kSamplesPerFrame = 800; // 48000 Hz / 60 FPS
    constexpr uint32_t kFrames = 180;
    std::vector<int16_t> fullAudio(kFrames * kSamplesPerFrame * 2);

    auto t0 = high_resolution_clock::now();
    for (uint32_t f = 0; f < kFrames; ++f) {
        if (f < 60) {
            ctrl.thrusterThrottle.store(0.85f, std::memory_order_relaxed); // Beat 1-2: Zero-G thruster burn
            ctrl.weldIntensity.store(0.0f, std::memory_order_relaxed);
        } else if (f < 120) {
            ctrl.thrusterThrottle.store(0.25f, std::memory_order_relaxed); // Beat 3: S Pen structural welding
            ctrl.weldIntensity.store(0.95f, std::memory_order_relaxed);
        } else {
            ctrl.thrusterThrottle.store(0.60f, std::memory_order_relaxed);
            ctrl.weldIntensity.store(0.0f, std::memory_order_relaxed);
            if (f == 120 || f == 150) ctrl.impactImpulse.store(1.0f, std::memory_order_relaxed); // Hull contact chime
        }
        synth.renderStereoBlock(&fullAudio[f * kSamplesPerFrame * 2], kSamplesPerFrame, ctrl);
    }
    auto t1 = high_resolution_clock::now();

    double totalMs = duration_cast<microseconds>(t1 - t0).count() / 1000.0;
    double perFrameUs = (totalMs * 1000.0) / kFrames;

    std::string wavPath = std::string(std::getenv("HOME")) + "/FLG-OS/core/audio_dsp/thruster_weld_test.wav";
    writeWav48kStereo(wavPath, fullAudio);

    std::printf("[Audio DSP Verify] 3.0s 48kHz Stereo Procedural Audio Synthesized on Kryo Core\n");
    std::printf("[Audio DSP Verify] CPU Cost: %.2f us / 60FPS frame (%.3f ms total for 180 frames)\n", perFrameUs, totalMs);
    std::printf("[Audio DSP Verify] Saved preview WAV: %s\n", wavPath.c_str());

    // Automatically play via PulseAudio if XFCE audio daemon is active
    std::string playCmd = "command -v paplay >/dev/null 2>&1 && paplay \"" + wavPath + "\" 2>/dev/null || true";
    std::system(playCmd.c_str());
    return 0;
}
