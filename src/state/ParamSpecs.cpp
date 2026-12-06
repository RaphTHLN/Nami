#include "state/ParamSpecs.h"
#include "state/ModulationIds.h"

#include <unordered_map>

namespace nami
{
namespace
{
using K = ParamKind;

constexpr float kMaxEnvMs = 32000.0f;
const char* const kTableChoices = "Basic Shapes|PWM|Harmonic Sweep|Formant|FM Growl|Sync Saw|Wavefold|Digital|Spectral|Organ|User";
const char* const kWarpChoices = "Off|Sync|Bend +|Bend -|PWM|Asym|Mirror|FM|RM|Quantize";

struct Builder
{
    std::vector<ParamSpec> specs;

    ParamSpec& add(P p, juce::String id, juce::String name, K kind, float mn, float mx, float def, float centre = 0.0f,
                   juce::String unit = {}, juce::String choices = {})
    {
        jassert(static_cast<int>(p) == static_cast<int>(specs.size())); // table order must match enum order
        ParamSpec s;
        s.param = p;
        s.id = std::move(id);
        s.name = std::move(name);
        s.kind = kind;
        s.min = mn;
        s.max = mx;
        s.def = def;
        s.centre = centre;
        s.unit = std::move(unit);
        s.choices = std::move(choices);
        specs.push_back(std::move(s));
        return specs.back();
    }

    void addOsc(const OscParamIds& o, const juce::String& L, bool on)
    {
        const auto l = L.toLowerCase();
        const juce::String pid = "osc_" + l + "_", pn = "Osc " + L + " ";
        add(o.on, pid + "on", pn + "On", K::Bool, 0, 1, on ? 1.0f : 0.0f);
        add(o.table, pid + "table", pn + "Table", K::Choice, 0, 10, 0, 0, {}, kTableChoices).automatable = false;
        add(o.level, pid + "level", pn + "Level", K::Float, 0, 1, 0.75f);
        add(o.pan, pid + "pan", pn + "Pan", K::Float, -1, 1, 0);
        add(o.wtPos, pid + "wt_pos", pn + "WT Position", K::Float, 0, 1, 0);
        add(o.octave, pid + "octave", pn + "Octave", K::Int, -4, 4, 0, 0, "oct");
        add(o.semi, pid + "semi", pn + "Semi", K::Int, -12, 12, 0, 0, "st");
        add(o.fine, pid + "fine", pn + "Fine", K::Float, -100, 100, 0, 0, "ct");
        add(o.coarse, pid + "coarse", pn + "Coarse", K::Float, -48, 48, 0, 0, "st");
        add(o.phase, pid + "phase", pn + "Phase", K::Float, 0, 1, 0);
        add(o.phaseRand, pid + "phase_rand", pn + "Phase Rand", K::Float, 0, 1, 1);
        add(o.unison, pid + "unison", pn + "Unison", K::Int, 1, 16, 1);
        add(o.detune, pid + "detune", pn + "Detune", K::Float, 0, 1, 0.25f);
        add(o.blend, pid + "blend", pn + "Blend", K::Float, 0, 1, 0.75f);
        add(o.spread, pid + "spread", pn + "Stereo Spread", K::Float, 0, 1, 0.8f);
        add(o.warpMode, pid + "warp_mode", pn + "Warp Mode", K::Choice, 0, 9, 0, 0, {}, kWarpChoices);
        add(o.warpAmount, pid + "warp_amount", pn + "Warp Amount", K::Float, 0, 1, 0);
        add(o.toFilter, pid + "to_filter", pn + "To Filter", K::Bool, 0, 1, 1);
    }

    juce::String destinationChoices() const
    {
        juce::StringArray names { "None" };
        for (int d = 1; d < kNumModDestinations; ++d)
            names.add(specs[static_cast<size_t>(kModDestinations[d])].name);
        return names.joinIntoString("|");
    }

