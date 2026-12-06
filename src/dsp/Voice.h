#pragma once

#include "dsp/DspCommon.h"
#include "dsp/Envelope.h"
#include "dsp/Filters.h"
#include "dsp/Lfo.h"
#include "dsp/ModMatrix.h"
#include "dsp/Noise.h"
#include "dsp/WavetableOscillator.h"
#include "state/ParamSpecs.h"

namespace nami::dsp
{
/** Everything a voice needs from the engine for one control sub-block. */
struct VoiceContext
{
    const ParamValues* params = nullptr; ///< smoothed plain values (unmodulated)
    const ModMatrix* matrix = nullptr;
    const Wavetable* tables[2] = { nullptr, nullptr };
    const Wavetable* subTable = nullptr;
    const LfoTable* lfoTables[kNumLfos] = {};
    float freeLfoPhase[kNumLfos] = {};
    float pitchBend = 0.0f;              ///< -1..1 (global wheel)
    float pitchBendSemis = 0.0f;
    float modWheel = 0.0f;
    const float* channelPressure = nullptr; ///< [17], index = MIDI channel
    const float* polyPressure = nullptr;    ///< [128], index = note
    const float* channelBend = nullptr;     ///< [17] per-channel bend in semitones (MPE)
    const float* channelSlide = nullptr;    ///< [17] CC74 per channel
    double bpm = 120.0;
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

/** One polyphonic voice: 2 wavetable oscillators, sub, noise, filter, 4 envelopes
    (the first drives the amplitude), 4 LFOs and its own modulated parameter set.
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

    bool isActive() const noexcept { return envs[0].isActive(); }
    bool isKilling() const noexcept { return killing; }
    bool isReleasing() const noexcept { return envs[0].isReleasing(); }
    float getLevel() const noexcept { return envs[0].getLevel(); }
    float getCurrentPitch() const noexcept { return currentPitch; }

    /** Adds n samples (n <= kMaxChunk, normally kControlRate) into L / R. */
    void render(const VoiceContext& ctx, float* outL, float* outR, int n) noexcept;

    /** Modulation state of the last rendered sub-block (for UI feedback). */
    const ModSourceValues& getSourceValues() const noexcept { return sources; }
    float getLfoPhase(int lfo) const noexcept { return lfos[static_cast<size_t>(std::clamp(lfo, 0, kNumLfos - 1))].getPhase(); }
    const std::array<float, kNumModDestinations>& getModulatedNorms() const noexcept { return modNorms; }
    const ParamValues& getModulatedParams() const noexcept { return local; }

    // Allocation bookkeeping (read/written by the engine).
    int note = -1;
    int channel = 0;
    float velocity = 0.0f;
    uint64_t order = 0;
    bool keyDown = false;
    bool sustained = false;

private:
    void updateModulation(const VoiceContext& ctx) noexcept;
    void startGlide(float fromPitch, float toPitch, float ms) noexcept;
    void updateGlide(int n) noexcept;
    float lfoHz(int i, const VoiceContext& ctx) const noexcept;

    double sampleRate = 48000.0;
    std::array<WavetableOscillator, 2> osc;
    WavetableOscillator sub;
    NoiseGenerator noise;
    VoiceFilter filter;
    std::array<Envelope, kNumEnvelopes> envs;
    std::array<LfoRuntime, kNumLfos> lfos;
    bool killing = false;
    bool filterWasOn = false;
    float randomValue = 0.0f;

    // modulation
    ParamValues local;
    ModSourceValues sources {};
    std::array<float, kNumModDestinations> modNorms {};

    // glide
    float currentPitch = 60.0f, glideFrom = 60.0f, glideTo = 60.0f, glideProgress = 1.0f, glideRate = 0.0f;
    float lastNoiseLevel = -1.0f;

    using Buf = std::array<float, kMaxChunk>;
    Buf filtL {}, filtR {}, dirL {}, dirR {}, env {}, noiseBuf {};
    std::array<Buf, 2> mono {};      ///< per-oscillator FM/RM source, current sub-block
    Buf prevMonoA {};                ///< oscillator A of the previous sub-block (circular FM)
};

Envelope::Params envelopeParams(const ParamValues& p, int env) noexcept;
} // namespace nami::dsp
