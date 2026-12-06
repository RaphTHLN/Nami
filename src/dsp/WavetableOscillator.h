#pragma once

#include "dsp/DspCommon.h"
#include "dsp/Wavetable.h"

#include <array>

namespace nami::dsp
{
/** Band-limited wavetable oscillator with unison.

    - Phase accumulators are 32-bit unsigned integers: wrap-around is free and
      there is no long-term drift (frequency resolution sr / 2^32).
    - Mip level is chosen per unison voice from its increment, so detuned voices
      never alias.
    - Reads are 4-point Hermite inside a frame, linear between frames.
    - Frame position and output gain are ramped per sample across a control
      sub-block, so modulation never zippers. */
class WavetableOscillator
{
public:
    /** Values for one control sub-block (all already modulated). */
    struct Settings
    {
        float increment = 0.0f;     ///< centre frequency in cycles / sample
        float framePos = 0.0f;      ///< 0..1 across the table
        float level = 1.0f;         ///< linear gain
        float pan = 0.0f;           ///< -1..1
        int unison = 1;             ///< 1..kMaxUnison
        float detuneSemis = 0.0f;   ///< spread between outermost unison voices / 2
        float blend = 0.5f;         ///< 0 = centre voice only .. 1 = all voices equal
        float stereoSpread = 1.0f;  ///< 0..1
    };

    void prepare(double sampleRate) noexcept;
    void setTable(const Wavetable* t) noexcept { table = t; }
    const Wavetable* getTable() const noexcept { return table; }

    /** Note-on: (re)initialises unison phases. phase in [0,1), randomAmount in [0,1]. */
    void resetPhases(float phase, float randomAmount, Random& rng) noexcept;

    /** Adds the oscillator's stereo output to outL / outR. `mono`, if not null,
        receives the summed (pre-pan, post-gain) signal, e.g. as an FM source. */
    void render(const Settings& s, float* outL, float* outR, float* mono, int numSamples) noexcept;

    /** Highest partial frequency allowed, as a fraction of the sample rate. Above
        Nyquist is allowed as long as the fold-back lands above ~20 kHz. */
    float getMaxPartialRatio() const noexcept { return maxPartialRatio; }

private:
    struct UnisonLayout
    {
        std::array<float, kMaxUnison> detune {}; // in semitones
        std::array<float, kMaxUnison> gainL {}, gainR {};
    };
    void computeLayout(const Settings& s, UnisonLayout& out) const noexcept;

    const Wavetable* table = nullptr;
    double sampleRate = 48000.0;
    float maxPartialRatio = 0.5f;
    std::array<uint32_t, kMaxUnison> phases {};
    float lastFramePos = -1.0f;
    float lastLevel = 0.0f;
};
} // namespace nami::dsp
