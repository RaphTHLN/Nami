#pragma once

#include "plugin/PluginProcessor.h"
#include "ui/NamiLookAndFeel.h"
#include "ui/panels/OscPanel.h"

namespace nami
{
/** Phase 6 preview editor: the OSC A module card on the neumorphic backdrop
    (interactive, bound to the parameters). The full layout replaces it. */
class NamiEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit NamiEditor(NamiProcessor&);
    ~NamiEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override { oscPanel.refresh(); }

    NamiProcessor& processor;
    ui::NamiLookAndFeel lookAndFeel;
    juce::TooltipWindow tooltips { this, 600 };
    ui::OscPanel oscPanel;
    static constexpr int kFrame = 14;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(NamiEditor)
};
} // namespace nami
