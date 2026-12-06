#pragma once

#include "plugin/PluginProcessor.h"
#include "ui/NamiLookAndFeel.h"
#include "ui/components/Logo.h"
#include "ui/panels/CreditsOverlay.h"
#include "ui/panels/OscPanel.h"

namespace nami
{
/** Phase 6 preview editor: header (logo + credits button) and the OSC A module
    card on the neumorphic backdrop. The full layout replaces the body. */
class NamiEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit NamiEditor(NamiProcessor&);
    ~NamiEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;

    void showCredits(bool shouldShow);

    static constexpr int kHeaderHeight = 64;

private:
    void timerCallback() override { oscPanel.refresh(); }

    NamiProcessor& processor;
    ui::NamiLookAndFeel lookAndFeel;
    juce::TooltipWindow tooltips { this, 600 };
    ui::Logo logo;
    juce::TextButton creditsButton { "i" };
    ui::OscPanel oscPanel;
    ui::CreditsOverlay credits;
    static constexpr int kFrame = 14;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(NamiEditor)
};
} // namespace nami
