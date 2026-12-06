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
    // --- Global
    MasterVolume,
    Polyphony,
    PitchBendRange,

    // --- Oscillator A
    OscAOn,
    OscATable,
    OscALevel,
    OscAPan,
    OscAWtPos,
    OscAOctave,
    OscASemi,
    OscAFine,
    OscACoarse,
    OscAPhase,
    OscAPhaseRand,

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
