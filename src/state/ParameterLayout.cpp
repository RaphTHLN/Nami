#include "state/ParameterLayout.h"
#include "state/ParamIds.h"

namespace nami
{
juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add(std::make_unique<AudioParameterFloat>(
        ParameterID { ids::masterVolume, kParameterVersion }, "Master Volume",
        NormalisableRange<float> { -60.0f, 6.0f, 0.01f, 2.0f }, -6.0f,
        AudioParameterFloatAttributes {}.withLabel("dB")));

    return layout;
}
} // namespace nami
