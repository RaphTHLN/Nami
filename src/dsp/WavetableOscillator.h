#pragma once

#include "dsp/DspCommon.h"
#include "dsp/Wavetable.h"

#include <array>

namespace nami::dsp
{
enum class WarpMode : int
{
    Off = 0,
    Sync,
    BendPlus,
    BendMinus,
    Pwm,
    Asym,
    Mirror,
    Fm,
    Rm,
    Quantize,
    Count
};

/** Band-limited wavetable oscillator with unison and warp modes.

    - Phase accumulators are 32-bit unsigned integers: wrap-around is free and
      there is no long-term drift (frequency resolution sr / 2^32).
    - The mip level is chosen per unison voice from its *effective* increment
      (warps that compress the waveform raise the local frequency), so detuned
      and warped voices stay band-limited.
    - Reads are 4-point Hermite inside a frame, linear between frames.
    - Frame position and output gain are ramped per sample across a control
      sub-block, so modulation never zippers.
    - The inner loop is instantiated once per warp mode (no branch per sample). */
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
        float detuneSemis = 0.0f;   ///< half the spread between the outermost unison voices
        float blend = 0.75f;        ///< 0 = centre voice(s) only .. 1 = all voices equal
        float stereoSpread = 1.0f;  ///< 0..1
        WarpMode warp = WarpMode::Off;
        float warpAmount = 0.0f;    ///< 0..1
        const float* modSource = nullptr; ///< FM / RM source (other oscillator), n samples
    };

    void prepare(double sampleRate) noexcept;
    void setTable(const Wavetable* t) noexcept { table = t; }
    const Wavetable* getTable() const noexcept { return table; }

    /** Note-on: (re)initialises unison phases. phase in [0,1), randomAmount in [0,1]. */
    void resetPhases(float phase, float randomAmount, Random& rng) noexcept;

    /** Adds the stereo output (post level & pan) to outL / outR. If `mono` is not
        null it receives the pre-level, unison-normalised signal (FM/RM source). */
    void render(const Settings& s, float* outL, float* outR, float* mono, int numSamples) noexcept;

    /** Highest partial frequency allowed, as a fraction of the sample rate. Above
        Nyquist is allowed as long as the fold-back lands above ~20 kHz. */
    float getMaxPartialRatio() const noexcept { return maxPartialRatio; }

    /** How much a warp raises the local frequency (used for mip selection). */
    static float warpBandwidthFactor(WarpMode mode, float amount) noexcept;

    struct WarpCoeffs
    {
        float a = 0.0f, b = 0.0f, c = 0.0f;
    };
    static WarpCoeffs warpCoeffs(WarpMode mode, float amount) noexcept;

private:
    struct UnisonLayout
    {
        std::array<float, kMaxUnison> detune {}; // in semitones
        std::array<float, kMaxUnison> gainL {}, gainR {}, norm {};
    };
    void computeLayout(const Settings& s, UnisonLayout& out) const noexcept;

    struct Ramps
    {
        std::array<int, kMaxChunk> frameIndex;
        std::array<float, kMaxChunk> frameFrac, gain;
    };

    template <WarpMode M>
    void renderVoice(const Settings& s, const Ramps& r, int mip, uint32_t& phase, uint32_t step, float gl, float gr,
                     float norm, float* outL, float* outR, float* mono, int n) const noexcept;

    const Wavetable* table = nullptr;
    double sampleRate = 48000.0;
    float maxPartialRatio = 0.5f;
    std::array<uint32_t, kMaxUnison> phases {};
    float lastFramePos = -1.0f;
    float lastLevel = -1.0f;
};
} // namespace nami::dsp
