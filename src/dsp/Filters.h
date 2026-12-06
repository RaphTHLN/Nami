#pragma once

#include "dsp/DspCommon.h"

#include <array>

namespace nami::dsp
{
enum class FilterType : int
{
    Lp12 = 0,
    Lp24,
    Hp12,
    Hp24,
    Bp12,
    Bp24,
    Notch12,
    Notch24,
    Ladder12,
    Ladder24,
    Count
};

/** Fast tanh approximation (Padé 7/6, clamped), |error| < 1e-4 on [-3, 3]. */
inline float fastTanh(float x) noexcept
{
    x = std::clamp(x, -4.97f, 4.97f);
    const float x2 = x * x;
    return x * (135135.0f + x2 * (17325.0f + x2 * (378.0f + x2))) / (135135.0f + x2 * (62370.0f + x2 * (3150.0f + 28.0f * x2)));
}

/** Zero-delay-feedback state-variable filter (Andrew Simper / Cytomic, "SvfLinearTrapOptimised2").
    Unconditionally stable for any cutoff below Nyquist and any resonance, and
    safe under audio-rate coefficient changes. One instance = one channel, two
    cascaded 2-pole stages (the second is used for 24 dB/oct). */
class SvfFilter
{
public:
    void reset() noexcept { s = {}; }

    /** cutoff in Hz, resonance 0..1. */
    void setCoefficients(float cutoffHz, float resonance, double sampleRate) noexcept;

    float process(float x, FilterType type) noexcept;

private:
    struct Stage
    {
        float ic1 = 0.0f, ic2 = 0.0f;
    };
    struct Coeffs
    {
        float k = 2.0f, a1 = 0.0f, a2 = 0.0f, a3 = 0.0f;
    };
    struct Out
    {
        float low, band, high;
    };
    static inline Out tick(Stage& st, const Coeffs& c, float v0) noexcept
    {
        const float v3 = v0 - st.ic2;
        const float v1 = c.a1 * st.ic1 + c.a2 * v3;
        const float v2 = st.ic2 + c.a2 * st.ic1 + c.a3 * v3;
        st.ic1 = 2.0f * v1 - st.ic1;
        st.ic2 = 2.0f * v2 - st.ic2;
        return { v2, v1, v0 - c.k * v1 - v2 };
    }

    std::array<Stage, 2> s {};
    Coeffs c1, c2; ///< c2: second stage of the 24 dB modes, never more resonant than Q = 1
};

/** 4-pole transistor-ladder low-pass (Moog style), zero-delay feedback solved
    linearly with a tanh saturator on the feedback-summed input (Zavalishin, "The
    Art of VA Filter Design", ch. 5). Self-oscillates near resonance = 1 and stays
    bounded thanks to the saturator. Bass loss at high resonance is compensated. */
class LadderFilter
{
public:
    void reset() noexcept { s = {}; }
    void setCoefficients(float cutoffHz, float resonance, double sampleRate) noexcept;
    float process(float x, bool twoPole) noexcept;

private:
    std::array<float, 4> s {};
    float G = 0.0f, k = 0.0f, comp = 1.0f;
};

/** Stereo voice filter with drive, dry/wet mix and both topologies. */
class VoiceFilter
{
public:
    struct Settings
    {
        FilterType type = FilterType::Lp24;
        float cutoffHz = 2000.0f;
        float resonance = 0.1f;
        float drive = 0.0f;  ///< 0..1 -> 0..+24 dB into a soft clipper
        float mix = 1.0f;
    };

    void prepare(double sampleRate) noexcept;
    void reset() noexcept;
    /** In-place on L / R. Coefficients are recomputed once per call (control rate). */
    void process(const Settings& s, float* l, float* r, int n) noexcept;

private:
    double sampleRate = 48000.0;
    std::array<SvfFilter, 2> svf;
    std::array<LadderFilter, 2> ladder;
};
} // namespace nami::dsp
