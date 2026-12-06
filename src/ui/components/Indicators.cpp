#include "ui/components/Indicators.h"

namespace nami::ui
{
void Led::draw(juce::Graphics& g, juce::Rectangle<float> b, juce::Colour c, float level)
{
    const auto centre = b.getCentre();
    const float d = std::min(b.getWidth(), b.getHeight()) * 0.45f;
    const auto dome = juce::Rectangle<float>(d, d).withCentre(centre);

    // Halo on the panel (drawn first, under the bezel).
    if (level > 0.01f)
    {
        juce::ColourGradient halo(c.withAlpha(0.55f * level), centre.x, centre.y, c.withAlpha(0.0f),
                                  centre.x + d * 1.1f, centre.y, true);
        g.setGradientFill(halo);
        g.fillEllipse(dome.expanded(d * 0.6f));
    }
    // Chrome bezel.
    const auto bezel = dome.expanded(d * 0.22f);
    g.setColour(juce::Colours::black.withAlpha(0.5f));
    g.fillEllipse(bezel.translated(0.6f, 0.9f));
    juce::ColourGradient chrome(juce::Colour(0xffe6e8ea), bezel.getX(), bezel.getY(), juce::Colour(0xff4c4f53),
                                bezel.getRight(), bezel.getBottom(), false);
    g.setGradientFill(chrome);
    g.fillEllipse(bezel);

    // Dome: dark tinted plastic when off, emissive when on.
    const auto off = c.withMultipliedBrightness(0.28f).withMultipliedSaturation(0.7f);
    const auto lit = off.interpolatedWith(c, level);
    juce::ColourGradient body(lit.brighter(0.5f * level + 0.1f), dome.getCentreX() - d * 0.15f,
                              dome.getCentreY() - d * 0.15f, lit.darker(0.6f), dome.getRight(), dome.getBottom(), true);
    g.setGradientFill(body);
    g.fillEllipse(dome);
    if (level > 0.01f)
    {
        g.setColour(juce::Colours::white.withAlpha(0.55f * level));
        g.fillEllipse(juce::Rectangle<float>(d * 0.35f, d * 0.35f).withCentre(dome.getCentre()));
    }
    // Specular glint (top-left).
    g.setColour(juce::Colours::white.withAlpha(0.7f));
    g.fillEllipse(dome.getX() + d * 0.2f, dome.getY() + d * 0.16f, d * 0.26f, d * 0.18f);
}

void LcdDisplay::draw(juce::Graphics& g, juce::Rectangle<float> b, const juce::String& line1, const juce::String& line2)
{
    using namespace theme;
    // Bezel: black window cut into the plate.
    g.setColour(juce::Colours::black);
    g.fillRoundedRectangle(b, 3.0f);
    g.setColour(juce::Colours::white.withAlpha(0.12f));
    g.drawRoundedRectangle(b.translated(0.5f, 0.8f), 3.0f, 0.8f);
    auto glass = b.reduced(2.5f);

    // Backlight: warm, brighter in the middle.
    juce::ColourGradient back(colour::lcdBack.brighter(0.25f), glass.getCentreX(), glass.getCentreY(),
                              colour::lcdBack.darker(0.4f), glass.getX(), glass.getY(), true);
    g.setGradientFill(back);
    g.fillRoundedRectangle(glass, 2.0f);

    // Dot-matrix ghost grid (unlit pixels).
    const bool twoLines = line2.isNotEmpty();
    const float textH = twoLines ? glass.getHeight() * 0.42f : glass.getHeight() * 0.62f;
    const auto f = font(Face::Mono, textH);
    const float cellW = juce::GlyphArrangement::getStringWidth(f, "M") + 1.0f;
    g.setColour(colour::lcdGhost.withAlpha(0.55f));
    for (float x = glass.getX() + 4.0f; x + cellW - 1.0f < glass.getRight() - 3.0f; x += cellW)
    {
        if (twoLines)
        {
            g.fillRect(x, glass.getY() + glass.getHeight() * 0.06f, cellW - 1.5f, glass.getHeight() * 0.40f);
            g.fillRect(x, glass.getY() + glass.getHeight() * 0.54f, cellW - 1.5f, glass.getHeight() * 0.40f);
        }
        else
            g.fillRect(x, glass.getY() + glass.getHeight() * 0.18f, cellW - 1.5f, glass.getHeight() * 0.64f);
    }

    // Lit text with a soft glow.
    auto drawLine = [&](const juce::String& s, juce::Rectangle<float> area) {
        juce::GlyphArrangement ga;
        ga.addLineOfText(f, s.toUpperCase(), area.getX(), area.getCentreY() + textH * 0.36f);
        juce::Path p;
        ga.createPath(p);
        for (int i = 3; i >= 1; --i)
        {
            g.setColour(colour::lcdAmber.withAlpha(0.10f));
            g.strokePath(p, juce::PathStrokeType(static_cast<float>(i) * 1.1f));
        }
        g.setColour(colour::lcdAmber);
        g.fillPath(p);
    };
    auto text = glass.reduced(4.0f, 0.0f);
    if (twoLines)
    {
        drawLine(line1, text.removeFromTop(glass.getHeight() * 0.5f).translated(0.0f, 0.5f));
        drawLine(line2, text.translated(0.0f, -0.5f));
    }
    else
        drawLine(line1, text);

    // Glass reflection (light from the top-left).
    juce::ColourGradient refl(juce::Colours::white.withAlpha(0.10f), glass.getX(), glass.getY(),
                              juce::Colours::transparentWhite, glass.getX() + glass.getWidth() * 0.4f,
                              glass.getBottom(), false);
    g.setGradientFill(refl);
    g.fillRoundedRectangle(glass, 2.0f);
}
} // namespace nami::ui
