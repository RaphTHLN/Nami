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
    addAndMakeVisible(powerLed);
    addAndMakeVisible(tableLcd);
    addAndMakeVisible(warpLcd);
    addAndMakeVisible(crt);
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
    crt.setWavetable(table);

    const float base = st.getRawParameterValue(paramSpec(ids.wtPos).id)->load();
    const float live = processor.getEngine().getLiveModValue(modDestinationIndex(ids.wtPos));
    crt.setPosition(base, live);

    const bool on = st.getRawParameterValue(paramSpec(ids.on).id)->load() > 0.5f;
    powerLed.setLevel(on ? 1.0f : 0.0f);

    const int frames = table != nullptr ? table->getNumFrames() : 1;
    const int frame = juce::roundToInt((live >= 0.0f ? live : base) * static_cast<float>(frames - 1)) + 1;
    tableLcd.setText(table != nullptr ? table->getName() : juce::String("--"),
                     "POS " + juce::String(frame).paddedLeft('0', 3) + "/" + juce::String(frames).paddedLeft('0', 3));

    const auto warpNames = paramChoices(ids.warpMode);
    const int warp = juce::roundToInt(st.getRawParameterValue(paramSpec(ids.warpMode).id)->load());
    warpLcd.setText(warpNames[std::clamp(warp, 0, warpNames.size() - 1)]);
    warpAmount.knob->setEnabled(warp != 0);

    updateModRings(processor, { &wtPos, &level, &pan, &warpAmount, &fine, &phase, &detune, &blend, &spread });
}

void OscPanel::paint(juce::Graphics& g)
{
    using namespace theme;
    const float scale = std::max(1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    const auto b = getLocalBounds().toFloat();
    materials::drawPlate(g, b, scale, 0x51u + static_cast<uint32_t>(osc));

    // Title strip.
    auto title = b.withHeight(kModuleTitleHeight).reduced(12.0f, 0.0f);
    materials::drawSilkscreen(g, osc == 0 ? "Osc A" : "Osc B", title.withTrimmedLeft(22.0f),
                              juce::Justification::centredLeft, colour::silkscreen, Face::Title, kTitleSize);
    materials::drawSilkscreen(g, "Wavetable oscillator", title.withTrimmedLeft(80.0f), juce::Justification::centredLeft,
                              colour::silkscreenDim);
    g.setColour(juce::Colours::black.withAlpha(0.45f));
    g.drawHorizontalLine(juce::roundToInt(b.getY() + kModuleTitleHeight), b.getX() + 8.0f, b.getRight() - 8.0f);
    g.setColour(juce::Colours::white.withAlpha(0.08f));
    g.drawHorizontalLine(juce::roundToInt(b.getY() + kModuleTitleHeight) + 1, b.getX() + 8.0f, b.getRight() - 8.0f);

    // Engraved group outlines with silkscreen captions.
    auto group = [&](juce::Rectangle<float> r, const juce::String& caption) {
        const float w = juce::GlyphArrangement::getStringWidth(font(Face::Label, kLabelSize), caption.toUpperCase()) * 1.1f + 10.0f;
        const auto capArea = juce::Rectangle<float>(r.getX() + 8.0f, r.getY() - 6.0f, w, 12.0f);
        {
            // Engraved outline with a gap for the caption.
            juce::Graphics::ScopedSaveState s(g);
            g.excludeClipRegion(capArea.toNearestInt());
            juce::Path outline;
            outline.addRoundedRectangle(r, 4.0f);
            g.setColour(juce::Colours::black.withAlpha(0.5f));
            g.strokePath(outline, juce::PathStrokeType(1.0f));
            g.setColour(juce::Colours::white.withAlpha(0.10f));
            g.strokePath(outline, juce::PathStrokeType(0.8f), juce::AffineTransform::translation(0.6f, 0.8f));
        }
        materials::drawSilkscreen(g, caption, capArea, juce::Justification::centred, colour::silkscreenDim);
    };
    group(tuneGroup, "Tune");
    group(unisonGroup, "Unison");
}

void OscPanel::resized()
{
    using namespace theme;
    auto b = getLocalBounds().toFloat();
    auto title = b.removeFromTop(kModuleTitleHeight);
    powerLed.setBounds(juce::Rectangle<float>(16.0f, 16.0f).withCentre({ title.getX() + 20.0f, title.getCentreY() }).toNearestInt());
    power.setBounds(juce::Rectangle<float>(24.0f, 30.0f).withCentre({ title.getRight() - 24.0f, title.getCentreY() + 1.0f }).toNearestInt());

    b = b.reduced(10.0f, 6.0f);
    // Row: table LCD + buttons.
    auto lcdRow = b.removeFromTop(30.0f);
    loadTable.setBounds(lcdRow.removeFromRight(46.0f).reduced(0.0f, 3.0f).toNearestInt());
    lcdRow.removeFromRight(4.0f);
    nextTable.setBounds(lcdRow.removeFromRight(24.0f).reduced(0.0f, 3.0f).toNearestInt());
    prevTable.setBounds(lcdRow.removeFromRight(24.0f).reduced(0.0f, 3.0f).toNearestInt());
    lcdRow.removeFromRight(6.0f);
    tableLcd.setBounds(lcdRow.toNearestInt());

    b.removeFromTop(6.0f);
    crt.setBounds(b.removeFromTop(118.0f).toNearestInt());
    b.removeFromTop(4.0f);

    // Main knobs: WT position (large), level, pan, then warp (mode LCD + amount).
    auto main = b.removeFromTop(82.0f);
    auto place = [](BoundKnob& k, juce::Rectangle<float> area) { k.knob->setBounds(area.toNearestInt()); };
    place(wtPos, main.removeFromLeft(86.0f));
    place(level, main.removeFromLeft(64.0f));
    place(pan, main.removeFromLeft(64.0f));
    auto warpArea = main;
    place(warpAmount, warpArea.removeFromRight(64.0f));
    auto warpCol = warpArea.reduced(2.0f, 12.0f);
    warpLcd.setBounds(warpCol.removeFromTop(24.0f).toNearestInt());
    warpCol.removeFromTop(4.0f);
    auto warpButtons = warpCol.removeFromTop(20.0f);
    prevWarp.setBounds(warpButtons.removeFromLeft(warpButtons.getWidth() * 0.5f).reduced(2.0f, 0.0f).toNearestInt());
    nextWarp.setBounds(warpButtons.reduced(2.0f, 0.0f).toNearestInt());

    // Small knobs in two engraved groups.
    b.removeFromTop(8.0f);
    auto smallRow = b.removeFromTop(62.0f);
    tuneGroup = smallRow.removeFromLeft(smallRow.getWidth() * 0.5f).reduced(2.0f, 0.0f);
    unisonGroup = smallRow.reduced(2.0f, 0.0f);
    auto layoutGroup = [&](juce::Rectangle<float> g, std::initializer_list<BoundKnob*> knobs) {
        auto inner = g.reduced(2.0f, 4.0f).withTrimmedTop(2.0f);
        const float w = inner.getWidth() / static_cast<float>(knobs.size());
        for (auto* k : knobs)
            place(*k, inner.removeFromLeft(w));
    };
    layoutGroup(tuneGroup, { &octave, &semi, &fine, &phase });
    layoutGroup(unisonGroup, { &unison, &detune, &blend, &spread });
}
} // namespace nami::ui
