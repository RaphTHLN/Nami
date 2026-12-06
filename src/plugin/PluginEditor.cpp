#include "plugin/PluginEditor.h"
#include "ui/Materials.h"

namespace nami
{
NamiEditor::NamiEditor(NamiProcessor& p) : AudioProcessorEditor(p), processor(p), oscPanel(p, 0)
{
    setLookAndFeel(&lookAndFeel);
    addAndMakeVisible(oscPanel);
    setSize(static_cast<int>(ui::theme::kWalnutWidth) + 2 * kFrame + ui::OscPanel::kWidth,
            2 * kFrame + ui::OscPanel::kHeight);
    startTimerHz(30);
}

NamiEditor::~NamiEditor()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

void NamiEditor::paint(juce::Graphics& g)
{
    using namespace ui;
    const float scale = std::max(1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    auto b = getLocalBounds().toFloat();
    auto cheek = b.removeFromLeft(theme::kWalnutWidth);
    materials::drawBrushedMetal(g, b, theme::colour::aluminium, 0.22f, scale, 7u);
    materials::drawWalnut(g, cheek, scale, 3u);
    g.setGradientFill(juce::ColourGradient(juce::Colours::black.withAlpha(0.35f), b.getX(), 0.0f,
                                           juce::Colours::transparentBlack, b.getX() + 7.0f, 0.0f, false));
    g.fillRect(b.withWidth(7.0f));
    const float in = 9.0f;
    materials::drawScrew(g, { b.getX() + in, b.getY() + in }, 8.0f, 0.3f);
    materials::drawScrew(g, { b.getRight() - in, b.getY() + in }, 8.0f, 1.1f);
    materials::drawScrew(g, { b.getX() + in, b.getBottom() - in }, 8.0f, 2.0f);
    materials::drawScrew(g, { b.getRight() - in, b.getBottom() - in }, 8.0f, 0.7f);
}

void NamiEditor::resized()
{
    oscPanel.setBounds(static_cast<int>(ui::theme::kWalnutWidth) + kFrame, kFrame, ui::OscPanel::kWidth,
                       ui::OscPanel::kHeight);
}
} // namespace nami
