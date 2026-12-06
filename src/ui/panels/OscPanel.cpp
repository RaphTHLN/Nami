#include "ui/panels/OscPanel.h"
#include "dsp/WavetableFactory.h"
#include "ui/Materials.h"

namespace nami::ui
{
BoundKnob makeKnob(juce::AudioProcessorValueTreeState& state, P param, const juce::String& label, Knob::Size size)
{
    const auto& spec = paramSpec(param);
    BoundKnob b;
    b.param = param;
    b.knob = std::make_unique<Knob>(label, size, spec.min < 0.0f && spec.max > 0.0f);
    b.knob->setUnit(spec.unit);
    b.knob->setDefaultProportion(paramRange(param).convertTo0to1(spec.def));
    b.knob->setDescription(spec.name);
    b.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(state, spec.id, *b.knob);
    return b;
}

void updateModRings(NamiProcessor& proc, std::vector<BoundKnob*> knobs)
{
    auto& state = proc.getState();
    const auto& engine = proc.getEngine();
    for (auto* bk : knobs)
    {
        const int destIndex = modDestinationIndex(bk->param);
        std::vector<Knob::ModRing> rings;
        if (destIndex > 0)
        {
            const float live = engine.getLiveModValue(destIndex);
            for (int s = 0; s < kNumModSlots; ++s)
            {
                const auto src = static_cast<ModSource>(
                    juce::roundToInt(state.getRawParameterValue(paramSpec(modParam(s, ModField::Source)).id)->load()));
                const int dest =
                    juce::roundToInt(state.getRawParameterValue(paramSpec(modParam(s, ModField::Dest)).id)->load());
                const float amount = state.getRawParameterValue(paramSpec(modParam(s, ModField::Amount)).id)->load();
                if (src == ModSource::None || dest != destIndex || std::abs(amount) < 1e-4f)
                    continue;
                rings.push_back({ theme::modSourceColour(src), amount, rings.empty() ? live : -1.0f });
                if (rings.size() == 3)
                    break;
            }
        }
        bk->knob->setModRings(std::move(rings));
    }
}

// ------------------------------------------------------------------------------------
OscPanel::OscPanel(NamiProcessor& p, int oscIndex) : processor(p), osc(oscIndex), ids(kOscParams[oscIndex])
{
    auto& st = processor.getState();
    using S = Knob::Size;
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

    power.setTitle("Oscillator " + juce::String(osc == 0 ? "A" : "B") + " on");
    powerAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(st, paramSpec(ids.on).id, power);
    addAndMakeVisible(power);
    addAndMakeVisible(tableReadout);
    addAndMakeVisible(warpReadout);
    addAndMakeVisible(display);
    setBufferedToImage(true); // the card and its blurred shadows are only re-rendered on resize
    for (auto* b : { &prevTable, &nextTable, &loadTable, &prevWarp, &nextWarp })
        addAndMakeVisible(*b);
    prevTable.setTooltip("Previous wavetable");
    nextTable.setTooltip("Next wavetable");
    loadTable.setTooltip("Import a .wav as a wavetable");
    prevWarp.setTooltip("Previous warp mode");
    nextWarp.setTooltip("Next warp mode");
    prevTable.onClick = [this] { stepTable(-1); };
    nextTable.onClick = [this] { stepTable(1); };
    prevWarp.onClick = [this] { stepWarp(-1); };
    nextWarp.onClick = [this] { stepWarp(1); };
    loadTable.onClick = [this] { browseForWavetable(); };

    refresh();
}

OscPanel::~OscPanel() = default;

void OscPanel::stepTable(int delta)
{
    auto* param = processor.getState().getParameter(paramSpec(ids.table).id);
    const int count = dsp::WavetableFactory::kNumFactoryTables; // cycling skips "User" when none is loaded
    const int current = juce::roundToInt(param->convertFrom0to1(param->getValue()));
    const int next = ((std::min(current, count - 1) + delta) % count + count) % count;
    param->beginChangeGesture();
    param->setValueNotifyingHost(param->convertTo0to1(static_cast<float>(next)));
    param->endChangeGesture();
    processor.updateWavetables();
    refresh();
}

void OscPanel::stepWarp(int delta)
{
    auto* param = processor.getState().getParameter(paramSpec(ids.warpMode).id);
    const auto& spec = paramSpec(ids.warpMode);
    const int count = static_cast<int>(spec.max) + 1;
    const int current = juce::roundToInt(param->convertFrom0to1(param->getValue()));
    const int next = ((current + delta) % count + count) % count;
    param->beginChangeGesture();
    param->setValueNotifyingHost(param->convertTo0to1(static_cast<float>(next)));
    param->endChangeGesture();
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
    auto& st = processor.getState();
    const auto table = processor.getCurrentWavetable(osc);
    display.setWavetable(table);

    const float base = st.getRawParameterValue(paramSpec(ids.wtPos).id)->load();
    const float live = processor.getEngine().getLiveModValue(modDestinationIndex(ids.wtPos));
    display.setPosition(base, live);

    const int frames = table != nullptr ? table->getNumFrames() : 1;
    const int frame = juce::roundToInt((live >= 0.0f ? live : base) * static_cast<float>(frames - 1)) + 1;
    tableReadout.setText(table != nullptr ? table->getName() : juce::String("--"),
                         juce::String(frame).paddedLeft('0', 3) + "/" + juce::String(frames).paddedLeft('0', 3));

    const auto warpNames = paramChoices(ids.warpMode);
    const int warp = juce::roundToInt(st.getRawParameterValue(paramSpec(ids.warpMode).id)->load());
    warpReadout.setText(warpNames[std::clamp(warp, 0, warpNames.size() - 1)]);
    warpAmount.knob->setEnabled(warp != 0);

    updateModRings(processor, { &wtPos, &level, &pan, &warpAmount, &fine, &phase, &detune, &blend, &spread });
}

void OscPanel::paint(juce::Graphics& g)
{
    using namespace theme;
    juce::Path cardPath;
    cardPath.addRoundedRectangle(card, kCardRadius);
    materials::raised(g, cardPath, kElevationCard);

    // Header: power switch (child) + title + subtitle.
    auto header = card.withHeight(kModuleTitleHeight + 12.0f).reduced(18.0f, 0.0f).withTrimmedLeft(40.0f);
    materials::drawText(g, osc == 0 ? "Oscillator A" : "Oscillator B", header.withTrimmedTop(6.0f),
                        juce::Justification::centredLeft, colour::textStrong, Face::Title, kTitleSize, false);
    materials::drawText(g, "Wavetable", header.withTrimmedTop(6.0f), juce::Justification::centredRight,
                        colour::textDim, Face::Label, kLabelSize);

    auto caption = [&](juce::Rectangle<float> r, const juce::String& text) {
        const auto capArea = r.withHeight(14.0f).translated(0.0f, -12.0f);
        materials::drawText(g, text, capArea.withTrimmedLeft(12.0f), juce::Justification::centredLeft, colour::textDim);
        g.setGradientFill(materials::accentGradient(capArea));
        g.fillRoundedRectangle(capArea.getX() + 2.0f, capArea.getCentreY() - 1.5f, 6.0f, 3.0f, 1.5f);
    };
    caption(tuneGroup, "Tune");
    caption(unisonGroup, "Unison");
}

void OscPanel::resized()
{
    using namespace theme;
    card = getLocalBounds().toFloat().reduced(static_cast<float>(kMargin));
    auto b = card.reduced(14.0f, 10.0f);

    auto header = b.removeFromTop(kModuleTitleHeight + 2.0f);
    power.setBounds(header.removeFromLeft(40.0f).withSizeKeepingCentre(40.0f, 40.0f).toNearestInt());

    // Table read-out + browser buttons.
    auto row = b.removeFromTop(40.0f);
    loadTable.setBounds(row.removeFromRight(64.0f).toNearestInt());
    nextTable.setBounds(row.removeFromRight(38.0f).toNearestInt());
    prevTable.setBounds(row.removeFromRight(38.0f).toNearestInt());
    tableReadout.setBounds(row.toNearestInt());

    b.removeFromTop(4.0f);
    display.setBounds(b.removeFromTop(124.0f).toNearestInt());
    b.removeFromTop(2.0f);

    auto place = [](BoundKnob& k, juce::Rectangle<float> area) { k.knob->setBounds(area.toNearestInt()); };
    auto main = b.removeFromTop(90.0f);
    place(wtPos, main.removeFromLeft(88.0f));
    place(level, main.removeFromLeft(66.0f));
    place(pan, main.removeFromLeft(66.0f));
    place(warpAmount, main.removeFromRight(66.0f));
    auto warpCol = main.reduced(0.0f, 10.0f);
    warpReadout.setBounds(warpCol.removeFromTop(36.0f).toNearestInt());
    auto warpButtons = warpCol.removeFromTop(34.0f);
    prevWarp.setBounds(warpButtons.removeFromLeft(warpButtons.getWidth() * 0.5f).toNearestInt());
    nextWarp.setBounds(warpButtons.toNearestInt());

    b.removeFromTop(16.0f);
    auto smallRow = b.removeFromTop(66.0f);
    tuneGroup = smallRow.removeFromLeft(smallRow.getWidth() * 0.5f);
    unisonGroup = smallRow;
    auto layoutGroup = [&](juce::Rectangle<float> g, std::initializer_list<BoundKnob*> knobs) {
        auto inner = g;
        const float w = inner.getWidth() / static_cast<float>(knobs.size());
        for (auto* k : knobs)
            place(*k, inner.removeFromLeft(w));
    };
    layoutGroup(tuneGroup, { &octave, &semi, &fine, &phase });
    layoutGroup(unisonGroup, { &unison, &detune, &blend, &spread });
}
} // namespace nami::ui
