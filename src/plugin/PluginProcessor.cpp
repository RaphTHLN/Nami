#include "plugin/PluginProcessor.h"
#include "dsp/WavetableFactory.h"
#include "plugin/PluginEditor.h"

namespace nami
{
namespace
{
constexpr P kTableParams[] = { P::OscATable, P::OscBTable };
constexpr int kUserTableIndex = dsp::WavetableFactory::kNumFactoryTables; // last choice
} // namespace

NamiProcessor::NamiProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "NamiState", createParameterLayout()),
      binding(apvts)
{
    values.setDefaults();
    subTable = dsp::WavetableFactory::getSubTable();
    updateWavetables();
    startTimerHz(20);
}

NamiProcessor::~NamiProcessor()
{
    stopTimer();
}

void NamiProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    engine.prepare(sampleRate, samplesPerBlock);
    engine.setSubTable(subTable.get());
    scratchR.assign(static_cast<size_t>(std::max(samplesPerBlock, 1)), 0.0f);
    masterGain.reset(sampleRate, 0.02);
    binding.snapshot(values);
    masterGain.setCurrentAndTargetValue(dsp::dbToGain(values[P::MasterVolume]));
}

bool NamiProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void NamiProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();
    if (numChannels == 0 || numSamples == 0)
        return;

    binding.snapshot(values);
    for (int i = 0; i < kNumWavetableOscs; ++i)
        engine.setTable(i, tableSlots[static_cast<size_t>(i)].handoff.acquire());

    float* left = buffer.getWritePointer(0);
    if (numChannels >= 2)
    {
        engine.process(left, buffer.getWritePointer(1), numSamples, midi, values);
    }
    else
    {
        // Mono output: render in pieces that fit the pre-allocated right scratch buffer.
        const int chunk = static_cast<int>(scratchR.size());
        for (int pos = 0; pos < numSamples; pos += chunk)
        {
            const int n = std::min(chunk, numSamples - pos);
            engine.process(left + pos, scratchR.data(), n, midi, values, pos);
            juce::FloatVectorOperations::add(left + pos, scratchR.data(), n);
            juce::FloatVectorOperations::multiply(left + pos, 0.5f, n);
        }
    }

    for (int ch = 2; ch < numChannels; ++ch)
        buffer.clear(ch, 0, numSamples);

    masterGain.setTargetValue(dsp::dbToGain(values[P::MasterVolume]));
    masterGain.applyGain(buffer, numSamples);
}

void NamiProcessor::updateWavetables()
{
    const juce::ScopedLock sl(tableLock);
    for (int osc = 0; osc < kNumWavetableOscs; ++osc)
    {
        auto& slot = tableSlots[static_cast<size_t>(osc)];
        const int selection = static_cast<int>(binding.raw(kTableParams[osc])->load());

        if (selection != slot.selection)
        {
            dsp::WavetablePtr table;
            if (selection == kUserTableIndex)
                table = slot.user;
            if (table == nullptr)
                table = dsp::WavetableFactory::get(std::min(selection, kUserTableIndex - 1));

            slot.selection = selection;
            if (table.get() != slot.published)
            {
                slot.published = table.get();
                slot.handoff.publish(std::move(table));
            }
        }
        slot.handoff.collectGarbage();
    }
}

bool NamiProcessor::loadUserWavetable(int osc, const juce::File& file)
{
    auto table = dsp::WavetableBuilder::fromFile(file);
    if (table == nullptr || osc < 0 || osc >= kNumWavetableOscs)
        return false;

    {
        const juce::ScopedLock sl(tableLock);
        auto& slot = tableSlots[static_cast<size_t>(osc)];
        slot.user = table;
        slot.selection = -1; // force re-publish
    }
    if (auto* param = apvts.getParameter(paramSpec(kTableParams[osc]).id))
        param->setValueNotifyingHost(param->convertTo0to1(static_cast<float>(kUserTableIndex)));
    updateWavetables();
    return true;
}

dsp::WavetablePtr NamiProcessor::getCurrentWavetable(int osc) const
{
    const juce::ScopedLock sl(tableLock);
    return tableSlots[static_cast<size_t>(std::clamp(osc, 0, kNumWavetableOscs - 1))].handoff.getPublished();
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
    updateWavetables();
}
} // namespace nami

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new nami::NamiProcessor();
}
