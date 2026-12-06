#pragma once

#include "dsp/DspCommon.h"
#include "dsp/Envelope.h"
#include "dsp/WavetableOscillator.h"
#include "state/ParamSpecs.h"

namespace nami::dsp
{
/** Everything a voice needs from the engine for one control sub-block. */
struct VoiceContext
{
    const ParamValues* params = nullptr; ///< smoothed plain values
    const Wavetable* tableA = nullptr;
    float pitchBendSemis = 0.0f;
    double sampleRate = 48000.0;
};

/** One polyphonic voice. Owned and scheduled by SynthEngine. */
class Voice
{
public:
    void prepare(double sampleRate) noexcept;

    void noteOn(int note, float velocity, int channel, uint64_t order, Random& rng, const VoiceContext& ctx) noexcept;
    void noteOff() noexcept;
    /** Fast fade-out (voice stealing). The voice frees itself when silent. */
    void kill() noexcept;
    void reset() noexcept;

    bool isActive() const noexcept { return ampEnv.isActive(); }
    bool isKilling() const noexcept { return killing; }
    bool isReleasing() const noexcept { return ampEnv.isReleasing(); }
    float getLevel() const noexcept { return ampEnv.getLevel(); }

    /** Adds n samples (n <= kMaxChunk, normally kControlRate) into L / R. */
    void render(const VoiceContext& ctx, float* outL, float* outR, int n) noexcept;

    // Allocation bookkeeping (read/written by the engine).
    int note = -1;
    int channel = 0;
    float velocity = 0.0f;
    uint64_t order = 0;
    bool keyDown = false;
    bool sustained = false;

private:
    Envelope::Params envParams(const ParamValues& p) const noexcept;

    double sampleRate = 48000.0;
    WavetableOscillator oscA;
    Envelope ampEnv;
    bool killing = false;

    std::array<float, kMaxChunk> bufL {}, bufR {}, env {};
};
} // namespace nami::dsp
