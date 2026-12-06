#pragma once

#include "dsp/DspCommon.h"
#include "dsp/Envelope.h"
#include "dsp/Filters.h"
#include "dsp/Noise.h"
#include "dsp/WavetableOscillator.h"
#include "state/ParamSpecs.h"

namespace nami::dsp
{
/** Everything a voice needs from the engine for one control sub-block. */
struct VoiceContext
{
    const ParamValues* params = nullptr; ///< smoothed plain values
    const Wavetable* tables[2] = { nullptr, nullptr };
    const Wavetable* subTable = nullptr;
    float pitchBendSemis = 0.0f;
    double sampleRate = 48000.0;
};

/** How a note starts on a voice. */
struct NoteStart
{
    int note = 60;
    float velocity = 1.0f;
    int channel = 1;
    uint64_t order = 0;
    float glideFromPitch = -1.0f; ///< < 0 = no glide
    float glideMs = 0.0f;
};

/** One polyphonic voice: 2 wavetable oscillators, sub, noise, filter, amp envelope.
    Owned and scheduled by SynthEngine. */
class Voice
{
public:
    void prepare(double sampleRate) noexcept;

    void noteOn(const NoteStart& start, Random& rng, const VoiceContext& ctx) noexcept;
    /** Mono/legato: moves the sounding voice to a new note. */
    void changeNote(const NoteStart& start, bool retriggerEnvelope) noexcept;
    void noteOff() noexcept;
    /** Fast fade-out (voice stealing). The voice frees itself when silent. */
    void kill() noexcept;
    void reset() noexcept;

    bool isActive() const noexcept { return ampEnv.isActive(); }
    bool isKilling() const noexcept { return killing; }
    bool isReleasing() const noexcept { return ampEnv.isReleasing(); }
    float getLevel() const noexcept { return ampEnv.getLevel(); }
    float getCurrentPitch() const noexcept { return currentPitch; }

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
    void startGlide(float fromPitch, float toPitch, float ms) noexcept;
    void updateGlide(int n) noexcept;

    double sampleRate = 48000.0;
    std::array<WavetableOscillator, 2> osc;
    WavetableOscillator sub;
    NoiseGenerator noise;
    VoiceFilter filter;
    Envelope ampEnv;
    bool killing = false;
    bool filterWasOn = false;

    // glide
    float currentPitch = 60.0f, glideFrom = 60.0f, glideTo = 60.0f, glideProgress = 1.0f, glideRate = 0.0f;
    float lastNoiseLevel = -1.0f;

    using Buf = std::array<float, kMaxChunk>;
    Buf filtL {}, filtR {}, dirL {}, dirR {}, env {}, noiseBuf {};
    std::array<Buf, 2> mono {};      ///< per-oscillator FM/RM source, current sub-block
    Buf prevMonoA {};                ///< oscillator A of the previous sub-block (circular FM)
};
} // namespace nami::dsp
