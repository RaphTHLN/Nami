#pragma once

#include "ui/components/WavetableDisplay.h"
#include "ui/panels/Module.h"

namespace nami::ui
{
/** Current wavetable: name and frame read-out in a framed field. */
class TableField final : public juce::Component
{
public:
    TableField() { setInterceptsMouseClicks(false, false); }
    void setText(const juce::String& tableName, const juce::String& frameText);
    void paint(juce::Graphics&) override;

private:
    juce::String name, frames;
};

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
    TableField tableReadout;
    IconButton prevTable { theme::Icon::ChevronLeft, "Previous wavetable" },
        nextTable { theme::Icon::ChevronRight, "Next wavetable" };
    juce::TextButton loadTable { "Load" };
    WavetableDisplay display;
    ChoiceSelector warpMode;

    BoundKnob wtPos, level, pan, warpAmount;
    BoundKnob octave, semi, fine, unison, detune, blend, spread, phase;

    std::unique_ptr<juce::FileChooser> chooser;
    juce::Rectangle<float> warpArea, tuneGroup, unisonGroup;
    float dividerY1 = 0.0f, dividerY2 = 0.0f;
};
} // namespace nami::ui
