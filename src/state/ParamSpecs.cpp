#include "state/ParamSpecs.h"

namespace nami
{
namespace
{
using K = ParamKind;

// Times in milliseconds; the centre value shapes the knob taper.
constexpr float kMaxEnvMs = 32000.0f;

// clang-format off
const ParamSpec kSpecs[] = {
    // param                id                   name                 kind      min      max      def     centre  unit   choices                                   mod    autom
    { P::MasterVolume,     "master_volume",     "Master Volume",     K::Float, -60.0f,  6.0f,    -6.0f,  -12.0f, "dB" },
    { P::Polyphony,        "polyphony",         "Polyphony",         K::Int,    1.0f,   16.0f,   8.0f },
    { P::PitchBendRange,   "pitch_bend_range",  "Pitch Bend Range",  K::Int,    0.0f,   48.0f,   2.0f,   0.0f,   "st" },
    { P::VoiceMode,        "voice_mode",        "Voice Mode",        K::Choice, 0.0f,   2.0f,    0.0f,   0.0f,   "",    "Poly|Mono|Legato" },
    { P::GlideTime,        "glide_time",        "Glide Time",        K::Float,  0.0f,   5000.0f, 0.0f,   250.0f, "ms" },
    { P::GlideMode,        "glide_mode",        "Glide Mode",        K::Choice, 0.0f,   1.0f,    0.0f,   0.0f,   "",    "Always|Legato" },

    { P::OscAOn,        "osc_a_on",          "Osc A On",          K::Bool,   0.0f,   1.0f,    1.0f },
    { P::OscATable,     "osc_a_table",       "Osc A Table",       K::Choice, 0.0f,   10.0f,   0.0f,   0.0f,   "",    "Basic Shapes|PWM|Harmonic Sweep|Formant|FM Growl|Sync Saw|Wavefold|Digital|Spectral|Organ|User", false, false },
    { P::OscALevel,     "osc_a_level",       "Osc A Level",       K::Float,  0.0f,   1.0f,    0.75f,  0.0f,   "",    "", true },
    { P::OscAPan,       "osc_a_pan",         "Osc A Pan",         K::Float, -1.0f,   1.0f,    0.0f,   0.0f,   "",    "", true },
    { P::OscAWtPos,     "osc_a_wt_pos",      "Osc A WT Position", K::Float,  0.0f,   1.0f,    0.0f,   0.0f,   "",    "", true },
    { P::OscAOctave,    "osc_a_octave",      "Osc A Octave",      K::Int,   -4.0f,   4.0f,    0.0f,   0.0f,   "oct" },
    { P::OscASemi,      "osc_a_semi",        "Osc A Semi",        K::Int,  -12.0f,  12.0f,    0.0f,   0.0f,   "st" },
    { P::OscAFine,      "osc_a_fine",        "Osc A Fine",        K::Float,-100.0f, 100.0f,   0.0f,   0.0f,   "ct",  "", true },
    { P::OscACoarse,    "osc_a_coarse",      "Osc A Coarse",      K::Float, -48.0f,  48.0f,   0.0f,   0.0f,   "st",  "", true },
    { P::OscAPhase,     "osc_a_phase",       "Osc A Phase",       K::Float,  0.0f,   1.0f,    0.0f,   0.0f,   "",    "", true },
    { P::OscAPhaseRand, "osc_a_phase_rand",  "Osc A Phase Rand",  K::Float,  0.0f,   1.0f,    1.0f },
    { P::OscAUnison,    "osc_a_unison",      "Osc A Unison",      K::Int,    1.0f,   16.0f,   1.0f },
    { P::OscADetune,    "osc_a_detune",      "Osc A Detune",      K::Float,  0.0f,   1.0f,    0.25f,  0.0f,   "",    "", true },
    { P::OscABlend,     "osc_a_blend",       "Osc A Blend",       K::Float,  0.0f,   1.0f,    0.75f,  0.0f,   "",    "", true },
    { P::OscASpread,    "osc_a_spread",      "Osc A Stereo Spread",K::Float, 0.0f,   1.0f,    0.8f,   0.0f,   "",    "", true },
    { P::OscAWarpMode,  "osc_a_warp_mode",   "Osc A Warp Mode",   K::Choice, 0.0f,   9.0f,    0.0f,   0.0f,   "",    "Off|Sync|Bend +|Bend -|PWM|Asym|Mirror|FM|RM|Quantize" },
    { P::OscAWarpAmount,"osc_a_warp_amount", "Osc A Warp Amount", K::Float,  0.0f,   1.0f,    0.0f,   0.0f,   "",    "", true },
    { P::OscAToFilter,  "osc_a_to_filter",   "Osc A To Filter",   K::Bool,   0.0f,   1.0f,    1.0f },

    { P::OscBOn,        "osc_b_on",          "Osc B On",          K::Bool,   0.0f,   1.0f,    0.0f },
    { P::OscBTable,     "osc_b_table",       "Osc B Table",       K::Choice, 0.0f,   10.0f,   0.0f,   0.0f,   "",    "Basic Shapes|PWM|Harmonic Sweep|Formant|FM Growl|Sync Saw|Wavefold|Digital|Spectral|Organ|User", false, false },
    { P::OscBLevel,     "osc_b_level",       "Osc B Level",       K::Float,  0.0f,   1.0f,    0.75f,  0.0f,   "",    "", true },
    { P::OscBPan,       "osc_b_pan",         "Osc B Pan",         K::Float, -1.0f,   1.0f,    0.0f,   0.0f,   "",    "", true },
    { P::OscBWtPos,     "osc_b_wt_pos",      "Osc B WT Position", K::Float,  0.0f,   1.0f,    0.0f,   0.0f,   "",    "", true },
    { P::OscBOctave,    "osc_b_octave",      "Osc B Octave",      K::Int,   -4.0f,   4.0f,    0.0f,   0.0f,   "oct" },
    { P::OscBSemi,      "osc_b_semi",        "Osc B Semi",        K::Int,  -12.0f,  12.0f,    0.0f,   0.0f,   "st" },
    { P::OscBFine,      "osc_b_fine",        "Osc B Fine",        K::Float,-100.0f, 100.0f,   0.0f,   0.0f,   "ct",  "", true },
    { P::OscBCoarse,    "osc_b_coarse",      "Osc B Coarse",      K::Float, -48.0f,  48.0f,   0.0f,   0.0f,   "st",  "", true },
    { P::OscBPhase,     "osc_b_phase",       "Osc B Phase",       K::Float,  0.0f,   1.0f,    0.0f,   0.0f,   "",    "", true },
    { P::OscBPhaseRand, "osc_b_phase_rand",  "Osc B Phase Rand",  K::Float,  0.0f,   1.0f,    1.0f },
    { P::OscBUnison,    "osc_b_unison",      "Osc B Unison",      K::Int,    1.0f,   16.0f,   1.0f },
    { P::OscBDetune,    "osc_b_detune",      "Osc B Detune",      K::Float,  0.0f,   1.0f,    0.25f,  0.0f,   "",    "", true },
    { P::OscBBlend,     "osc_b_blend",       "Osc B Blend",       K::Float,  0.0f,   1.0f,    0.75f,  0.0f,   "",    "", true },
    { P::OscBSpread,    "osc_b_spread",      "Osc B Stereo Spread",K::Float, 0.0f,   1.0f,    0.8f,   0.0f,   "",    "", true },
    { P::OscBWarpMode,  "osc_b_warp_mode",   "Osc B Warp Mode",   K::Choice, 0.0f,   9.0f,    0.0f,   0.0f,   "",    "Off|Sync|Bend +|Bend -|PWM|Asym|Mirror|FM|RM|Quantize" },
    { P::OscBWarpAmount,"osc_b_warp_amount", "Osc B Warp Amount", K::Float,  0.0f,   1.0f,    0.0f,   0.0f,   "",    "", true },
    { P::OscBToFilter,  "osc_b_to_filter",   "Osc B To Filter",   K::Bool,   0.0f,   1.0f,    1.0f },

    { P::SubOn,            "sub_on",            "Sub On",            K::Bool,   0.0f,   1.0f,    0.0f },
    { P::SubShape,         "sub_shape",         "Sub Shape",         K::Choice, 0.0f,   3.0f,    0.0f,   0.0f,   "",    "Sine|Triangle|Saw|Square" },
    { P::SubOctave,        "sub_octave",        "Sub Octave",        K::Choice, 0.0f,   1.0f,    0.0f,   0.0f,   "",    "-1|-2" },
    { P::SubLevel,         "sub_level",         "Sub Level",         K::Float,  0.0f,   1.0f,    0.75f,  0.0f,   "",    "", true },
    { P::SubPan,           "sub_pan",           "Sub Pan",           K::Float, -1.0f,   1.0f,    0.0f,   0.0f,   "",    "", true },
    { P::SubToFilter,      "sub_to_filter",     "Sub To Filter",     K::Bool,   0.0f,   1.0f,    0.0f },

    { P::NoiseOn,          "noise_on",          "Noise On",          K::Bool,   0.0f,   1.0f,    0.0f },
    { P::NoiseType,        "noise_type",        "Noise Type",        K::Choice, 0.0f,   4.0f,    0.0f,   0.0f,   "",    "White|Pink|Brown|Crackle|Digital" },
    { P::NoiseLevel,       "noise_level",       "Noise Level",       K::Float,  0.0f,   1.0f,    0.5f,   0.0f,   "",    "", true },
    { P::NoisePan,         "noise_pan",         "Noise Pan",         K::Float, -1.0f,   1.0f,    0.0f,   0.0f,   "",    "", true },
    { P::NoiseToFilter,    "noise_to_filter",   "Noise To Filter",   K::Bool,   0.0f,   1.0f,    1.0f },

    { P::FilterOn,         "filter_on",         "Filter On",         K::Bool,   0.0f,   1.0f,    0.0f },
    { P::FilterType,       "filter_type",       "Filter Type",       K::Choice, 0.0f,   9.0f,    1.0f,   0.0f,   "",    "LP 12|LP 24|HP 12|HP 24|BP 12|BP 24|Notch 12|Notch 24|Ladder 12|Ladder 24" },
    { P::FilterCutoff,     "filter_cutoff",     "Filter Cutoff",     K::Float,  20.0f,  20000.0f,2000.0f,1000.0f,"Hz",  "", true },
    { P::FilterResonance,  "filter_resonance",  "Filter Resonance",  K::Float,  0.0f,   1.0f,    0.1f,   0.0f,   "",    "", true },
    { P::FilterDrive,      "filter_drive",      "Filter Drive",      K::Float,  0.0f,   1.0f,    0.0f,   0.0f,   "",    "", true },
    { P::FilterMix,        "filter_mix",        "Filter Mix",        K::Float,  0.0f,   1.0f,    1.0f,   0.0f,   "",    "", true },
    { P::FilterKeyTrack,   "filter_keytrack",   "Filter Key Track",  K::Float,  0.0f,   1.0f,    0.0f,   0.0f,   "",    "", true },

    { P::Env1Attack,       "env1_attack",       "Env 1 Attack",      K::Float,  0.0f,   kMaxEnvMs, 1.0f,  500.0f, "ms" },
    { P::Env1Decay,        "env1_decay",        "Env 1 Decay",       K::Float,  0.0f,   kMaxEnvMs, 1000.0f, 500.0f, "ms" },
    { P::Env1Sustain,      "env1_sustain",      "Env 1 Sustain",     K::Float,  0.0f,   1.0f,    1.0f },
    { P::Env1Release,      "env1_release",      "Env 1 Release",     K::Float,  0.0f,   kMaxEnvMs, 15.0f, 500.0f, "ms" },
    { P::Env1AttackCurve,  "env1_attack_curve", "Env 1 Attack Curve",K::Float, -1.0f,   1.0f,    0.0f },
    { P::Env1DecayCurve,   "env1_decay_curve",  "Env 1 Decay Curve", K::Float, -1.0f,   1.0f,    -0.6f },
    { P::Env1ReleaseCurve, "env1_release_curve","Env 1 Release Curve",K::Float,-1.0f,   1.0f,    -0.6f },
};
// clang-format on

static_assert(std::size(kSpecs) == static_cast<size_t>(P::Count), "kSpecs must list every parameter");

struct Tables
{
    std::array<juce::NormalisableRange<float>, kNumParams> ranges;

