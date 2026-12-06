#include "plugin/PluginProcessor.h"
#include "plugin/PluginEditor.h"
#include "state/ParamIds.h"
#include "state/ParameterLayout.h"

namespace nami
{
NamiProcessor::NamiProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "NamiState", createParameterLayout())
{
    masterVolumeDb = apvts.getRawParameterValue(ids::masterVolume);
}

void NamiProcessor::prepareToPlay(double sampleRate, int /*samplesPerBlock*/)
{
    masterGain.reset(sampleRate, 0.02);
    masterGain.setCurrentAndTargetValue(juce::Decibels::decibelsToGain(masterVolumeDb->load()));
}

bool NamiProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void NamiProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& /*midi*/)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();
    masterGain.setTargetValue(juce::Decibels::decibelsToGain(masterVolumeDb->load()));
    masterGain.skip(buffer.getNumSamples());
}

juce::AudioProcessorEditor* NamiProcessor::createEditor()
{
    return new NamiEditor(*this);
}

void NamiProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary(*xml, destData);
}

void NamiProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary(data, sizeInBytes))
        if (xml->hasTagName(apvts.state.getType()))
            apvts.replaceState(juce::ValueTree::fromXml(*xml));
}
} // namespace nami

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new nami::NamiProcessor();
}
