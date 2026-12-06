#pragma once

#include "dsp/Wavetable.h"
#include "ui/Materials.h"

namespace nami::ui
{
/** Wavetable view set into an inset well: all frames stacked in 3D as faint
    traces, the current frame (WT position, live modulated value when routed)
    as a glowing indigo -> cyan trace with a gradient fill. */
class WavetableDisplay final : public juce::Component
{
public:
    WavetableDisplay();

    void setWavetable(dsp::WavetablePtr table);
    /** Base position (knob) and live modulated position (-1 = none), 0..1. */
    void setPosition(float base, float live = -1.0f);

    void paint(juce::Graphics&) override;

    static constexpr int kMaxDrawnFrames = 28;
    static constexpr int kPointsPerFrame = 160;

private:
    void rebuildFrames();
    std::vector<float> frameAt(float position) const;
    juce::Path framePath(const std::vector<float>& samples, juce::Rectangle<float> area, float depth) const;

    dsp::WavetablePtr table;
    std::vector<std::vector<float>> frames; ///< decimated frames for drawing
    float position = 0.0f, livePosition = -1.0f;
};
} // namespace nami::ui
