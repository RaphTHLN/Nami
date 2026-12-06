#pragma once

#include "dsp/DspCommon.h"
#include "state/ModulationIds.h"

#include <juce_core/juce_core.h>

#include <array>
#include <vector>

namespace nami::dsp
{
/** A user-drawn LFO shape: breakpoints with a curve per segment.
    Values are unipolar (0..1); x is the position in the cycle (0..1). */
struct LfoShape
{
    struct Point
    {
        float x = 0.0f, y = 0.0f;
        float curve = 0.0f; ///< shape of the segment that *starts* at this point, -1..1
    };
    std::vector<Point> points;

    static constexpr int kMaxPoints = 64;

    /** Sorts, clamps and makes sure the shape spans x = 0 .. 1. */
    void sanitise();

    juce::String toString() const;
    static LfoShape fromString(const juce::String& s);

    // Factory shapes for the editor.
    static LfoShape triangle();
    static LfoShape sine();
    static LfoShape sawUp();
    static LfoShape sawDown();
    static LfoShape square();

    bool operator==(const LfoShape& other) const;
};

/** Rendered single-cycle table, immutable once published to the audio thread. */
struct LfoTable
{
    static constexpr int kSize = 2048;
    std::array<float, kSize + 1> data {}; ///< data[kSize] == data[0] (wrap guard)

    static std::shared_ptr<const LfoTable> render(const LfoShape& shape);
    float lookup(float phase) const noexcept
    {
        const float pos = phase * static_cast<float>(kSize);
        const int i = std::clamp(static_cast<int>(pos), 0, kSize - 1);
        const float t = pos - static_cast<float>(i);
        return data[static_cast<size_t>(i)] + (data[static_cast<size_t>(i) + 1] - data[static_cast<size_t>(i)]) * t;
    }
};

/** Shared by envelopes and LFO segments: s(p) = (e^(a p) - 1) / (e^a - 1). */
float curveShape(float p, float curve) noexcept;

/** Per-voice LFO runtime (Trig and Env modes). Free mode uses a phase kept by
    the engine and shared by all voices. */
class LfoRuntime
{
public:
    void noteOn(float startPhase) noexcept
    {
        phase = startPhase - std::floor(startPhase);
        finished = false;
    }
    /** Advances by n samples at `hz`. In Env mode the LFO stops at the end of the cycle. */
    void advance(float hz, int n, double sampleRate, LfoMode mode) noexcept
    {
        if (finished)
            return;
        phase += hz * static_cast<float>(n) / static_cast<float>(sampleRate);
        if (phase >= 1.0f)
        {
            if (mode == LfoMode::Env)
            {
                phase = 1.0f;
                finished = true;
            }
            else
            {
                phase -= std::floor(phase);
            }
        }
    }
    float getPhase() const noexcept { return phase; }

private:
    float phase = 0.0f;
    bool finished = false;
};

/** LFO frequency in Hz from its parameters (rate or tempo division). */
inline float lfoFrequency(bool sync, int division, float rateHz, double bpm) noexcept
{
    if (!sync)
        return rateHz;
    const float beats = kSyncDivisionBeats[std::clamp(division, 0, kNumSyncDivisions - 1)];
    return static_cast<float>(std::max(bpm, 1.0) / 60.0) / beats;
}
} // namespace nami::dsp
