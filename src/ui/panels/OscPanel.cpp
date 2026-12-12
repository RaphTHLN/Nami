#include "ui/panels/OscPanel.h"
#include "dsp/WavetableFactory.h"

namespace nami::ui
{
// ------------------------------------------------------------------------------------
void TableField::setText(const juce::String& tableName, const juce::String& frameText)
{
    if (tableName != name || frameText != frames)
    {
        name = tableName;
        frames = frameText;
        repaint();
    }
}

void TableField::paint(juce::Graphics& g)
{
    const auto& p = kotoba::paletteFor(*this);
    const auto r = getLocalBounds().toFloat();
    g.setColour(p.frame);
    g.drawRect(r, static_cast<float>(kotoba::size::border));
    auto text = r.reduced(static_cast<float>(kotoba::space::sm) + 2.0f, 0.0f);
    const auto& indexStyle = theme::isValueText(frames) ? kotoba::type::valueSm : kotoba::type::caption;
    const auto framesW = theme::textWidth(*this, frames, indexStyle) + 4.0f;
    theme::drawText(g, *this, frames, text.removeFromRight(framesW), juce::Justification::centredRight, p.textMuted,
                    indexStyle);
    theme::drawText(g, *this, name, text, juce::Justification::centredLeft, p.text, kotoba::type::body);
}

// ------------------------------------------------------------------------------------
OscPanel::OscPanel(NamiProcessor& p, int oscIndex)
    : Module(p, oscIndex == 0 ? "Oscillator A" : "Oscillator B", oscIndex == 0 ? "01" : "02"), osc(oscIndex),
      ids(kOscParams[oscIndex]),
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
    for (juce::Component* b : std::initializer_list<juce::Component*> { &prevTable, &nextTable, &loadTable })
        addAndMakeVisible(*b);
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

    // Table field: name and position in the factory list (the frame is shown in the display).
    const int count = dsp::WavetableFactory::kNumFactoryTables;
    const int index = juce::roundToInt(processor.paramValue(ids.table));
    tableReadout.setText(table != nullptr ? table->getName() : juce::String("--"),
                         index < count ? juce::String(index + 1).paddedLeft('0', 2) + " / " + juce::String(count).paddedLeft('0', 2)
                                       : juce::String("User"));

    warpAmount.knob->setEnabled(warpMode.getIndex() != 0);

    updateModRings(processor, { &wtPos, &level, &pan, &warpAmount, &fine, &phase, &detune, &blend, &spread });
}

void OscPanel::paintDecorations(juce::Graphics& g)
{
    drawHorizontalDivider(g, dividerY1);
    drawHorizontalDivider(g, dividerY2);
    drawVerticalDivider(g, unisonGroup.getX() - 1.0f, dividerY2 + 1.0f, static_cast<float>(getHeight() - 1));
    theme::drawCaption(g, *this, warpArea.withTrimmedBottom(warpArea.getHeight() - 14.0f), "Warp mode");
    theme::drawCaption(g, *this, tuneGroup.withHeight(14.0f), "Tune");
    theme::drawCaption(g, *this, unisonGroup.withHeight(14.0f).withTrimmedLeft(static_cast<float>(kotoba::space::sm)),
                       "Unison");
}

void OscPanel::layoutContent(juce::Rectangle<float> b, juce::Rectangle<float> header)
{
    toFilter.button->setBounds(header.removeFromRight(88.0f).withSizeKeepingCentre(88.0f, 26.0f).toNearestInt());

    // Wavetable: field, browse, import.
    auto row = b.removeFromTop(static_cast<float>(kotoba::size::controlHeightCompact));
    loadTable.setBounds(row.removeFromRight(64.0f).toNearestInt());
    row.removeFromRight(static_cast<float>(kotoba::space::sm));
    const float h = row.getHeight();
    nextTable.setBounds(row.removeFromRight(h).toNearestInt());
    prevTable.setBounds(row.removeFromRight(h - 1.0f).withWidth(h).toNearestInt());
    tableReadout.setBounds(row.withTrimmedRight(-1.0f).toNearestInt());

    // Bottom section: tune | unison.
    const float smallH = static_cast<float>(octave.knob->getIdealHeight());
    auto small = b.removeFromBottom(14.0f + smallH);
    b.removeFromBottom(static_cast<float>(kotoba::space::sm));
    dividerY2 = b.getBottom();
    b.removeFromBottom(static_cast<float>(kotoba::space::md));

    // Main controls.
    auto main = b.removeFromBottom(static_cast<float>(wtPos.knob->getIdealHeight()));
    b.removeFromBottom(static_cast<float>(kotoba::space::sm));
    dividerY1 = b.getBottom();
    b.removeFromBottom(static_cast<float>(kotoba::space::md));
    b.removeFromTop(static_cast<float>(kotoba::space::sm));
    display.setBounds(b.toNearestInt());

    auto place = [](BoundKnob& k, juce::Rectangle<float> area) { k.knob->setBounds(area.toNearestInt()); };
    place(wtPos, main.removeFromLeft(84.0f));
    place(level, main.removeFromLeft(62.0f));
    place(pan, main.removeFromLeft(62.0f));
    place(warpAmount, main.removeFromRight(62.0f));
    warpArea = main.reduced(4.0f, 0.0f).withTrimmedTop(10.0f).withHeight(14.0f + 4.0f + kotoba::size::controlHeightCompact);
    warpMode.setBounds(warpArea.withTrimmedTop(18.0f).toNearestInt());

    tuneGroup = small.removeFromLeft(small.getWidth() * 0.5f);
    unisonGroup = small;
    layoutRow(tuneGroup.withTrimmedTop(14.0f).withTrimmedRight(4.0f), { &octave, &semi, &fine, &phase });
    layoutRow(unisonGroup.withTrimmedTop(14.0f).withTrimmedLeft(4.0f), { &unison, &detune, &blend, &spread });
}
} // namespace nami::ui
