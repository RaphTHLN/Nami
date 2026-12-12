#pragma once

#include "dsp/Wavetable.h"
#include "ui/Theme.h"

namespace nami::ui
{
/** Wavetable view on a kotoba display: all frames stacked in 3D as faint grey
    traces, the current frame (WT position, live modulated value when routed) as
    the ink curve with a light fill, the knob position as a thin secondary trace. */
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

    /** The grey stack only changes with the table or the size: kept in a bitmap
        (a member, released with the component; never static). */
    juce::Image stackImage;
    juce::String stackKey;

    dsp::WavetablePtr table;
    std::vector<std::vector<float>> frames; ///< decimated frames for drawing
    float position = 0.0f, livePosition = -1.0f;
};
} // namespace nami::ui
