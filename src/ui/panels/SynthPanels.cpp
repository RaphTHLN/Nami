#include "ui/panels/SynthPanels.h"

namespace nami::ui
{
using S = Knob::Size;

// ====================================================================================
TabStrip::TabStrip(const juce::StringArray& names, const juce::String& accessibleTitle)
{
    static int nextGroup = 9000;
    const int group = ++nextGroup;
    for (int i = 0; i < names.size(); ++i)
    {
        auto b = std::make_unique<juce::TextButton>(names[i]);
        b->setClickingTogglesState(true);
        b->setRadioGroupId(group);
        b->setTitle(accessibleTitle + " " + names[i]);
        b->onClick = [this, i] {
            if (buttons[static_cast<size_t>(i)]->getToggleState() && selected != i)
            {
                selected = i;
                if (onChange)
                    onChange(i);
            }
        };
        addAndMakeVisible(*b);
        buttons.push_back(std::move(b));
    }
    buttons.front()->setToggleState(true, juce::dontSendNotification);
    setTitle(accessibleTitle);
    setFocusContainerType(FocusContainerType::focusContainer);
}

void TabStrip::setSelected(int index, juce::NotificationType n)
{
    index = std::clamp(index, 0, static_cast<int>(buttons.size()) - 1);
    buttons[static_cast<size_t>(index)]->setToggleState(true, juce::dontSendNotification);
    const bool changed = index != selected;
    selected = index;
    if (changed && n != juce::dontSendNotification && onChange)
        onChange(index);
}

void TabStrip::resized()
{
    auto b = getLocalBounds().toFloat();
    const float w = b.getWidth() / static_cast<float>(buttons.size());
    for (auto& btn : buttons)
        btn->setBounds(b.removeFromLeft(w).toNearestInt());
}

// ====================================================================================
SubNoisePanel::SubNoisePanel(NamiProcessor& p)
    : Module(p), subShape(p.getState(), P::SubShape), subOctave(p.getState(), P::SubOctave, false, "Oct"),
      noiseType(p.getState(), P::NoiseType)
{
    setTitle("Sub and noise");
    subOn = makePower(state, P::SubOn);
    noiseOn = makePower(state, P::NoiseOn);
    subToFilter = makeToggle(state, P::SubToFilter, juce::CharPointer_UTF8("\xe2\x86\x92 Filter"));
    noiseToFilter = makeToggle(state, P::NoiseToFilter, juce::CharPointer_UTF8("\xe2\x86\x92 Filter"));
    subLevel = makeKnob(state, P::SubLevel, "Level", S::Medium);
    subPan = makeKnob(state, P::SubPan, "Pan", S::Medium);
    noiseLevel = makeKnob(state, P::NoiseLevel, "Level", S::Medium);
    noisePan = makeKnob(state, P::NoisePan, "Pan", S::Medium);
    for (juce::Component* c : std::initializer_list<juce::Component*> {
             subOn.button.get(), noiseOn.button.get(), subToFilter.button.get(), noiseToFilter.button.get(), &subShape,
             &subOctave, &noiseType, subLevel.knob.get(), subPan.knob.get(), noiseLevel.knob.get(), noisePan.knob.get() })
        addAndMakeVisible(c);
}

void SubNoisePanel::refresh()
{
    updateModRings(processor, { &subLevel, &subPan, &noiseLevel, &noisePan });
}

void SubNoisePanel::layoutContent(juce::Rectangle<float> b, juce::Rectangle<float>)
{
    auto left = b.removeFromLeft((b.getWidth() - 18.0f) * 0.5f);
    divider = b.removeFromLeft(18.0f);
    auto right = b;

    auto half = [](juce::Rectangle<float> area, BoundPower& pw, BoundToggle& toFilter, juce::Rectangle<float>& titleArea) {
        auto header = area.removeFromTop(38.0f);
        pw.button->setBounds(header.removeFromLeft(36.0f).withSizeKeepingCentre(36.0f, 36.0f).toNearestInt());
        toFilter.button->setBounds(header.removeFromRight(88.0f).withSizeKeepingCentre(88.0f, 34.0f).toNearestInt());
        titleArea = header.withTrimmedLeft(8.0f);
        return area;
    };
    auto subBody = half(left, subOn, subToFilter, subTitle);
    auto noiseBody = half(right, noiseOn, noiseToFilter, noiseTitle);

    auto subSel = subBody.removeFromLeft(104.0f).withTrimmedTop(4.0f);
    subShape.setBounds(subSel.removeFromTop(34.0f).toNearestInt());
    subSel.removeFromTop(4.0f);
    subOctave.setBounds(subSel.removeFromTop(34.0f).toNearestInt());
    layoutRow(subBody, { &subLevel, &subPan });

    auto noiseSel = noiseBody.removeFromLeft(104.0f).withTrimmedTop(4.0f);
    noiseType.setBounds(noiseSel.removeFromTop(34.0f).toNearestInt());
    layoutRow(noiseBody, { &noiseLevel, &noisePan });
}

void SubNoisePanel::paintDecorations(juce::Graphics& g)
{
    using namespace theme;
    materials::drawText(g, "Sub", subTitle, juce::Justification::centredLeft, colour::textStrong, Face::Title, kTitleSize, false);
    materials::drawText(g, "Noise", noiseTitle, juce::Justification::centredLeft, colour::textStrong, Face::Title,
                        kTitleSize, false);
    // Engraved divider.
    const float x = divider.getCentreX();
    g.setColour(colour::shadowDark.withAlpha(0.45f));
    g.drawVerticalLine(juce::roundToInt(x), divider.getY() + 6.0f, divider.getBottom() - 6.0f);
    g.setColour(colour::shadowLight);
    g.drawVerticalLine(juce::roundToInt(x) + 1, divider.getY() + 6.0f, divider.getBottom() - 6.0f);
}

// ====================================================================================
FilterPanel::FilterPanel(NamiProcessor& p) : Module(p, "Filter"), type(p.getState(), P::FilterType, true), response(p)
{
    setPowerParam(P::FilterOn);
    cutoff = makeKnob(state, P::FilterCutoff, "Cutoff", S::Large);
    resonance = makeKnob(state, P::FilterResonance, "Reso", S::Medium);
    drive = makeKnob(state, P::FilterDrive, "Drive", S::Medium);
    mix = makeKnob(state, P::FilterMix, "Mix", S::Medium);
    keyTrack = makeKnob(state, P::FilterKeyTrack, "Key", S::Medium);
    addAndMakeVisible(type);
    addAndMakeVisible(response);
    for (auto* k : { &cutoff, &resonance, &drive, &mix, &keyTrack })
        addAndMakeVisible(*k->knob);
}

void FilterPanel::refresh()
{
    response.refresh();
    updateModRings(processor, { &cutoff, &resonance, &drive, &mix, &keyTrack });
}

void FilterPanel::layoutContent(juce::Rectangle<float> b, juce::Rectangle<float> header)
{
    type.setBounds(header.removeFromRight(178.0f).withSizeKeepingCentre(178.0f, 34.0f).toNearestInt());
    auto knobs = b.removeFromBottom(88.0f);
    b.removeFromBottom(6.0f);
    response.setBounds(b.withTrimmedTop(4.0f).toNearestInt());
    cutoff.knob->setBounds(knobs.removeFromLeft(96.0f).toNearestInt());
    layoutRow(knobs, { &resonance, &drive, &mix, &keyTrack });
}

// ====================================================================================
EnvPanel::EnvPanel(NamiProcessor& p)
    : Module(p, "Envelopes"), tabs({ "1", "2", "3", "4" }, "Envelope"), handle(ModSource::Env1), display(p, 0)
{
    for (int e = 0; e < kNumEnvelopes; ++e)
    {
        auto& s = sets[static_cast<size_t>(e)];
        s.attack = makeKnob(state, envParam(e, EnvField::Attack), "Attack", S::Medium);
        s.decay = makeKnob(state, envParam(e, EnvField::Decay), "Decay", S::Medium);
        s.sustain = makeKnob(state, envParam(e, EnvField::Sustain), "Sustain", S::Medium);
        s.release = makeKnob(state, envParam(e, EnvField::Release), "Release", S::Medium);
        s.attackCurve = makeKnob(state, envParam(e, EnvField::AttackCurve), "Att", S::Small);
        s.decayCurve = makeKnob(state, envParam(e, EnvField::DecayCurve), "Dec", S::Small);
        s.releaseCurve = makeKnob(state, envParam(e, EnvField::ReleaseCurve), "Rel", S::Small);
        for (auto* k : s.all())
            addChildComponent(*k->knob);
    }
    tabs.onChange = [this](int i) { selectEnvelope(i); };
    addAndMakeVisible(tabs);
    addAndMakeVisible(handle);
    addAndMakeVisible(display);
    selectEnvelope(0);
}

void EnvPanel::selectEnvelope(int index)
{
    current = index;
    tabs.setSelected(index, juce::dontSendNotification);
    for (int e = 0; e < kNumEnvelopes; ++e)
        for (auto* k : sets[static_cast<size_t>(e)].all())
            k->knob->setVisible(e == index);
    handle.setSource(static_cast<ModSource>(static_cast<int>(ModSource::Env1) + index));
    display.setEnvelope(index);
}

void EnvPanel::refresh()
{
    display.refresh();
    updateModRings(processor, sets[static_cast<size_t>(current)].all());
}

void EnvPanel::layoutContent(juce::Rectangle<float> b, juce::Rectangle<float> header)
{
    handle.setBounds(header.removeFromRight(38.0f).withSizeKeepingCentre(38.0f, 38.0f).toNearestInt());
    header.removeFromRight(6.0f);
    tabs.setBounds(header.removeFromRight(4 * 40.0f).withSizeKeepingCentre(160.0f, 36.0f).toNearestInt());

    auto knobs = b.removeFromBottom(84.0f);
    b.removeFromBottom(18.0f);
    display.setBounds(b.withTrimmedTop(4.0f).toNearestInt());

    adsrGroup = knobs.removeFromLeft(knobs.getWidth() * 0.62f);
    curveGroup = knobs.withTrimmedLeft(6.0f);
    for (auto& s : sets)
    {
        layoutRow(adsrGroup, { &s.attack, &s.decay, &s.sustain, &s.release });
        layoutRow(curveGroup, { &s.attackCurve, &s.decayCurve, &s.releaseCurve });
    }
}

void EnvPanel::paintDecorations(juce::Graphics& g)
{
    drawCaption(g, adsrGroup, "Envelope");
    drawCaption(g, curveGroup, "Curves");
}

// ====================================================================================
LfoPanel::LfoPanel(NamiProcessor& p)
    : Module(p, "LFO"), tabs({ "1", "2", "3", "4" }, "LFO"), handle(ModSource::Lfo1), editor(p, 0)
{
    for (int l = 0; l < kNumLfos; ++l)
    {
        auto& s = sets[static_cast<size_t>(l)];
        s.rate = makeKnob(state, lfoParam(l, LfoField::Rate), "Rate", S::Medium);
        s.phase = makeKnob(state, lfoParam(l, LfoField::Phase), "Phase", S::Medium);
        s.sync = makeToggle(state, lfoParam(l, LfoField::Sync), "Sync");
        s.division = std::make_unique<ChoiceSelector>(state, lfoParam(l, LfoField::SyncDiv));
        s.mode = std::make_unique<ChoiceSelector>(state, lfoParam(l, LfoField::Mode), true);
        s.mode->setTooltip("Trig: restarts on every note - Env: runs once - Free: never restarts");
        for (juce::Component* c : std::initializer_list<juce::Component*> { s.rate.knob.get(), s.phase.knob.get(),
                                                                             s.sync.button.get(), s.division.get(),
                                                                             s.mode.get() })
            addChildComponent(c);
    }
    tabs.onChange = [this](int i) { selectLfo(i); };
    shapeButton.setTooltip("Preset shapes and editing options");
    shapeButton.onClick = [this] { editor.showShapeMenu(); };
    addAndMakeVisible(tabs);
    addAndMakeVisible(handle);
    addAndMakeVisible(editor);
    addAndMakeVisible(shapeButton);
    selectLfo(0);
}

void LfoPanel::selectLfo(int index)
{
    current = index;
    tabs.setSelected(index, juce::dontSendNotification);
    for (int l = 0; l < kNumLfos; ++l)
    {
        auto& s = sets[static_cast<size_t>(l)];
        const bool v = l == index;
        for (juce::Component* c : std::initializer_list<juce::Component*> { s.rate.knob.get(), s.phase.knob.get(),
                                                                             s.sync.button.get(), s.division.get(),
                                                                             s.mode.get() })
            c->setVisible(v);
    }
    handle.setSource(static_cast<ModSource>(static_cast<int>(ModSource::Lfo1) + index));
    editor.setLfo(index);
}

void LfoPanel::refresh()
{
    editor.refresh();
    auto& s = sets[static_cast<size_t>(current)];
    const bool synced = s.sync.button->getToggleState();
    s.rate.knob->setEnabled(!synced);
    s.division->setEnabled(synced);
    updateModRings(processor, { &s.rate });
}

void LfoPanel::layoutContent(juce::Rectangle<float> b, juce::Rectangle<float> header)
{
    handle.setBounds(header.removeFromRight(38.0f).withSizeKeepingCentre(38.0f, 38.0f).toNearestInt());
    header.removeFromRight(6.0f);
    shapeButton.setBounds(header.removeFromRight(96.0f).withSizeKeepingCentre(96.0f, 36.0f).toNearestInt());
    header.removeFromRight(6.0f);
    tabs.setBounds(header.removeFromRight(160.0f).withSizeKeepingCentre(160.0f, 36.0f).toNearestInt());

    auto row = b.removeFromBottom(84.0f);
    b.removeFromBottom(10.0f);
    editor.setBounds(b.withTrimmedTop(4.0f).toNearestInt());

    const float gap = (row.getWidth() - (72.0f * 2.0f + 132.0f + 150.0f)) / 3.0f;
    auto rateArea = row.removeFromLeft(72.0f);
    auto phaseArea = row.removeFromLeft(72.0f);
    row.removeFromLeft(gap);
    timingGroup = row.removeFromLeft(132.0f).withTrimmedTop(14.0f);
    row.removeFromLeft(gap);
    modeGroup = row.removeFromLeft(150.0f).withTrimmedTop(14.0f);
    for (auto& s : sets)
    {
        s.rate.knob->setBounds(rateArea.toNearestInt());
        s.phase.knob->setBounds(phaseArea.toNearestInt());
        auto t = timingGroup;
        s.sync.button->setBounds(t.removeFromTop(34.0f).toNearestInt());
        t.removeFromTop(2.0f);
        s.division->setBounds(t.removeFromTop(34.0f).toNearestInt());
        s.mode->setBounds(modeGroup.withHeight(34.0f).toNearestInt());
    }
}

void LfoPanel::paintDecorations(juce::Graphics& g)
{
    drawCaption(g, timingGroup, "Tempo sync");
    drawCaption(g, modeGroup, "Retrigger");
}

// ====================================================================================
MacroPanel::MacroPanel(NamiProcessor& p) : Module(p, "Macros")
{
    for (int m = 0; m < kNumMacros; ++m)
    {
        knobs[static_cast<size_t>(m)] = makeKnob(state, macroParam(m), "Macro " + juce::String(m + 1), S::Large);
        handles[static_cast<size_t>(m)].setSource(static_cast<ModSource>(static_cast<int>(ModSource::Macro1) + m));
        addAndMakeVisible(*knobs[static_cast<size_t>(m)].knob);
        addAndMakeVisible(handles[static_cast<size_t>(m)]);
    }
}

void MacroPanel::refresh() {}

void MacroPanel::layoutContent(juce::Rectangle<float> b, juce::Rectangle<float>)
{
    const float cw = b.getWidth() * 0.5f, ch = b.getHeight() * 0.5f;
    for (int m = 0; m < kNumMacros; ++m)
    {
        const auto cell = juce::Rectangle<float>(b.getX() + cw * static_cast<float>(m % 2),
                                                 b.getY() + ch * static_cast<float>(m / 2), cw, ch);
        knobs[static_cast<size_t>(m)].knob->setBounds(cell.reduced(14.0f, 0.0f).toNearestInt());
        handles[static_cast<size_t>(m)].setBounds(
            juce::Rectangle<float>(cell.getRight() - 40.0f, cell.getY() + 2.0f, 34.0f, 34.0f).toNearestInt());
    }
}
} // namespace nami::ui