    Tables()
    {
        for (size_t i = 0; i < std::size(kSpecs); ++i)
        {
            const auto& s = kSpecs[i];
            jassert(static_cast<size_t>(s.param) == i); // table order must match enum order

            juce::NormalisableRange<float> r { s.min, s.max };
            if (s.kind != ParamKind::Float)
                r.interval = 1.0f;
            else if (s.centre != 0.0f && s.centre > s.min && s.centre < s.max)
                r.setSkewForCentre(s.centre);
            ranges[i] = r;
        }
    }
};

const Tables& tables()
{
    static const Tables t;
    return t;
}

juce::String unitSuffix(const ParamSpec& s)
{
    return juce::String(s.unit).isEmpty() ? juce::String() : " " + juce::String(s.unit);
}
} // namespace

const ParamSpec& paramSpec(P p)
{
    return kSpecs[static_cast<size_t>(p)];
}

const juce::NormalisableRange<float>& paramRange(P p)
{
    return tables().ranges[static_cast<size_t>(p)];
}

juce::StringArray paramChoices(P p)
{
    return juce::StringArray::fromTokens(paramSpec(p).choices, "|", "");
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    for (int i = 0; i < kNumParams; ++i)
    {
        const auto& s = paramSpec(i);
        const ParameterID pid { s.id, kParameterVersion };

        switch (s.kind)
        {
        case ParamKind::Float:
        {
            auto attrs = AudioParameterFloatAttributes {}.withLabel(s.unit).withAutomatable(s.automatable);
            const auto suffix = unitSuffix(s);
            attrs = attrs.withStringFromValueFunction([suffix](float v, int) {
                const auto a = std::abs(v);
                const int decimals = a >= 100.0f ? 0 : (a >= 10.0f ? 1 : 2);
                return String(v, decimals) + suffix;
            });
            layout.add(std::make_unique<AudioParameterFloat>(pid, s.name, paramRange(s.param), s.def, attrs));
            break;
        }
        case ParamKind::Int:
            layout.add(std::make_unique<AudioParameterInt>(
                pid, s.name, static_cast<int>(s.min), static_cast<int>(s.max), static_cast<int>(s.def),
                AudioParameterIntAttributes {}.withLabel(s.unit).withAutomatable(s.automatable)));
            break;
        case ParamKind::Bool:
            layout.add(std::make_unique<AudioParameterBool>(
                pid, s.name, s.def >= 0.5f, AudioParameterBoolAttributes {}.withAutomatable(s.automatable)));
            break;
        case ParamKind::Choice:
            layout.add(std::make_unique<AudioParameterChoice>(
                pid, s.name, paramChoices(s.param), static_cast<int>(s.def),
                AudioParameterChoiceAttributes {}.withAutomatable(s.automatable)));
            break;
        }
    }
    return layout;
}

void ParamValues::setDefaults()
{
    for (int i = 0; i < kNumParams; ++i)
        v[static_cast<size_t>(i)] = paramSpec(i).def;
}

ParamBinding::ParamBinding(juce::AudioProcessorValueTreeState& state)
{
    for (int i = 0; i < kNumParams; ++i)
    {
        atoms[static_cast<size_t>(i)] = state.getRawParameterValue(paramSpec(i).id);
        jassert(atoms[static_cast<size_t>(i)] != nullptr);
    }
}

void ParamBinding::snapshot(ParamValues& out) const noexcept
{
    for (size_t i = 0; i < atoms.size(); ++i)
        out.v[i] = atoms[i]->load(std::memory_order_relaxed);
}
} // namespace nami
