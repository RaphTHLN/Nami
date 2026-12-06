#pragma once

#include "dsp/fx/FxCommon.h"

namespace nami::dsp::fx
{
/** Stereo chorus: two modulated taps per channel (sine LFOs in quadrature),
    feedback from the tap sum. */
class Chorus final : public Effect
{
public:
    void prepare(double sampleRate) override;
    void reset() noexcept override;
    void process(float* l, float* r, int n, const ParamValues& p, const FxContext& ctx) noexcept override;

private:
    std::array<DelayLine, 2> lines;
    std::array<float, 2> fb {};
    float phase = 0.0f;
    Ramp mixRamp;
    std::array<float, kMaxChunk> dryL {}, dryR {}, mix {};
    double sampleRate = 48000.0;
};

/** Stereo flanger: one short modulated tap per channel (triangle LFO, 90 deg
    apart), bipolar feedback. */
class Flanger final : public Effect
{
public:
    void prepare(double sampleRate) override;
    void reset() noexcept override;
    void process(float* l, float* r, int n, const ParamValues& p, const FxContext& ctx) noexcept override;

private:
    std::array<DelayLine, 2> lines;
    std::array<float, 2> fb {};
    float phase = 0.0f;
    Ramp mixRamp;
    std::array<float, kMaxChunk> dryL {}, dryR {}, mix {};
    double sampleRate = 48000.0;
};

/** Stereo phaser: 4-12 first-order all-pass stages swept exponentially around
    a centre frequency, with feedback. Mix 1 = classic 50/50 notch phaser. */
class Phaser final : public Effect
{
public:
    static constexpr int kMaxStages = 12;
    void prepare(double sampleRate) override;
    void reset() noexcept override;
    void process(float* l, float* r, int n, const ParamValues& p, const FxContext& ctx) noexcept override;

private:
    struct Channel
    {
        std::array<float, kMaxStages> x1 {}, y1 {};
        float fb = 0.0f;
    };
    std::array<Channel, 2> ch;
    float phase = 0.0f;
    Ramp mixRamp;
    std::array<float, kMaxChunk> mix {};
    double sampleRate = 48000.0;
};
} // namespace nami::dsp::fx
