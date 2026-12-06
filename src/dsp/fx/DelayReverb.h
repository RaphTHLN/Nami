#pragma once

#include "dsp/fx/FxCommon.h"

namespace nami::dsp::fx
{
/** Stereo / ping-pong delay with tempo sync. The feedback path has a low-pass
    (tone), a fixed 60 Hz high-pass and a soft saturator so that feedback = 100%
    rings forever without blowing up. Time changes glide (tape-like). */
class Delay final : public Effect
{
public:
    static constexpr double kMaxSeconds = 4.0;
    void prepare(double sampleRate) override;
    void reset() noexcept override;
    void process(float* l, float* r, int n, const ParamValues& p, const FxContext& ctx) noexcept override;

    static float delayMs(const ParamValues& p, double bpm) noexcept;

private:
    std::array<DelayLine, 2> lines;
    std::array<OnePole, 2> lp, hp;
    float currentDelay = -1.0f;
    float glideCoef = 0.001f;
    Ramp mixRamp;
    std::array<float, kMaxChunk> dryL {}, dryR {}, mix {};
    double sampleRate = 48000.0;
};

/** 8-line feedback delay network reverb.
    60 Hz low cut -> pre-delay -> 4 series all-pass diffusers -> 8 delay lines mixed by a
    normalised Hadamard matrix, each with a decay gain (from the RT60), a damping
    low-pass and a slowly modulated length (to avoid metallic ringing). */
class Reverb final : public Effect
{
public:
    static constexpr int kLines = 8;
    void prepare(double sampleRate) override;
    void reset() noexcept override;
    void process(float* l, float* r, int n, const ParamValues& p, const FxContext& ctx) noexcept override;

private:
    struct Allpass
    {
        DelayLine line;
        int length = 1;
        float process(float x, float g) noexcept
        {
            const float delayed = line.readInt(length - 1);
            const float y = -g * x + delayed;
            line.push(x + g * delayed);
            return y;
        }
    };

    std::array<DelayLine, kLines> lines;
    std::array<OnePole, kLines> damping;
    std::array<float, kLines> lfoPhase {}, lfoInc {};
    std::array<float, kLines> state {};
    std::array<Allpass, 4> diffusers;
    DelayLine preDelay;
    OnePole inputLowCut;              ///< 60 Hz: keeps rumble / DC out of the high-gain FDN
    std::array<DcBlocker, 2> outDc;
    float currentSize = -1.0f;
    Ramp mixRamp;
    std::array<float, kMaxChunk> dryL {}, dryR {}, mix {};
    double sampleRate = 48000.0;
};
} // namespace nami::dsp::fx
