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
const juce::Identifier kFxOrderId { "fxOrder" };
const juce::Identifier kPresetNameId { "presetName" };
const juce::Identifier kUserTablesId { "USER_TABLES" };
juce::Identifier userTableProperty(int osc, const char* field)
{
    return juce::Identifier("osc" + juce::String(osc + 1) + field);
}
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
    const auto scratch = static_cast<size_t>(std::max(samplesPerBlock, 512));
    scratchL.assign(scratch, 0.0f);
    scratchR.assign(scratch, 0.0f);
    fxChain.prepare(sampleRate);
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
    if (auto* hostPlayHead = getPlayHead())
        if (const auto pos = hostPlayHead->getPosition())
        {
            transport.bpm = pos->getBpm().orFallback(120.0);
            transport.ppqAtBlockStart = pos->getPpqPosition().orFallback(0.0);
            transport.playing = pos->getIsPlaying();
        }
    engine.setTransport(transport);

    fxChain.setOrder(dsp::fx::unpackFxOrder(fxOrderPacked.load(std::memory_order_acquire)));

    // Virtual keyboard / wheels: applied at the start of the block.
    {
        const auto scope = uiMidiFifo.read(uiMidiFifo.getNumReady());
        auto apply = [this](int start, int count) {
            for (int i = start; i < start + count; ++i)
                engine.handleExternalMidi(uiMidiEvents[static_cast<size_t>(i)].bytes, uiMidiEvents[static_cast<size_t>(i)].size);
        };
        apply(scope.startIndex1, scope.blockSize1);
        apply(scope.startIndex2, scope.blockSize2);
    }

    // Render in pieces that fit the pre-allocated stereo scratch buffers:
    // voices -> global FX chain -> output (summed to mono if needed).
    const int chunk = static_cast<int>(scratchL.size());
    for (int pos = 0; pos < numSamples; pos += chunk)
    {
        const int n = std::min(chunk, numSamples - pos);
        float* l = scratchL.data();
        float* r = scratchR.data();
        engine.process(l, r, n, midi, values, pos);
        engine.computeFxParams(fxValues);
        fxChain.process(l, r, n, fxValues, transport.bpm);
        if (numChannels >= 2)
        {
            buffer.copyFrom(0, pos, l, n);
            buffer.copyFrom(1, pos, r, n);
        }
        else
        {
            juce::FloatVectorOperations::add(l, r, n);
            juce::FloatVectorOperations::multiply(l, 0.5f, n);
            buffer.copyFrom(0, pos, l, n);
        }
    }

    for (int ch = 2; ch < numChannels; ++ch)
        buffer.clear(ch, 0, numSamples);

    masterGain.setTargetValue(dsp::dbToGain(values[P::MasterVolume]));
    masterGain.applyGain(buffer, numSamples);

    for (int ch = 0; ch < std::min(numChannels, 2); ++ch)
        outputPeak[static_cast<size_t>(ch)].store(buffer.getMagnitude(ch, 0, numSamples), std::memory_order_relaxed);
    if (numChannels == 1)
        outputPeak[1].store(outputPeak[0].load(std::memory_order_relaxed), std::memory_order_relaxed);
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
    setUserWavetable(osc, std::move(table));
    return true;
}

void NamiProcessor::setUserWavetable(int osc, dsp::WavetablePtr table, bool select)
{
    if (osc < 0 || osc >= kNumWavetableOscs)
        return;
    auto tree = apvts.state.getOrCreateChildWithName(kUserTablesId, nullptr);
    if (table != nullptr)
    {
        EmbeddedWavetable e;
        e.name = table->getName();
        e.numFrames = table->getNumFrames();
        e.frames = table->getSourceFrames();
        tree.setProperty(userTableProperty(osc, "Name"), e.name, nullptr);
        tree.setProperty(userTableProperty(osc, "Frames"), e.numFrames, nullptr);
        tree.setProperty(userTableProperty(osc, "Data"), e.toBase64(), nullptr);
    }
    else
    {
        for (auto* field : { "Name", "Frames", "Data" })
            tree.removeProperty(userTableProperty(osc, field), nullptr);
    }
    {
        const juce::ScopedLock sl(tableLock);
        auto& slot = tableSlots[static_cast<size_t>(osc)];
        slot.user = std::move(table);
        slot.selection = -1; // force re-publish
    }
    if (select && tableSlots[static_cast<size_t>(osc)].user != nullptr)
        if (auto* param = apvts.getParameter(paramSpec(kTableParams[osc]).id))
            param->setValueNotifyingHost(param->convertTo0to1(static_cast<float>(kUserTableIndex)));
    updateWavetables();
}

void NamiProcessor::loadUserTablesFromState()
{
    const auto tree = apvts.state.getChildWithName(kUserTablesId);
    for (int osc = 0; osc < kNumWavetableOscs; ++osc)
    {
        dsp::WavetablePtr table;
        if (tree.isValid() && tree.hasProperty(userTableProperty(osc, "Data")))
            if (auto e = EmbeddedWavetable::fromBase64(tree[userTableProperty(osc, "Name")].toString(),
                                                       static_cast<int>(tree[userTableProperty(osc, "Frames")]),
                                                       tree[userTableProperty(osc, "Data")].toString()))
                table = dsp::WavetableBuilder::build(e->name, e->frames.data(), e->numFrames);
        const juce::ScopedLock sl(tableLock);
        auto& slot = tableSlots[static_cast<size_t>(osc)];
        slot.user = std::move(table);
        slot.selection = -1;
    }
    updateWavetables();
}

