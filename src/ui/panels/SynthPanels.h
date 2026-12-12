#pragma once

#include "ui/components/ModDisplays.h"
#include "ui/panels/Module.h"

namespace nami::ui
{
/** Exclusive choice in a row ("1 2 3 4", "Synth Matrix FX"): a kotoba::Segmented
    (ink frame, selected segment in ink). Segments share the width equally, or in
    proportion to their text. */
class TabStrip final : public kotoba::Segmented
{
public:
    explicit TabStrip(const juce::StringArray& names, const juce::String& accessibleTitle = {},
                      bool proportionalWidths = false);
    void setSelected(int index, juce::NotificationType n = juce::sendNotificationSync) { setSelectedIndex(index, n); }
    int getSelected() const noexcept { return getSelectedIndex(); }
    void resized() override;

private:
    bool proportional;
};

// ------------------------------------------------------------------------------------
/** Sub oscillator: shape, octave, routing, level and pan. */
class SubPanel final : public Module
{
public:
    explicit SubPanel(NamiProcessor&);
    void refresh() override;

private:
    void layoutContent(juce::Rectangle<float> content, juce::Rectangle<float> header) override;

    BoundToggle toFilter;
    ChoiceSelector shape, octave;
    BoundKnob level, pan;
};

/** Noise generator: type, routing, level and pan. */
class NoisePanel final : public Module
{
public:
    explicit NoisePanel(NamiProcessor&);
    void refresh() override;

private:
    void layoutContent(juce::Rectangle<float> content, juce::Rectangle<float> header) override;

    BoundToggle toFilter;
    ChoiceSelector type;
    BoundKnob level, pan;
};

// ------------------------------------------------------------------------------------
class FilterPanel final : public Module
{
public:
    explicit FilterPanel(NamiProcessor&);
    void refresh() override;

private:
    void layoutContent(juce::Rectangle<float> content, juce::Rectangle<float> header) override;
    void paintDecorations(juce::Graphics&) override;

    ChoiceSelector type;
    FilterResponse response;
    BoundKnob cutoff, resonance, drive, mix, keyTrack;
    float dividerY = 0.0f;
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
    float dividerY = 0.0f;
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
    juce::TextButton shapeButton { "Shape" };
    struct Set
    {
        BoundKnob rate, phase;
        BoundToggle sync;
        std::unique_ptr<ChoiceSelector> division, mode;
    };
    std::array<Set, kNumLfos> sets;
    int current = 0;
    juce::Rectangle<float> timingGroup, modeGroup;
    float dividerY = 0.0f;
};

// ------------------------------------------------------------------------------------
/** Four macro knobs, each with a handle to drag it onto a destination. */
class MacroPanel final : public Module
{
public:
    explicit MacroPanel(NamiProcessor&);
    void refresh() override;

private:
    void layoutContent(juce::Rectangle<float> content, juce::Rectangle<float> header) override;
    void paintDecorations(juce::Graphics&) override;

    std::array<BoundKnob, kNumMacros> knobs;
    std::array<ModSourceHandle, kNumMacros> handles;
    juce::Rectangle<float> hint;
};
} // namespace nami::ui
