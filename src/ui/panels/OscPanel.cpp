#include "ui/panels/OscPanel.h"
#include "dsp/WavetableFactory.h"

namespace nami::ui
{
// ------------------------------------------------------------------------------------
OscPanel::OscPanel(NamiProcessor& p, int oscIndex)
    : Module(p, oscIndex == 0 ? "Oscillator A" : "Oscillator B"), osc(oscIndex), ids(kOscParams[oscIndex]),
      warpMode(p.getState(), kOscParams[oscIndex].warpMode)
{
    auto& st = state;
    using S = Knob::Size;
    setPowerParam(ids.on);
    wtPos = makeKnob(st, ids.wtPos, "WT Pos", S::Large);
    level = makeKnob(st, ids.level, "Level", S::Medium);
    pan = makeKnob(st, ids.pan, "Pan", S::Medium);
    warpAmount = makeKnob(st, ids.warpAmount, "Warp", S::Medium);
    octave = makeKnob(st, ids.octave, "Oct", S::Small);
    semi = makeKnob(st, ids.semi, "Semi", S::Small);
    fine = makeKnob(st, ids.fine, "Fine", S::Small);
    phase = makeKnob(st, ids.phase, "Phase", S::Small);
    unison = makeKnob(st, ids.unison, "Voices", S::Small);
    detune = makeKnob(st, ids.detune, "Detune", S::Small);
    blend = makeKnob(st, ids.blend, "Blend", S::Small);
    spread = makeKnob(st, ids.spread, "Spread", S::Small);
    for (auto* k : { &wtPos, &level, &pan, &warpAmount, &octave, &semi, &fine, &phase, &unison, &detune, &blend, &spread })
        addAndMakeVisible(*k->knob);

    toFilter = makeToggle(st, ids.toFilter, juce::String(juce::CharPointer_UTF8("\xe2\x86\x92 Filter")));
    addAndMakeVisible(*toFilter.button);
    addAndMakeVisible(tableReadout);
    addAndMakeVisible(display);
    addAndMakeVisible(warpMode);
    for (auto* b : { &prevTable, &nextTable, &loadTable })
        addAndMakeVisible(*b);
    prevTable.setTooltip("Previous wavetable");
    nextTable.setTooltip("Next wavetable");
    loadTable.setTooltip("Import a .wav as a wavetable");
    prevTable.onClick = [this] { stepTable(-1); };
    nextTable.onClick = [this] { stepTable(1); };
    loadTable.onClick = [this] { browseForWavetable(); };

    refresh();
}

OscPanel::~OscPanel() = default;

void OscPanel::stepTable(int delta)
{
    auto* param = state.getParameter(paramSpec(ids.table).id);
    const int count = dsp::WavetableFactory::kNumFactoryTables; // cycling skips "User" when none is loaded
    const int current = juce::roundToInt(param->convertFrom0to1(param->getValue()));
    const int next = ((std::min(current, count - 1) + delta) % count + count) % count;
    param->beginChangeGesture();
    param->setValueNotifyingHost(param->convertTo0to1(static_cast<float>(next)));
    param->endChangeGesture();
    processor.updateWavetables();
    refresh();
}

void OscPanel::browseForWavetable()
{
    chooser = std::make_unique<juce::FileChooser>("Import wavetable", juce::File(), "*.wav;*.aif;*.aiff;*.flac");
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                         [safe = juce::Component::SafePointer<OscPanel>(this)](const juce::FileChooser& fc) {
                             if (safe == nullptr || fc.getResult() == juce::File())
                                 return;
                             safe->processor.loadUserWavetable(safe->osc, fc.getResult());
                             safe->refresh();
                         });
}

void OscPanel::refresh()
{
    const auto table = processor.getCurrentWavetable(osc);
    display.setWavetable(table);

    const float base = processor.paramValue(ids.wtPos);
    const float live = processor.getEngine().getLiveModValue(modDestinationIndex(ids.wtPos));
    display.setPosition(base, live);

    const int frames = table != nullptr ? table->getNumFrames() : 1;
    const int frame = juce::roundToInt((live >= 0.0f ? live : base) * static_cast<float>(frames - 1)) + 1;
    tableReadout.setText(table != nullptr ? table->getName() : juce::String("--"),
                         juce::String(frame).paddedLeft('0', 3) + "/" + juce::String(frames).paddedLeft('0', 3));

    warpAmount.knob->setEnabled(warpMode.getIndex() != 0);

    updateModRings(processor, { &wtPos, &level, &pan, &warpAmount, &fine, &phase, &detune, &blend, &spread });
}

void OscPanel::paintDecorations(juce::Graphics& g)
{
    drawCaption(g, warpArea, "Warp mode");
    drawCaption(g, tuneGroup, "Tune");
    drawCaption(g, unisonGroup, "Unison");
}

void OscPanel::layoutContent(juce::Rectangle<float> b, juce::Rectangle<float> header)
{
    toFilter.button->setBounds(header.removeFromRight(92.0f).withSizeKeepingCentre(92.0f, 36.0f).toNearestInt());

    auto row = b.removeFromTop(40.0f);
    loadTable.setBounds(row.removeFromRight(64.0f).toNearestInt());
    nextTable.setBounds(row.removeFromRight(38.0f).toNearestInt());
    prevTable.setBounds(row.removeFromRight(38.0f).toNearestInt());
    tableReadout.setBounds(row.toNearestInt());

    auto small = b.removeFromBottom(64.0f);
    b.removeFromBottom(16.0f);
    auto main = b.removeFromBottom(88.0f);
    b.removeFromTop(4.0f);
    display.setBounds(b.reduced(0.0f, 2.0f).toNearestInt());

    auto place = [](BoundKnob& k, juce::Rectangle<float> area) { k.knob->setBounds(area.toNearestInt()); };
    place(wtPos, main.removeFromLeft(84.0f));
    place(level, main.removeFromLeft(62.0f));
    place(pan, main.removeFromLeft(62.0f));
    place(warpAmount, main.removeFromRight(62.0f));
    warpArea = main.reduced(2.0f, 0.0f).withTrimmedTop(26.0f).withHeight(34.0f);
    warpMode.setBounds(warpArea.toNearestInt());

    tuneGroup = small.removeFromLeft(small.getWidth() * 0.5f);
    unisonGroup = small;
    layoutRow(tuneGroup, { &octave, &semi, &fine, &phase });
    layoutRow(unisonGroup, { &unison, &detune, &blend, &spread });
}
} // namespace nami::ui
