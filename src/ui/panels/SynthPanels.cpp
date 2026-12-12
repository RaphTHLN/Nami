#include "ui/panels/SynthPanels.h"

namespace nami::ui
{
using S = Knob::Size;

namespace
{
constexpr float kControlH = static_cast<float>(kotoba::size::controlHeightCompact);
constexpr float kCaptionH = 14.0f;
} // namespace

// ====================================================================================
TabStrip::TabStrip(const juce::StringArray& names, const juce::String& accessibleTitle, bool proportionalWidths)
    : kotoba::Segmented(names), proportional(proportionalWidths)
{
    for (int i = 0; i < getNumChildComponents(); ++i)
        getChildComponent(i)->setTitle(accessibleTitle + " " + names[i]);
    juce::Component::setTitle(accessibleTitle);
    setFocusContainerType(FocusContainerType::focusContainer);
}

void TabStrip::resized()
{
    if (!proportional)
    {
        kotoba::Segmented::resized();
        return;
    }
    // Segments sized to their text, the spare width shared equally; 1 px hairline between two.
    auto area = getLocalBounds().reduced(1);
    const int n = getNumChildComponents();
    if (n == 0)
        return;
    std::vector<float> widths;
    float total = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        auto* b = dynamic_cast<juce::TextButton*>(getChildComponent(i));
        const auto text = b != nullptr ? b->getButtonText() : juce::String();
        const auto w = theme::textWidth(*this, text, theme::isValueText(text) ? kotoba::type::value : kotoba::type::button)
                       + 2.0f * kotoba::space::md;
        widths.push_back(w);
        total += w;
    }
    const float spare = std::max(0.0f, static_cast<float>(area.getWidth() - (n - 1)) - total) / static_cast<float>(n);
    float x = static_cast<float>(area.getX());
    for (int i = 0; i < n; ++i)
    {
        const float right = i == n - 1 ? static_cast<float>(area.getRight()) : x + widths[static_cast<size_t>(i)] + spare;
        getChildComponent(i)->setBounds(juce::roundToInt(x), area.getY(), juce::roundToInt(right) - juce::roundToInt(x),
                                        area.getHeight());
        x = static_cast<float>(juce::roundToInt(right) + 1);
    }
}

// ====================================================================================
SubPanel::SubPanel(NamiProcessor& p)
    : Module(p, "Sub", "03"), shape(p.getState(), P::SubShape), octave(p.getState(), P::SubOctave, false, "Oct")
{
    setPowerParam(P::SubOn);
    toFilter = makeToggle(state, P::SubToFilter, juce::CharPointer_UTF8("\xe2\x86\x92 Filter"));
    level = makeKnob(state, P::SubLevel, "Level", S::Small);
    pan = makeKnob(state, P::SubPan, "Pan", S::Small);
    for (juce::Component* c : std::initializer_list<juce::Component*> { toFilter.button.get(), &shape, &octave,
                                                                         level.knob.get(), pan.knob.get() })
        addAndMakeVisible(c);
}

void SubPanel::refresh()
{
    updateModRings(processor, { &level, &pan });
}

void SubPanel::layoutContent(juce::Rectangle<float> b, juce::Rectangle<float>)
{
    auto column = b.removeFromLeft(96.0f);
    const float h = std::min(kControlH, (column.getHeight() - 8.0f) / 3.0f);
    shape.setBounds(column.removeFromTop(h).toNearestInt());
    column.removeFromTop(4.0f);
    octave.setBounds(column.removeFromTop(h).toNearestInt());
    toFilter.button->setBounds(column.removeFromBottom(h).toNearestInt());
    b.removeFromLeft(4.0f);
    layoutRow(b, { &level, &pan });
}

