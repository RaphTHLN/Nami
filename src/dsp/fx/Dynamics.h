#pragma once

#include "dsp/Filters.h"
#include "dsp/fx/FxCommon.h"

#include <juce_dsp/juce_dsp.h>

namespace nami::dsp::fx
{
/** Static soft-knee gain computer: gain change in dB (<= 0) for a level in dB. */
float compressorGainDb(float levelDb, float thresholdDb, float ratio, float kneeDb) noexcept;

/** Compressor with two modes:
    - Single: stereo-linked feed-forward peak compressor, 6 dB soft knee.
    - OTT: 3-band (88 Hz / 2.5 kHz, Linkwitz-Riley 4th order with all-pass
      phase compensation) upward + downward compression, scaled by Depth. */
class Compressor final : public Effect
{
public:
    void prepare(double sampleRate) override;
    void reset() noexcept override;
    void process(float* l, float* r, int n, const ParamValues& p, const FxContext& ctx) noexcept override;

    float getLastGainReductionDb() const noexcept { return lastGrDb; }

private:
    struct Band
    {
        float env = 0.0f;  ///< detector (linear)
        float gainDb = 0.0f;
    };
    float processSingle(float l, float r, float thresh, float ratio, float atk, float rel) noexcept;

    double sampleRate = 48000.0;
    Band single;
    std::array<Band, 3> bands;
    juce::dsp::LinkwitzRileyFilter<float> lp1, hp1, lp2, hp2, ap2;
    Ramp mixRamp;
    std::array<float, kMaxChunk> dryL {}, dryR {}, mix {};
    float lastGrDb = 0.0f;
};

/** 3-band EQ: low shelf, peak, high shelf (RBJ biquads). */
class Equalizer final : public Effect
{
public:
    void prepare(double sampleRate) override;
    void reset() noexcept override;
    void process(float* l, float* r, int n, const ParamValues& p, const FxContext& ctx) noexcept override;

private:
    std::array<Biquad, 2> low, mid, high;
    std::array<float, 6> lastSettings { -1, -1, -1, -1, -1, -1 };
    Ramp mixRamp;
    std::array<float, kMaxChunk> dryL {}, dryR {}, mix {};
    double sampleRate = 48000.0;
};

/** The voice filter (SVF / ladder) as a global insert. */
class FilterFx final : public Effect
{
public:
    void prepare(double sampleRate) override;
    void reset() noexcept override;
    void process(float* l, float* r, int n, const ParamValues& p, const FxContext& ctx) noexcept override;

private:
    VoiceFilter filter;
};
} // namespace nami::dsp::fx
