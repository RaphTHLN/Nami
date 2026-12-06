#pragma once

#include "plugin/PluginProcessor.h"
#include "ui/components/WavetableDisplay.h"
#include "ui/components/Indicators.h"
#include "ui/components/Knob.h"

namespace nami::ui
{
/** Knob + APVTS attachment + the modulation destination it represents. */
struct BoundKnob
{
    std::unique_ptr<Knob> knob;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    P param = P::Count;
};

/** Creates a knob bound to `param` (label, default, unit and bipolarity come
    from the parameter spec). */
BoundKnob makeKnob(juce::AudioProcessorValueTreeState& state, P param, const juce::String& label, Knob::Size size);

/** Refreshes the modulation rings of `knobs` from the matrix parameters and the
    engine's live values (message thread, called by the editor's timer). */
void updateModRings(NamiProcessor& proc, std::vector<BoundKnob*> knobs);

/** One wavetable oscillator module, drawn as a raised card: power switch,
    table read-out and browser buttons, wavetable display, WT position / level /
    pan / warp, tuning and unison. The card's shadow needs kMargin around it. */
class OscPanel final : public juce::Component
{
public:
    OscPanel(NamiProcessor& processor, int oscIndex);
    ~OscPanel() override;

    /** Pulls live state (current table, positions, mod rings). Message thread. */
    void refresh();

    void paint(juce::Graphics&) override;
    void resized() override;

    static constexpr int kMargin = 18;                 ///< room for the card's soft shadows
    static constexpr int kWidth = 380 + 2 * kMargin;
    static constexpr int kHeight = 414 + 2 * kMargin;

private:
    void stepTable(int delta);
    void stepWarp(int delta);
    void browseForWavetable();

    NamiProcessor& processor;
    const int osc;
    const OscParamIds& ids;

    juce::ToggleButton power;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> powerAttachment;
    Readout tableReadout, warpReadout;
    juce::TextButton prevTable { juce::CharPointer_UTF8("\xe2\x80\xb9") }, nextTable { juce::CharPointer_UTF8("\xe2\x80\xba") },
        loadTable { "Load" };
    juce::TextButton prevWarp { juce::CharPointer_UTF8("\xe2\x80\xb9") }, nextWarp { juce::CharPointer_UTF8("\xe2\x80\xba") };
    WavetableDisplay display;

    BoundKnob wtPos, level, pan, warpAmount;
    BoundKnob octave, semi, fine, unison, detune, blend, spread, phase;

    std::unique_ptr<juce::FileChooser> chooser;
    juce::Rectangle<float> card, tuneGroup, unisonGroup;
};
} // namespace nami::ui