// ====================================================================================
NoisePanel::NoisePanel(NamiProcessor& p) : Module(p, "Noise", "04"), type(p.getState(), P::NoiseType)
{
    setPowerParam(P::NoiseOn);
    toFilter = makeToggle(state, P::NoiseToFilter, juce::CharPointer_UTF8("\xe2\x86\x92 Filter"));
    level = makeKnob(state, P::NoiseLevel, "Level", S::Small);
    pan = makeKnob(state, P::NoisePan, "Pan", S::Small);
    for (juce::Component* c : std::initializer_list<juce::Component*> { toFilter.button.get(), &type, level.knob.get(),
                                                                         pan.knob.get() })
        addAndMakeVisible(c);
}

void NoisePanel::refresh()
{
    updateModRings(processor, { &level, &pan });
}

void NoisePanel::layoutContent(juce::Rectangle<float> b, juce::Rectangle<float>)
{
    auto column = b.removeFromLeft(96.0f);
    const float h = std::min(kControlH, (column.getHeight() - 8.0f) / 3.0f);
    type.setBounds(column.removeFromTop(h).toNearestInt());
    toFilter.button->setBounds(column.removeFromBottom(h).toNearestInt());
    b.removeFromLeft(4.0f);
    layoutRow(b, { &level, &pan });
}

// ====================================================================================
FilterPanel::FilterPanel(NamiProcessor& p)
    : Module(p, "Filter", "05"), type(p.getState(), P::FilterType, true), response(p)
{
    setPowerParam(P::FilterOn);
    cutoff = makeKnob(state, P::FilterCutoff, "Cutoff", S::Medium);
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
    type.setBounds(header.removeFromRight(160.0f).withSizeKeepingCentre(160.0f, kControlH).toNearestInt());
    auto knobs = b.removeFromBottom(static_cast<float>(cutoff.knob->getIdealHeight()));
    b.removeFromBottom(static_cast<float>(kotoba::space::sm));
    dividerY = b.getBottom();
    b.removeFromBottom(static_cast<float>(kotoba::space::md));
    response.setBounds(b.toNearestInt());
    layoutRow(knobs, { &cutoff, &resonance, &drive, &mix, &keyTrack });
}

void FilterPanel::paintDecorations(juce::Graphics& g)
{
    drawHorizontalDivider(g, dividerY);
}

// ====================================================================================
EnvPanel::EnvPanel(NamiProcessor& p)
    : Module(p, "Envelopes", "06"), tabs({ "1", "2", "3", "4" }, "Envelope"), handle(ModSource::Env1), display(p, 0)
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
    handle.setBounds(header.removeFromRight(kControlH).withSizeKeepingCentre(kControlH, kControlH).toNearestInt());
    header.removeFromRight(static_cast<float>(kotoba::space::sm));
    tabs.setBounds(header.removeFromRight(4 * 30.0f).withSizeKeepingCentre(120.0f, kControlH).toNearestInt());

    auto knobs = b.removeFromBottom(static_cast<float>(sets[0].attack.knob->getIdealHeight()));
    b.removeFromBottom(static_cast<float>(kotoba::space::sm));
    dividerY = b.getBottom();
    b.removeFromBottom(static_cast<float>(kotoba::space::md));
    display.setBounds(b.toNearestInt());

    adsrGroup = knobs.removeFromLeft(knobs.getWidth() * 0.65f);
    curveGroup = knobs.withTrimmedLeft(static_cast<float>(kotoba::space::sm));
    const auto curveKnobs = curveGroup.withTrimmedTop(curveGroup.getHeight() - sets[0].attackCurve.knob->getIdealHeight());
    for (auto& s : sets)
    {
        layoutRow(adsrGroup, { &s.attack, &s.decay, &s.sustain, &s.release });
        layoutRow(curveKnobs, { &s.attackCurve, &s.decayCurve, &s.releaseCurve });
    }
}

void EnvPanel::paintDecorations(juce::Graphics& g)
{
    drawHorizontalDivider(g, dividerY);
    drawVerticalDivider(g, curveGroup.getX() - kotoba::space::sm * 0.5f, dividerY + 1.0f, static_cast<float>(getHeight() - 1));
    theme::drawCaption(g, *this, curveGroup.withHeight(kCaptionH).withTrimmedLeft(4.0f), "Curves");
}

