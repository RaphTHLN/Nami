#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <atomic>

namespace nami
{
/** Every automatable parameter of the synth. The order is the storage order of
    ParamValues; ids (strings) are what hosts and presets see, so the enum can be
    reordered freely but ids must never change. */
enum class P : int
{
    // --- Global / voicing
    MasterVolume,
    Polyphony,
    PitchBendRange,
    VoiceMode,
    GlideTime,
    GlideMode,

    // --- Oscillator A
    OscAOn, OscATable, OscALevel, OscAPan, OscAWtPos, OscAOctave, OscASemi, OscAFine, OscACoarse,
    OscAPhase, OscAPhaseRand, OscAUnison, OscADetune, OscABlend, OscASpread, OscAWarpMode, OscAWarpAmount,
    OscAToFilter,

    // --- Oscillator B
    OscBOn, OscBTable, OscBLevel, OscBPan, OscBWtPos, OscBOctave, OscBSemi, OscBFine, OscBCoarse,
    OscBPhase, OscBPhaseRand, OscBUnison, OscBDetune, OscBBlend, OscBSpread, OscBWarpMode, OscBWarpAmount,
    OscBToFilter,

    // --- Sub / Noise
    SubOn, SubShape, SubOctave, SubLevel, SubPan, SubToFilter,
    NoiseOn, NoiseType, NoiseLevel, NoisePan, NoiseToFilter,

    // --- Filter
    FilterOn, FilterType, FilterCutoff, FilterResonance, FilterDrive, FilterMix, FilterKeyTrack,

    // --- Envelope 1 (amplitude)
    Env1Attack,
    Env1Decay,
    Env1Sustain,
    Env1Release,
    Env1AttackCurve,
    Env1DecayCurve,
    Env1ReleaseCurve,

    Count
};

/** The parameters of one wavetable oscillator, so A and B share code. */
struct OscParamIds
{
    P on, table, level, pan, wtPos, octave, semi, fine, coarse, phase, phaseRand, unison, detune, blend, spread,
        warpMode, warpAmount, toFilter;
};

inline constexpr OscParamIds kOscParams[2] = {
    { P::OscAOn, P::OscATable, P::OscALevel, P::OscAPan, P::OscAWtPos, P::OscAOctave, P::OscASemi, P::OscAFine,
      P::OscACoarse, P::OscAPhase, P::OscAPhaseRand, P::OscAUnison, P::OscADetune, P::OscABlend, P::OscASpread,
      P::OscAWarpMode, P::OscAWarpAmount, P::OscAToFilter },
    { P::OscBOn, P::OscBTable, P::OscBLevel, P::OscBPan, P::OscBWtPos, P::OscBOctave, P::OscBSemi, P::OscBFine,
      P::OscBCoarse, P::OscBPhase, P::OscBPhaseRand, P::OscBUnison, P::OscBDetune, P::OscBBlend, P::OscBSpread,
      P::OscBWarpMode, P::OscBWarpAmount, P::OscBToFilter },
};

inline constexpr int kNumParams = static_cast<int>(P::Count);

enum class ParamKind
{
    Float,
    Int,
    Bool,
    Choice
};

struct ParamSpec
{
    P param;
    const char* id;
    const char* name;
    ParamKind kind;
    float min, max, def;
    float centre = 0.0f;        ///< value placed at the middle of the knob (0 = linear)
    const char* unit = "";
    const char* choices = "";   ///< '|' separated, for ParamKind::Choice
    bool modulatable = false;   ///< may be used as a mod-matrix destination
    bool automatable = true;
};

const ParamSpec& paramSpec(P p);
inline const ParamSpec& paramSpec(int index) { return paramSpec(static_cast<P>(index)); }

/** Normalised <-> plain conversion (same mapping as the host sees). */
const juce::NormalisableRange<float>& paramRange(P p);

juce::StringArray paramChoices(P p);

/** Builds the APVTS layout from the spec table. */
juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

inline constexpr int kParameterVersion = 1;

/** Plain values of all parameters, copied once per block on the audio thread. */
struct ParamValues
{
    std::array<float, kNumParams> v {};
    float operator[](P p) const noexcept { return v[static_cast<size_t>(p)]; }
    float& operator[](P p) noexcept { return v[static_cast<size_t>(p)]; }
    int asInt(P p) const noexcept { return static_cast<int>(std::lround(v[static_cast<size_t>(p)])); }
    bool asBool(P p) const noexcept { return v[static_cast<size_t>(p)] >= 0.5f; }

    /** Fills every value with its default (handy for tests / offline use). */
    void setDefaults();
};

/** Caches the APVTS atomics (looked up once) and snapshots them lock-free. */
class ParamBinding
{
public:
    explicit ParamBinding(juce::AudioProcessorValueTreeState& state);
    void snapshot(ParamValues& out) const noexcept;
    std::atomic<float>* raw(P p) const noexcept { return atoms[static_cast<size_t>(p)]; }

private:
    std::array<std::atomic<float>*, kNumParams> atoms {};
};
} // namespace nami
