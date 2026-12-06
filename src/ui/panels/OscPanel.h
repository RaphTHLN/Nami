#pragma once

#include "ui/components/Indicators.h"
#include "ui/components/WavetableDisplay.h"
#include "ui/panels/Module.h"

namespace nami::ui
{
/** One wavetable oscillator: power, "→ Filter" routing, table read-out and
    browser, wavetable display, WT position / level / pan / warp, tuning and
    unison. */
class OscPanel final : public Module
{
public:
    OscPanel(NamiProcessor& processor, int oscIndex);
    ~OscPanel() override;

    void refresh() override;

private:
    void layoutContent(juce::Rectangle<float> content, juce::Rectangle<float> header) override;
    void paintDecorations(juce::Graphics&) override;
    void stepTable(int delta);
    void browseForWavetable();

    const int osc;
    const OscParamIds& ids;

    BoundToggle toFilter;
    Readout tableReadout;
    juce::TextButton prevTable { juce::CharPointer_UTF8("\xe2\x80\xb9") }, nextTable { juce::CharPointer_UTF8("\xe2\x80\xba") },
        loadTable { "Load" };
    WavetableDisplay display;
    ChoiceSelector warpMode;

    BoundKnob wtPos, level, pan, warpAmount;
    BoundKnob octave, semi, fine, unison, detune, blend, spread, phase;

    std::unique_ptr<juce::FileChooser> chooser;
    juce::Rectangle<float> warpArea, tuneGroup, unisonGroup;
};
} // namespace nami::ui
