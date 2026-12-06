#include "plugin/PluginProcessor.h"
#include "dsp/WavetableFactory.h"
#include "plugin/PluginEditor.h"

namespace nami
{
namespace
{
constexpr P kTableParams[] = { P::OscATable, P::OscBTable };
constexpr int kUserTableIndex = dsp::WavetableFactory::kNumFactoryTables; // last choice
const juce::Identifier kLfoShapesId { "LFO_SHAPES" };
juce::Identifier lfoShapeProperty(int lfo) { return juce::Identifier("lfo" + juce::String(lfo + 1)); }

dsp::LfoShape defaultLfoShape(int lfo)
{
    switch (lfo)
    {
    case 0: return dsp::LfoShape::triangle();
    case 1: return dsp::LfoShape::sine();
    case 2: return dsp::LfoShape::sawDown();
    default: return dsp::LfoShape::square();
    }
}
} // namespace

NamiProcessor::NamiProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "NamiState", createParameterLayout()),
      binding(apvts)
{
    values.setDefaults();
    subTable = dsp::WavetableFactory::getSubTable();
    updateWavetables();
    for (int i = 0; i < kNumLfos; ++i)
        setLfoShape(i, defaultLfoShape(i));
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
    for (int i = 0; i < kNumLfos; ++i)
        engine.setLfoTable(i, lfoHandoffs[static_cast<size_t>(i)].acquire());

    dsp::SynthEngine::Transport transport;
    if (auto* playHead = getPlayHead())
        if (const auto pos = playHead->getPosition())
        {
            transport.bpm = pos->getBpm().orFallback(120.0);
            transport.ppqAtBlockStart = pos->getPpqPosition().orFallback(0.0);
            transport.playing = pos->getIsPlaying();
        }
    engine.setTransport(transport);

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

void NamiProcessor::timerCallback()
{
    updateWavetables();
    for (auto& h : lfoHandoffs)
        h.collectGarbage();
}

void NamiProcessor::publishLfoShape(int lfo)
{
    lfoHandoffs[static_cast<size_t>(lfo)].publish(dsp::LfoTable::render(lfoShapes[static_cast<size_t>(lfo)]));
}

void NamiProcessor::setLfoShape(int lfo, const dsp::LfoShape& shape)
{
    if (lfo < 0 || lfo >= kNumLfos)
        return;
    auto s = shape;
    s.sanitise();
    lfoShapes[static_cast<size_t>(lfo)] = s;
    publishLfoShape(lfo);
    auto tree = apvts.state.getOrCreateChildWithName(kLfoShapesId, nullptr);
    tree.setProperty(lfoShapeProperty(lfo), s.toString(), nullptr);
}

dsp::LfoShape NamiProcessor::getLfoShape(int lfo) const
{
    return lfoShapes[static_cast<size_t>(std::clamp(lfo, 0, kNumLfos - 1))];
}

void NamiProcessor::loadLfoShapesFromState()
{
    const auto tree = apvts.state.getChildWithName(kLfoShapesId);
    for (int i = 0; i < kNumLfos; ++i)
    {
        const auto str = tree.getProperty(lfoShapeProperty(i)).toString();
        setLfoShape(i, str.isNotEmpty() ? dsp::LfoShape::fromString(str) : defaultLfoShape(i));
    }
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
    loadLfoShapesFromState();
}
} // namespace nami

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new nami::NamiProcessor();
}
