#include "plugin/PluginEditor.h"
#include "ui/Materials.h"

namespace nami
{
NamiEditor::NamiEditor(NamiProcessor& p) : AudioProcessorEditor(p), processor(p), oscPanel(p, 0)
{
    setLookAndFeel(&lookAndFeel);
    addAndMakeVisible(oscPanel);
    setSize(ui::OscPanel::kWidth + 2 * kFrame, ui::OscPanel::kHeight + 2 * kFrame);
    startTimerHz(30);
}

NamiEditor::~NamiEditor()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

void NamiEditor::paint(juce::Graphics& g)
{
    ui::materials::drawBackdrop(g, getLocalBounds().toFloat());
}

void NamiEditor::resized()
{
    oscPanel.setBounds(kFrame, kFrame, ui::OscPanel::kWidth, ui::OscPanel::kHeight);
}
} // namespace nami