    Builder()
    {
        specs.reserve(static_cast<size_t>(kNumParams));

        add(P::MasterVolume, "master_volume", "Master Volume", K::Float, -60, 6, -6, -12, "dB");
        add(P::Polyphony, "polyphony", "Polyphony", K::Int, 1, 16, 8);
        add(P::PitchBendRange, "pitch_bend_range", "Pitch Bend Range", K::Int, 0, 48, 2, 0, "st");
        add(P::VoiceMode, "voice_mode", "Voice Mode", K::Choice, 0, 2, 0, 0, {}, "Poly|Mono|Legato");
        add(P::GlideTime, "glide_time", "Glide Time", K::Float, 0, 5000, 0, 250, "ms");
        add(P::GlideMode, "glide_mode", "Glide Mode", K::Choice, 0, 1, 0, 0, {}, "Always|Legato");

        addOsc(kOscParams[0], "A", true);
        addOsc(kOscParams[1], "B", false);

        add(P::SubOn, "sub_on", "Sub On", K::Bool, 0, 1, 0);
        add(P::SubShape, "sub_shape", "Sub Shape", K::Choice, 0, 3, 0, 0, {}, "Sine|Triangle|Saw|Square");
        add(P::SubOctave, "sub_octave", "Sub Octave", K::Choice, 0, 1, 0, 0, {}, "-1|-2");
        add(P::SubLevel, "sub_level", "Sub Level", K::Float, 0, 1, 0.75f);
        add(P::SubPan, "sub_pan", "Sub Pan", K::Float, -1, 1, 0);
        add(P::SubToFilter, "sub_to_filter", "Sub To Filter", K::Bool, 0, 1, 0);

        add(P::NoiseOn, "noise_on", "Noise On", K::Bool, 0, 1, 0);
        add(P::NoiseType, "noise_type", "Noise Type", K::Choice, 0, 4, 0, 0, {}, "White|Pink|Brown|Crackle|Digital");
        add(P::NoiseLevel, "noise_level", "Noise Level", K::Float, 0, 1, 0.5f);
        add(P::NoisePan, "noise_pan", "Noise Pan", K::Float, -1, 1, 0);
        add(P::NoiseToFilter, "noise_to_filter", "Noise To Filter", K::Bool, 0, 1, 1);

        add(P::FilterOn, "filter_on", "Filter On", K::Bool, 0, 1, 0);
        add(P::FilterType, "filter_type", "Filter Type", K::Choice, 0, 9, 1, 0, {},
            "LP 12|LP 24|HP 12|HP 24|BP 12|BP 24|Notch 12|Notch 24|Ladder 12|Ladder 24");
        add(P::FilterCutoff, "filter_cutoff", "Filter Cutoff", K::Float, 20, 20000, 2000, 1000, "Hz");
        add(P::FilterResonance, "filter_resonance", "Filter Resonance", K::Float, 0, 1, 0.1f);
        add(P::FilterDrive, "filter_drive", "Filter Drive", K::Float, 0, 1, 0);
        add(P::FilterMix, "filter_mix", "Filter Mix", K::Float, 0, 1, 1);
        add(P::FilterKeyTrack, "filter_keytrack", "Filter Key Track", K::Float, 0, 1, 0);

        // ---- Effects (all off by default)
        add(P::DistOn, "dist_on", "Distortion On", K::Bool, 0, 1, 0);
        add(P::DistModel, "dist_model", "Distortion Model", K::Choice, 0, 6, 0, 0, {}, "Tube|Soft Clip|Hard Clip|Diode|Fold|Crush|Downsample");
        add(P::DistDrive, "dist_drive", "Distortion Drive", K::Float, 0, 1, 0.3f);
        add(P::DistTone, "dist_tone", "Distortion Tone", K::Float, 200, 20000, 20000, 3000, "Hz");
        add(P::DistMix, "dist_mix", "Distortion Mix", K::Float, 0, 1, 1);

        add(P::ChorusOn, "chorus_on", "Chorus On", K::Bool, 0, 1, 0);
        add(P::ChorusRate, "chorus_rate", "Chorus Rate", K::Float, 0.05f, 5, 0.6f, 0.8f, "Hz");
        add(P::ChorusDepth, "chorus_depth", "Chorus Depth", K::Float, 0, 1, 0.5f);
        add(P::ChorusDelay, "chorus_delay", "Chorus Delay", K::Float, 2, 30, 8, 0, "ms");
        add(P::ChorusFeedback, "chorus_feedback", "Chorus Feedback", K::Float, 0, 0.9f, 0.1f);
        add(P::ChorusMix, "chorus_mix", "Chorus Mix", K::Float, 0, 1, 0.5f);

        add(P::PhaserOn, "phaser_on", "Phaser On", K::Bool, 0, 1, 0);
        add(P::PhaserRate, "phaser_rate", "Phaser Rate", K::Float, 0.02f, 10, 0.4f, 1.0f, "Hz");
        add(P::PhaserDepth, "phaser_depth", "Phaser Depth", K::Float, 0, 1, 0.6f);
        add(P::PhaserFreq, "phaser_freq", "Phaser Frequency", K::Float, 100, 8000, 800, 800, "Hz");
        add(P::PhaserFeedback, "phaser_feedback", "Phaser Feedback", K::Float, -0.95f, 0.95f, 0.4f);
        add(P::PhaserStages, "phaser_stages", "Phaser Stages", K::Choice, 0, 3, 1, 0, {}, "4|6|8|12");
        add(P::PhaserMix, "phaser_mix", "Phaser Mix", K::Float, 0, 1, 1);

        add(P::FlangerOn, "flanger_on", "Flanger On", K::Bool, 0, 1, 0);
        add(P::FlangerRate, "flanger_rate", "Flanger Rate", K::Float, 0.02f, 10, 0.2f, 1.0f, "Hz");
        add(P::FlangerDepth, "flanger_depth", "Flanger Depth", K::Float, 0, 1, 0.7f);
        add(P::FlangerFeedback, "flanger_feedback", "Flanger Feedback", K::Float, -0.95f, 0.95f, 0.5f);
        add(P::FlangerMix, "flanger_mix", "Flanger Mix", K::Float, 0, 1, 0.5f);

        add(P::DelayOn, "delay_on", "Delay On", K::Bool, 0, 1, 0);
        add(P::DelayTime, "delay_time", "Delay Time", K::Float, 1, 2000, 375, 300, "ms");
        add(P::DelaySync, "delay_sync", "Delay Sync", K::Bool, 0, 1, 1);
        add(P::DelayDiv, "delay_div", "Delay Division", K::Choice, 0, static_cast<float>(kNumSyncDivisions - 1), 11, 0, {}, kSyncDivisionNames);
        add(P::DelayFeedback, "delay_feedback", "Delay Feedback", K::Float, 0, 1, 0.4f);
        add(P::DelayPingPong, "delay_pingpong", "Delay Ping-Pong", K::Bool, 0, 1, 1);
        add(P::DelayTone, "delay_tone", "Delay Tone", K::Float, 500, 20000, 8000, 4000, "Hz");
        add(P::DelayMix, "delay_mix", "Delay Mix", K::Float, 0, 1, 0.3f);

        add(P::ReverbOn, "reverb_on", "Reverb On", K::Bool, 0, 1, 0);
        add(P::ReverbSize, "reverb_size", "Reverb Size", K::Float, 0, 1, 0.6f);
        add(P::ReverbDecay, "reverb_decay", "Reverb Decay", K::Float, 0.2f, 20, 2.5f, 2.0f, "s");
        add(P::ReverbDamping, "reverb_damping", "Reverb Damping", K::Float, 0, 1, 0.4f);
        add(P::ReverbPreDelay, "reverb_predelay", "Reverb Pre-Delay", K::Float, 0, 200, 10, 0, "ms");
        add(P::ReverbWidth, "reverb_width", "Reverb Width", K::Float, 0, 1, 1);
        add(P::ReverbMix, "reverb_mix", "Reverb Mix", K::Float, 0, 1, 0.25f);

        add(P::CompOn, "comp_on", "Compressor On", K::Bool, 0, 1, 0);
        add(P::CompMode, "comp_mode", "Compressor Mode", K::Choice, 0, 1, 0, 0, {}, "Single|OTT");
        add(P::CompThreshold, "comp_threshold", "Compressor Threshold", K::Float, -60, 0, -18, 0, "dB");
        add(P::CompRatio, "comp_ratio", "Compressor Ratio", K::Float, 1, 20, 4, 4);
        add(P::CompAttack, "comp_attack", "Compressor Attack", K::Float, 0.1f, 100, 5, 10, "ms");
        add(P::CompRelease, "comp_release", "Compressor Release", K::Float, 10, 1000, 100, 150, "ms");
        add(P::CompMakeup, "comp_makeup", "Compressor Makeup", K::Float, 0, 24, 0, 0, "dB");
        add(P::CompDepth, "comp_depth", "OTT Depth", K::Float, 0, 1, 0.5f);
        add(P::CompMix, "comp_mix", "Compressor Mix", K::Float, 0, 1, 1);

        add(P::EqOn, "eq_on", "EQ On", K::Bool, 0, 1, 0);
        add(P::EqLowGain, "eq_low_gain", "EQ Low Gain", K::Float, -18, 18, 0, 0, "dB");
        add(P::EqLowFreq, "eq_low_freq", "EQ Low Freq", K::Float, 20, 1000, 120, 150, "Hz");
        add(P::EqMidGain, "eq_mid_gain", "EQ Mid Gain", K::Float, -18, 18, 0, 0, "dB");
        add(P::EqMidFreq, "eq_mid_freq", "EQ Mid Freq", K::Float, 100, 10000, 1000, 1000, "Hz");
        add(P::EqMidQ, "eq_mid_q", "EQ Mid Q", K::Float, 0.2f, 8, 0.9f, 1.0f);
        add(P::EqHighGain, "eq_high_gain", "EQ High Gain", K::Float, -18, 18, 0, 0, "dB");
        add(P::EqHighFreq, "eq_high_freq", "EQ High Freq", K::Float, 1000, 20000, 6000, 6000, "Hz");
        add(P::EqMix, "eq_mix", "EQ Mix", K::Float, 0, 1, 1);

        add(P::FfxOn, "ffx_on", "Filter FX On", K::Bool, 0, 1, 0);
        add(P::FfxType, "ffx_type", "Filter FX Type", K::Choice, 0, 9, 0, 0, {},
            "LP 12|LP 24|HP 12|HP 24|BP 12|BP 24|Notch 12|Notch 24|Ladder 12|Ladder 24");
        add(P::FfxCutoff, "ffx_cutoff", "Filter FX Cutoff", K::Float, 20, 20000, 20000, 1000, "Hz");
        add(P::FfxResonance, "ffx_resonance", "Filter FX Resonance", K::Float, 0, 1, 0.1f);
        add(P::FfxDrive, "ffx_drive", "Filter FX Drive", K::Float, 0, 1, 0);
        add(P::FfxMix, "ffx_mix", "Filter FX Mix", K::Float, 0, 1, 1);

        for (int e = 0; e < kNumEnvelopes; ++e)
        {
            const juce::String pid = "env" + juce::String(e + 1) + "_", pn = "Env " + juce::String(e + 1) + " ";
            add(envParam(e, EnvField::Attack), pid + "attack", pn + "Attack", K::Float, 0, kMaxEnvMs, e == 0 ? 1.0f : 5.0f, 500, "ms");
            add(envParam(e, EnvField::Decay), pid + "decay", pn + "Decay", K::Float, 0, kMaxEnvMs, 1000, 500, "ms");
            add(envParam(e, EnvField::Sustain), pid + "sustain", pn + "Sustain", K::Float, 0, 1, e == 0 ? 1.0f : 0.5f);
            add(envParam(e, EnvField::Release), pid + "release", pn + "Release", K::Float, 0, kMaxEnvMs, e == 0 ? 15.0f : 300.0f, 500, "ms");
            add(envParam(e, EnvField::AttackCurve), pid + "attack_curve", pn + "Attack Curve", K::Float, -1, 1, 0);
            add(envParam(e, EnvField::DecayCurve), pid + "decay_curve", pn + "Decay Curve", K::Float, -1, 1, -0.6f);
            add(envParam(e, EnvField::ReleaseCurve), pid + "release_curve", pn + "Release Curve", K::Float, -1, 1, -0.6f);
        }

        for (int l = 0; l < kNumLfos; ++l)
        {
            const juce::String pid = "lfo" + juce::String(l + 1) + "_", pn = "LFO " + juce::String(l + 1) + " ";
            add(lfoParam(l, LfoField::Rate), pid + "rate", pn + "Rate", K::Float, 0.01f, 50.0f, 2.0f, 2.0f, "Hz");
            add(lfoParam(l, LfoField::Sync), pid + "sync", pn + "Sync", K::Bool, 0, 1, 0);
            add(lfoParam(l, LfoField::SyncDiv), pid + "sync_div", pn + "Sync Division", K::Choice, 0,
                static_cast<float>(kNumSyncDivisions - 1), 7, 0, {}, kSyncDivisionNames);
            add(lfoParam(l, LfoField::Mode), pid + "mode", pn + "Mode", K::Choice, 0, 2, 0, 0, {}, "Trig|Env|Free");
            add(lfoParam(l, LfoField::Phase), pid + "phase", pn + "Start Phase", K::Float, 0, 1, 0);
        }

        for (int m = 0; m < kNumMacros; ++m)
            add(macroParam(m), "macro" + juce::String(m + 1), "Macro " + juce::String(m + 1), K::Float, 0, 1, 0);

        const auto dests = destinationChoices();
        for (int s = 0; s < kNumModSlots; ++s)
        {
            const juce::String pid = "mod" + juce::String(s + 1) + "_", pn = "Mod " + juce::String(s + 1) + " ";
            add(modParam(s, ModField::Source), pid + "source", pn + "Source", K::Choice, 0,
                static_cast<float>(kNumModSources - 1), 0, 0, {}, kModSourceNames).automatable = false;
            add(modParam(s, ModField::Aux), pid + "aux", pn + "Aux Source", K::Choice, 0,
                static_cast<float>(kNumModSources - 1), 0, 0, {}, kModSourceNames).automatable = false;
            add(modParam(s, ModField::Dest), pid + "dest", pn + "Destination", K::Choice, 0,
                static_cast<float>(kNumModDestinations - 1), 0, 0, {}, dests).automatable = false;
            add(modParam(s, ModField::Amount), pid + "amount", pn + "Amount", K::Float, -1, 1, 0);
            add(modParam(s, ModField::Curve), pid + "curve", pn + "Curve", K::Float, -1, 1, 0);
            add(modParam(s, ModField::Bipolar), pid + "bipolar", pn + "Bipolar", K::Bool, 0, 1, 0);
        }

        jassert(static_cast<int>(specs.size()) == kNumParams);

        for (int d = 1; d < kNumModDestinations; ++d)
            specs[static_cast<size_t>(kModDestinations[d])].modulatable = true;
    }
};

const Builder& builder()
{
    static const Builder b;
    return b;
}

struct Tables
{
    std::array<juce::NormalisableRange<float>, kNumParams> ranges;
    std::unordered_map<juce::String, P> byId;

    Tables()
    {
        for (int i = 0; i < kNumParams; ++i)
        {
            const auto& s = paramSpec(i);
            juce::NormalisableRange<float> r { s.min, s.max };
            if (s.kind != ParamKind::Float)
                r.interval = 1.0f;
            else if (s.centre != 0.0f && s.centre > s.min && s.centre < s.max)
                r.setSkewForCentre(s.centre);
            ranges[static_cast<size_t>(i)] = r;
            byId[s.id] = s.param;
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
    return s.unit.isEmpty() ? juce::String() : " " + s.unit;
}
} // namespace

const ParamSpec& paramSpec(P p)
{
    return builder().specs[static_cast<size_t>(p)];
}

P paramFromId(const juce::String& id)
{
    const auto& m = tables().byId;
    const auto it = m.find(id);
    return it != m.end() ? it->second : P::Count;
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
