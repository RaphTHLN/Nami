#pragma once

#include "dsp/fx/FxCommon.h"

#include <juce_dsp/juce_dsp.h>

namespace nami::dsp::fx
{
enum class DistModel : int
{
    Tube = 0,
    SoftClip,
    HardClip,
    Diode,
    Fold,
    Crush,
    Downsample,
    Count
};

/** Waveshaping distortion. Static shapers run 4x oversampled (polyphase IIR
    half-band filters) so their harmonics do not fold back; Crush and Downsample
    are deliberately aliasing "lo-fi" models and run at the base rate. */
class Distortion final : public Effect
{
public:
    void prepare(double sampleRate) override;
    void reset() noexcept override;
    void process(float* l, float* r, int n, const ParamValues& p, const FxContext& ctx) noexcept override;

    /** The static transfer curve of a model (exposed for tests and the UI). */
    static float shape(DistModel model, float x) noexcept;

private:
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampling;
    std::array<OnePole, 2> tone;
    std::array<DcBlocker, 2> dc;
    Ramp mixRamp;
    std::array<float, kMaxChunk> dryL {}, dryR {}, mix {};
    std::array<float, 2> held {};
    float holdCounter = 0.0f;
    double sampleRate = 48000.0;
};
} // namespace nami::dsp::fx
