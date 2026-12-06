#pragma once

#include "ui/components/ModDisplays.h"
#include "ui/panels/Module.h"

namespace nami::ui
{
/** Row of radio pill buttons ("1 2 3 4", "Synth Matrix FX"). */
class TabStrip final : public juce::Component
{
public:
    explicit TabStrip(const juce::StringArray& names, const juce::String& accessibleTitle = {});
    std::function<void(int)> onChange;
    void setSelected(int index, juce::NotificationType n = juce::sendNotificationSync);
    int getSelected() const noexcept { return selected; }
    void resized() override;
    juce::TextButton& getButton(int i) { return *buttons[static_cast<size_t>(i)]; }

private:
    std::vector<std::unique_ptr<juce::TextButton>> buttons;
    int selected = 0;
};

// ------------------------------------------------------------------------------------
/** Sub oscillator and noise generator, side by side. */
class SubNoisePanel final : public Module
{
public:
    explicit SubNoisePanel(NamiProcessor&);
    void refresh() override;

private:
    void layoutContent(juce::Rectangle<float> content, juce::Rectangle<float> header) override;
    void paintDecorations(juce::Graphics&) override;

    BoundPower subOn, noiseOn;
    BoundToggle subToFilter, noiseToFilter;
    ChoiceSelector subShape, subOctave, noiseType;
    BoundKnob subLevel, subPan, noiseLevel, noisePan;
    juce::Rectangle<float> subTitle, noiseTitle, divider;
};

// ------------------------------------------------------------------------------------
class FilterPanel final : public Module
{
public:
    explicit FilterPanel(NamiProcessor&);
    void refresh() override;

private:
    void layoutContent(juce::Rectangle<float> content, juce::Rectangle<float> header) override;

    ChoiceSelector type;
    FilterResponse response;
    BoundKnob cutoff, resonance, drive, mix, keyTrack;
};

// ------------------------------------------------------------------------------------
/** ENV 1-4 (tabs): shape display with draggable nodes, ADSR and curve knobs. */
class EnvPanel final : public Module
{
public:
    explicit EnvPanel(NamiProcessor&);
    void refresh() override;
    void selectEnvelope(int index);

private:
    void layoutContent(juce::Rectangle<float> content, juce::Rectangle<float> header) override;
    void paintDecorations(juce::Graphics&) override;

    TabStrip tabs;
    ModSourceHandle handle;
    EnvelopeDisplay display;
    struct Set
    {
        BoundKnob attack, decay, sustain, release, attackCurve, decayCurve, releaseCurve;
        std::vector<BoundKnob*> all() { return { &attack, &decay, &sustain, &release, &attackCurve, &decayCurve, &releaseCurve }; }
    };
    std::array<Set, kNumEnvelopes> sets;
    int current = 0;
    juce::Rectangle<float> adsrGroup, curveGroup;
};

// ------------------------------------------------------------------------------------
/** LFO 1-4 (tabs): drawable shape, rate / sync / mode / phase. */
class LfoPanel final : public Module
{
public:
    explicit LfoPanel(NamiProcessor&);
    void refresh() override;
    void selectLfo(int index);

private:
    void layoutContent(juce::Rectangle<float> content, juce::Rectangle<float> header) override;
    void paintDecorations(juce::Graphics&) override;

    TabStrip tabs;
    ModSourceHandle handle;
    LfoEditor editor;
    juce::TextButton shapeButton { juce::CharPointer_UTF8("Shape \xe2\x96\xbe") };
    struct Set
    {
        BoundKnob rate, phase;
        BoundToggle sync;
        std::unique_ptr<ChoiceSelector> division, mode;
    };
    std::array<Set, kNumLfos> sets;
    int current = 0;
    juce::Rectangle<float> timingGroup, modeGroup;
};

// ------------------------------------------------------------------------------------
class MacroPanel final : public Module
{
public:
    explicit MacroPanel(NamiProcessor&);
    void refresh() override;

private:
    void layoutContent(juce::Rectangle<float> content, juce::Rectangle<float> header) override;

    std::array<BoundKnob, kNumMacros> knobs;
    std::array<ModSourceHandle, kNumMacros> handles;
};
} // namespace nami::ui