// ====================================================================================
LfoPanel::LfoPanel(NamiProcessor& p)
    : Module(p, "LFO", "07"), tabs({ "1", "2", "3", "4" }, "LFO"), handle(ModSource::Lfo1), editor(p, 0)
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
    handle.setBounds(header.removeFromRight(kControlH).withSizeKeepingCentre(kControlH, kControlH).toNearestInt());
    header.removeFromRight(static_cast<float>(kotoba::space::sm));
    shapeButton.setBounds(header.removeFromRight(76.0f).withSizeKeepingCentre(76.0f, kControlH).toNearestInt());
    header.removeFromRight(static_cast<float>(kotoba::space::sm));
    tabs.setBounds(header.removeFromRight(120.0f).withSizeKeepingCentre(120.0f, kControlH).toNearestInt());

    auto row = b.removeFromBottom(static_cast<float>(sets[0].rate.knob->getIdealHeight()));
    b.removeFromBottom(static_cast<float>(kotoba::space::sm));
    dividerY = b.getBottom();
    b.removeFromBottom(static_cast<float>(kotoba::space::md));
    editor.setBounds(b.toNearestInt());

    auto rateArea = row.removeFromLeft(76.0f);
    auto phaseArea = row.removeFromLeft(76.0f);
    row.removeFromLeft(static_cast<float>(kotoba::space::lg));
    const float groupW = (row.getWidth() - kotoba::space::lg) * 0.5f;
    timingGroup = row.removeFromLeft(groupW);
    row.removeFromLeft(static_cast<float>(kotoba::space::lg));
    modeGroup = row;
    for (auto& s : sets)
    {
        s.rate.knob->setBounds(rateArea.toNearestInt());
        s.phase.knob->setBounds(phaseArea.toNearestInt());
        auto t = timingGroup.withTrimmedTop(kCaptionH + 4.0f);
        s.sync.button->setBounds(t.removeFromTop(kControlH).toNearestInt());
        t.removeFromTop(4.0f);
        s.division->setBounds(t.removeFromTop(kControlH).toNearestInt());
        s.mode->setBounds(modeGroup.withTrimmedTop(kCaptionH + 4.0f).withHeight(kControlH).toNearestInt());
    }
}

void LfoPanel::paintDecorations(juce::Graphics& g)
{
    drawHorizontalDivider(g, dividerY);
    const float bottom = static_cast<float>(getHeight() - 1);
    drawVerticalDivider(g, timingGroup.getX() - kotoba::space::lg * 0.5f, dividerY + 1.0f, bottom);
    drawVerticalDivider(g, modeGroup.getX() - kotoba::space::lg * 0.5f, dividerY + 1.0f, bottom);
    theme::drawCaption(g, *this, timingGroup.withHeight(kCaptionH), "Tempo sync");
    theme::drawCaption(g, *this, modeGroup.withHeight(kCaptionH), "Retrigger");
}

// ====================================================================================
MacroPanel::MacroPanel(NamiProcessor& p) : Module(p, "Macros", "08")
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
    hint = b.removeFromBottom(kCaptionH);
    const float knobH = static_cast<float>(knobs[0].knob->getIdealHeight());
    const float blockH = knobH + kotoba::space::sm + kControlH;
    auto row = b.withSizeKeepingCentre(b.getWidth(), blockH);
    const float w = row.getWidth() / static_cast<float>(kNumMacros);
    for (size_t m = 0; m < static_cast<size_t>(kNumMacros); ++m)
    {
        auto cell = row.removeFromLeft(w);
        knobs[m].knob->setBounds(cell.removeFromTop(knobH).toNearestInt());
        handles[m].setBounds(cell.removeFromBottom(kControlH).withSizeKeepingCentre(kControlH, kControlH).toNearestInt());
    }
}

void MacroPanel::paintDecorations(juce::Graphics& g)
{
    theme::drawText(g, *this, "Drag a handle onto a knob to modulate it", hint, juce::Justification::centred,
                    kotoba::paletteFor(*this).textMuted, kotoba::type::caption);
}
} // namespace nami::ui