PresetData NamiProcessor::capturePreset() const
{
    PresetData d;
    d.name = getCurrentPresetName();
    ParamValues current;
    for (int i = 0; i < kNumParams; ++i)
        current.v[static_cast<size_t>(i)] = binding.raw(static_cast<P>(i))->load();
    d.setParams(current);
    for (int i = 0; i < kNumLfos; ++i)
        d.lfoShapes[static_cast<size_t>(i)] = lfoShapes[static_cast<size_t>(i)].toString();
    for (auto e : getFxOrder())
        d.fxOrder.push_back(e);

    const juce::ScopedLock sl(tableLock);
    for (int osc = 0; osc < kNumWavetableOscs; ++osc)
    {
        const auto& slot = tableSlots[static_cast<size_t>(osc)];
        if (slot.user != nullptr && static_cast<int>(current[kTableParams[osc]]) == kUserTableIndex)
        {
            EmbeddedWavetable e;
            e.name = slot.user->getName();
            e.numFrames = slot.user->getNumFrames();
            e.frames = slot.user->getSourceFrames();
            d.wavetables[static_cast<size_t>(osc)] = std::move(e);
        }
    }
    return d;
}

void NamiProcessor::applyPreset(const PresetData& preset)
{
    // Tables first, so that selecting "User" finds the new table.
    for (int osc = 0; osc < kNumWavetableOscs; ++osc)
    {
        const auto& e = preset.wavetables[static_cast<size_t>(osc)];
        setUserWavetable(osc, e.has_value() ? dsp::WavetableBuilder::build(e->name, e->frames.data(), e->numFrames)
                                            : nullptr,
                         false);
    }

    const auto presetValues = preset.getParams();
    for (int i = 0; i < kNumParams; ++i)
        if (auto* param = apvts.getParameter(paramSpec(i).id))
        {
            const float norm = param->convertTo0to1(presetValues.v[static_cast<size_t>(i)]);
            if (std::abs(param->getValue() - norm) > 1.0e-7f)
            {
                param->beginChangeGesture();
                param->setValueNotifyingHost(norm);
                param->endChangeGesture();
            }
        }

    for (int i = 0; i < kNumLfos; ++i)
    {
        const auto& str = preset.lfoShapes[static_cast<size_t>(i)];
        setLfoShape(i, str.isNotEmpty() ? dsp::LfoShape::fromString(str) : defaultLfoShape(i));
    }

    dsp::fx::FxOrder order = dsp::fx::kDefaultFxOrder;
    if (preset.fxOrder.size() == order.size())
        for (size_t i = 0; i < order.size(); ++i)
            order[i] = static_cast<uint8_t>(std::clamp(preset.fxOrder[i], 0, 15));
    setFxOrder(dsp::fx::isValidFxOrder(order) ? order : dsp::fx::kDefaultFxOrder);

    apvts.state.setProperty(kPresetNameId, preset.name, nullptr);
    updateWavetables();
}

juce::String NamiProcessor::getCurrentPresetName() const
{
    return apvts.state.getProperty(kPresetNameId, "Init").toString();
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

void NamiProcessor::pushUiMidi(const juce::MidiMessage& m)
{
    const int size = m.getRawDataSize();
    if (size < 1 || size > 3)
        return;
    const auto scope = uiMidiFifo.write(1);
    if (scope.blockSize1 + scope.blockSize2 == 0)
        return; // full: drop (the UI can always send again)
    auto& e = uiMidiEvents[static_cast<size_t>(scope.blockSize1 > 0 ? scope.startIndex1 : scope.startIndex2)];
    std::memcpy(e.bytes, m.getRawData(), static_cast<size_t>(size));
    e.size = static_cast<uint8_t>(size);
}

float NamiProcessor::getUiScale() const
{
    return std::clamp(static_cast<float>(apvts.state.getProperty("uiScale", 1.0)), 0.75f, 2.0f);
}

void NamiProcessor::setUiScale(float scale)
{
    apvts.state.setProperty("uiScale", std::clamp(scale, 0.75f, 2.0f), nullptr);
}

void NamiProcessor::setFxOrder(const dsp::fx::FxOrder& order)
{
    if (!dsp::fx::isValidFxOrder(order))
        return;
    fxOrderPacked.store(dsp::fx::packFxOrder(order), std::memory_order_release);
    juce::StringArray names;
    for (auto e : order)
        names.add(juce::String(static_cast<int>(e)));
    apvts.state.setProperty(kFxOrderId, names.joinIntoString(","), nullptr);
}

dsp::fx::FxOrder NamiProcessor::getFxOrder() const noexcept
{
    return dsp::fx::unpackFxOrder(fxOrderPacked.load(std::memory_order_acquire));
}

void NamiProcessor::loadFxOrderFromState()
{
    const auto tokens = juce::StringArray::fromTokens(apvts.state.getProperty(kFxOrderId).toString(), ",", {});
    dsp::fx::FxOrder order = dsp::fx::kDefaultFxOrder;
    if (tokens.size() == dsp::fx::kNumFx)
        for (int i = 0; i < dsp::fx::kNumFx; ++i)
            order[static_cast<size_t>(i)] = static_cast<uint8_t>(std::clamp(tokens[i].getIntValue(), 0, 15));
    setFxOrder(dsp::fx::isValidFxOrder(order) ? order : dsp::fx::kDefaultFxOrder);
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
    loadUserTablesFromState();
    loadLfoShapesFromState();
    loadFxOrderFromState();
}
} // namespace nami

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new nami::NamiProcessor();
}
