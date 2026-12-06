#include "plugin/PluginEditor.h"

namespace nami
{
NamiEditor::NamiEditor(NamiProcessor& p) : AudioProcessorEditor(p), processor(p)
{
    setSize(1200, 800);
}

void NamiEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff2b2a28));
    g.setColour(juce::Colour(0xffe8dcc0));
    g.setFont(juce::FontOptions(28.0f));
    g.drawFittedText("Nami", getLocalBounds(), juce::Justification::centred, 1);
}
} // namespace nami
