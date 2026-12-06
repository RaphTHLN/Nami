#pragma once

#include "state/ParamSpecs.h"

namespace nami
{
/** Modulation sources. Append-only: the index is stored in sessions. */
enum class ModSource : int
{
    None = 0,
    Env1, Env2, Env3, Env4,
    Lfo1, Lfo2, Lfo3, Lfo4,
    Velocity,
    Note,
    Aftertouch,
    ModWheel,
    PitchBend,
    Macro1, Macro2, Macro3, Macro4,
    Random,
    Slide,
    Count
};

inline constexpr int kNumModSources = static_cast<int>(ModSource::Count);

inline constexpr const char* kModSourceNames =
    "None|Env 1|Env 2|Env 3|Env 4|LFO 1|LFO 2|LFO 3|LFO 4|Velocity|Note|Aftertouch|Mod Wheel|Pitch Bend|"
    "Macro 1|Macro 2|Macro 3|Macro 4|Random|Slide";

/** True for sources whose natural range is already -1..1. */
constexpr bool isBipolarSource(ModSource s) noexcept { return s == ModSource::PitchBend; }

/** Modulation destinations. APPEND-ONLY: index 0 is "None" and every index is
    stored in sessions, so never reorder or remove entries. */
inline constexpr P kModDestinations[] = {
    P::Count, // "None"
    // Oscillator A
    P::OscALevel, P::OscAPan, P::OscAWtPos, P::OscAFine, P::OscACoarse, P::OscAPhase, P::OscADetune, P::OscABlend,
    P::OscASpread, P::OscAWarpAmount,
    // Oscillator B
    P::OscBLevel, P::OscBPan, P::OscBWtPos, P::OscBFine, P::OscBCoarse, P::OscBPhase, P::OscBDetune, P::OscBBlend,
    P::OscBSpread, P::OscBWarpAmount,
    // Sub / noise
    P::SubLevel, P::SubPan, P::NoiseLevel, P::NoisePan,
    // Filter
    P::FilterCutoff, P::FilterResonance, P::FilterDrive, P::FilterMix, P::FilterKeyTrack,
    // LFO rates
    lfoParam(0, LfoField::Rate), lfoParam(1, LfoField::Rate), lfoParam(2, LfoField::Rate), lfoParam(3, LfoField::Rate),
    // Envelope segments
    envParam(0, EnvField::Attack), envParam(0, EnvField::Decay), envParam(0, EnvField::Sustain), envParam(0, EnvField::Release),
    envParam(1, EnvField::Attack), envParam(1, EnvField::Decay), envParam(1, EnvField::Sustain), envParam(1, EnvField::Release),
    envParam(2, EnvField::Attack), envParam(2, EnvField::Decay), envParam(2, EnvField::Sustain), envParam(2, EnvField::Release),
    envParam(3, EnvField::Attack), envParam(3, EnvField::Decay), envParam(3, EnvField::Sustain), envParam(3, EnvField::Release),
    // Effects (evaluated once per block from the newest voice / global sources)
    P::DistDrive, P::DistMix, P::ChorusMix, P::PhaserFreq, P::PhaserMix, P::FlangerMix, P::DelayFeedback,
    P::DelayMix, P::ReverbSize, P::ReverbMix, P::CompDepth, P::EqLowGain, P::EqMidGain, P::EqHighGain,
    P::FfxCutoff, P::FfxResonance, P::FfxMix,
};

inline constexpr int kNumModDestinations = static_cast<int>(std::size(kModDestinations));

/** Index of a parameter in kModDestinations, or 0 (None). */
inline int modDestinationIndex(P p) noexcept
{
    for (int i = 1; i < kNumModDestinations; ++i)
        if (kModDestinations[i] == p)
            return i;
    return 0;
}

/** Tempo-sync divisions, in quarter notes per LFO cycle. */
inline constexpr float kSyncDivisionBeats[] = { 32.0f, 16.0f, 8.0f, 4.0f, 2.0f, 3.0f, 4.0f / 3.0f, 1.0f, 1.5f,
                                                2.0f / 3.0f, 0.5f, 0.75f, 1.0f / 3.0f, 0.25f, 0.375f, 1.0f / 6.0f,
                                                0.125f };
inline constexpr const char* kSyncDivisionNames =
    "8 bars|4 bars|2 bars|1 bar|1/2|1/2 D|1/2 T|1/4|1/4 D|1/4 T|1/8|1/8 D|1/8 T|1/16|1/16 D|1/16 T|1/32";
inline constexpr int kNumSyncDivisions = static_cast<int>(std::size(kSyncDivisionBeats));

enum class LfoMode : int
{
    Trig = 0,
    Env,
    Free
};
} // namespace nami
