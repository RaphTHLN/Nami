#pragma once

#include "plugin/PluginProcessor.h"
#include "ui/components/CrtDisplay.h"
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

/** One wavetable oscillator module: power switch, table LCD and browser
    buttons, CRT, WT position / level / pan / warp, tuning and unison. */
class OscPanel final : public juce::Component
{
public:
    OscPanel(NamiProcessor& processor, int oscIndex);
    ~OscPanel() override;

    /** Pulls live state (current table, positions, mod rings). Message thread. */
    void refresh();

    void paint(juce::Graphics&) override;
    void resized() override;

    static constexpr int kWidth = 372;
    static constexpr int kHeight = 352;

private:
    void stepTable(int delta);
    void stepWarp(int delta);
    void browseForWavetable();

    NamiProcessor& processor;
    const int osc;
    const OscParamIds& ids;

    juce::ToggleButton power;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> powerAttachment;
    Led powerLed { theme::colour::ledGreen };
    LcdDisplay tableLcd, warpLcd;
    juce::TextButton prevTable { "<" }, nextTable { ">" }, loadTable { "Load" };
    juce::TextButton prevWarp { "<" }, nextWarp { ">" };
    CrtDisplay crt;

    BoundKnob wtPos, level, pan, warpAmount;
    BoundKnob octave, semi, fine, unison, detune, blend, spread, phase;

    std::unique_ptr<juce::FileChooser> chooser;
    juce::Rectangle<float> tuneGroup, unisonGroup;
};
} // namespace nami::ui
