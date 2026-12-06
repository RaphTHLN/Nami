#pragma once

#include "dsp/DspCommon.h"

namespace nami::dsp
{
enum class NoiseType : int
{
    White = 0,
    Pink,
    Brown,
    Crackle,
    Digital,
    Count
};

/** Per-voice noise source. "Crackle" (vinyl) and "Digital" (sample & hold,
    bit-reduced) are generated procedurally rather than played from samples, so
    nothing has to be loaded from disk and every voice is decorrelated. */
class NoiseGenerator
{
public:
    void prepare(double sampleRate) noexcept;
    void reset(uint32_t seed) noexcept;
    /** Writes n samples (roughly unit RMS-normalised across types). */
    void render(NoiseType type, float* out, int n) noexcept;

private:
    Random rng;
    double sampleRate = 48000.0;
    float b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0; // pink
    float brown = 0.0f;
    float dcX1 = 0.0f, dcY1 = 0.0f, dcR = 0.997f; // 20 Hz DC blocker on pink (its sub-audio content is huge)
    float crackleEnv = 0.0f, crackleSign = 1.0f, crackleDecay = 0.9f, hissLp = 0.0f;
    float held = 0.0f;
    int holdCounter = 0;
};
} // namespace nami::dsp
