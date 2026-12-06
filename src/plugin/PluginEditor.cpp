#include "plugin/PluginEditor.h"
#include "ui/Materials.h"

namespace nami
{
NamiEditor::NamiEditor(NamiProcessor& p) : AudioProcessorEditor(p), processor(p), oscPanel(p, 0)
{
    setLookAndFeel(&lookAndFeel);
    addAndMakeVisible(logo);
    creditsButton.setTooltip("About Nami / credits");
    creditsButton.setTitle("Credits");
    creditsButton.onClick = [this] { showCredits(true); };
    addAndMakeVisible(creditsButton);
    addAndMakeVisible(oscPanel);
    addChildComponent(credits);
    setSize(ui::OscPanel::kWidth + 2 * kFrame, kHeaderHeight + ui::OscPanel::kHeight + kFrame);
    startTimerHz(30);
}

NamiEditor::~NamiEditor()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

void NamiEditor::showCredits(bool shouldShow)
{
    shouldShow ? credits.show() : credits.hide();
}

void NamiEditor::paint(juce::Graphics& g)
{
    ui::materials::drawBackdrop(g, getLocalBounds().toFloat());
}

void NamiEditor::resized()
{
    auto b = getLocalBounds();
    auto header = b.removeFromTop(kHeaderHeight).reduced(kFrame + ui::OscPanel::kMargin - 6, 10);
    creditsButton.setBounds(header.removeFromRight(header.getHeight()));
    logo.setBounds(header.removeFromLeft(170));
    oscPanel.setBounds(kFrame, kHeaderHeight - ui::OscPanel::kMargin + 4, ui::OscPanel::kWidth, ui::OscPanel::kHeight);
    credits.setBounds(getLocalBounds());
}
} // namespace nami
