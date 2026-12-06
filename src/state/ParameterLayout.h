#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace nami
{
/** Builds the complete, versioned parameter layout of the plugin.
    This is the single source of truth for every automatable parameter. */
juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

/** Parameter-version hint passed to every juce::ParameterID. Bump when a
    parameter is added so hosts (AU/VST3) keep old sessions stable. */
inline constexpr int kParameterVersion = 1;
} // namespace nami
