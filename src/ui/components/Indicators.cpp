#include "ui/components/Indicators.h"

namespace nami::ui
{
void Led::draw(juce::Graphics& g, juce::Rectangle<float> b, juce::Colour c, float level)
{
    using namespace theme;
    const float d = std::min(b.getWidth(), b.getHeight()) * 0.5f;
    const auto dot = juce::Rectangle<float>(d, d).withCentre(b.getCentre());
    juce::Path well;
    well.addEllipse(dot.expanded(1.5f));
    materials::inset(g, well, 1.5f);
    if (level > 0.01f)
    {
        juce::ColourGradient halo(c.withAlpha(0.45f * level), dot.getCentreX(), dot.getCentreY(), c.withAlpha(0.0f),
                                  dot.getCentreX() + d * 1.0f, dot.getCentreY(), true);
        g.setGradientFill(halo);
        g.fillEllipse(dot.expanded(d * 0.5f));
    }
    g.setColour(colour::shadowDark.withAlpha(0.5f).interpolatedWith(c, level));
    g.fillEllipse(dot);
    if (level > 0.01f)
    {
        g.setColour(juce::Colours::white.withAlpha(0.6f * level));
        g.fillEllipse(dot.reduced(d * 0.3f).translated(-d * 0.08f, -d * 0.08f));
    }
}

void Readout::draw(juce::Graphics& g, juce::Rectangle<float> b, const juce::String& title, const juce::String& value)
{
    using namespace theme;
    const auto r = b.reduced(4.0f);
    juce::Path pill;
    pill.addRoundedRectangle(r, std::min(r.getHeight() * 0.5f, 12.0f));
    materials::inset(g, pill, 3.0f);

    auto text = r.reduced(14.0f, 0.0f);
    if (value.isNotEmpty())
    {
        auto valueArea = text.removeFromRight(text.getWidth() * 0.42f);
        materials::drawText(g, value, valueArea, juce::Justification::centredRight, colour::accent, Face::Mono, 12.0f,
                            false);
    }
    materials::drawText(g, title, text, juce::Justification::centredLeft, colour::textStrong, Face::Title, 13.0f, false);
}
} // namespace nami::ui
