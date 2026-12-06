#pragma once

#include "dsp/Wavetable.h"
#include "ui/Materials.h"

namespace nami::ui
{
/** Green-phosphor CRT showing a wavetable as stacked 3D frames, the current
    frame (WT position, optionally modulated) drawn bright with bloom.

    This is the juce::Graphics renderer (used for the mock-up, snapshots and as
    the fallback); the OpenGL renderer adds barrel distortion and real bloom. */
class CrtDisplay final : public juce::Component
{
public:
    CrtDisplay();

    void setWavetable(dsp::WavetablePtr table);
    /** Base position (knob) and live modulated position (-1 = none), 0..1. */
    void setPosition(float base, float live = -1.0f);

    void paint(juce::Graphics&) override;

    static constexpr int kMaxDrawnFrames = 28;
    static constexpr int kPointsPerFrame = 160;

private:
    void rebuildFrames();
    juce::Path framePath(const std::vector<float>& samples, juce::Rectangle<float> area, float depth) const;

    dsp::WavetablePtr table;
    std::vector<std::vector<float>> frames; ///< decimated frames for drawing
    std::vector<int> frameIndex;            ///< which table frame each drawn frame is
    float position = 0.0f, livePosition = -1.0f;
};
} // namespace nami::ui
