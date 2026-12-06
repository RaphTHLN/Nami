#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <atomic>

namespace nami
{
inline constexpr int kNumEnvelopes = 4;
inline constexpr int kNumLfos = 4;
inline constexpr int kNumMacros = 4;
inline constexpr int kNumModSlots = 32;

enum class EnvField : int { Attack, Decay, Sustain, Release, AttackCurve, DecayCurve, ReleaseCurve, Count };
enum class LfoField : int { Rate, Sync, SyncDiv, Mode, Phase, Count };
enum class ModField : int { Source, Aux, Dest, Amount, Curve, Bipolar, Count };

inline constexpr int kEnvFields = static_cast<int>(EnvField::Count);
inline constexpr int kLfoFields = static_cast<int>(LfoField::Count);
inline constexpr int kModFields = static_cast<int>(ModField::Count);

/** Every automatable parameter of the synth. The order is the storage order of
    ParamValues; ids (strings) are what hosts and presets see, so the enum can be
    reordered freely but ids must never change. Repeated groups (envelopes, LFOs,
    mod slots) are reserved as ranges and addressed with the helpers below. */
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

    // --- Effects
    DistOn, DistModel, DistDrive, DistTone, DistMix,
    ChorusOn, ChorusRate, ChorusDepth, ChorusDelay, ChorusFeedback, ChorusMix,
    PhaserOn, PhaserRate, PhaserDepth, PhaserFreq, PhaserFeedback, PhaserStages, PhaserMix,
    FlangerOn, FlangerRate, FlangerDepth, FlangerFeedback, FlangerMix,
    DelayOn, DelayTime, DelaySync, DelayDiv, DelayFeedback, DelayPingPong, DelayTone, DelayMix,
    ReverbOn, ReverbSize, ReverbDecay, ReverbDamping, ReverbPreDelay, ReverbWidth, ReverbMix,
    CompOn, CompMode, CompThreshold, CompRatio, CompAttack, CompRelease, CompMakeup, CompDepth, CompMix,
    EqOn, EqLowGain, EqLowFreq, EqMidGain, EqMidFreq, EqMidQ, EqHighGain, EqHighFreq, EqMix,
    FfxOn, FfxType, FfxCutoff, FfxResonance, FfxDrive, FfxMix,

    // --- Repeated groups
    EnvBase,
    LfoBase = EnvBase + kNumEnvelopes * kEnvFields,
    MacroBase = LfoBase + kNumLfos * kLfoFields,
    ModBase = MacroBase + kNumMacros,
    GroupsEnd = ModBase + kNumModSlots * kModFields,

    Count = GroupsEnd
};

constexpr P envParam(int env, EnvField f) noexcept
{
    return static_cast<P>(static_cast<int>(P::EnvBase) + env * kEnvFields + static_cast<int>(f));
}
constexpr P lfoParam(int lfo, LfoField f) noexcept
{
    return static_cast<P>(static_cast<int>(P::LfoBase) + lfo * kLfoFields + static_cast<int>(f));
}
constexpr P macroParam(int macro) noexcept
{
    return static_cast<P>(static_cast<int>(P::MacroBase) + macro);
}
constexpr P modParam(int slot, ModField f) noexcept
{
    return static_cast<P>(static_cast<int>(P::ModBase) + slot * kModFields + static_cast<int>(f));
}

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
    juce::String id;
    juce::String name;
    ParamKind kind;
    float min, max, def;
    float centre = 0.0f;        ///< value placed at the middle of the knob (0 = linear)
    juce::String unit;
    juce::String choices;       ///< '|' separated, for ParamKind::Choice
    bool modulatable = false;   ///< may be used as a mod-matrix destination
    bool automatable = true;
};

const ParamSpec& paramSpec(P p);
inline const ParamSpec& paramSpec(int index) { return paramSpec(static_cast<P>(index)); }

/** Looks a parameter up by its string id; returns P::Count when unknown. */
P paramFromId(const juce::String& id);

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
