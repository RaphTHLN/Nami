#include "ui/components/Logo.h"

namespace nami::ui
{
void Logo::drawEmblem(juce::Graphics& g, juce::Rectangle<float> sq)
{
    using namespace theme;
    const auto disc = sq.reduced(sq.getWidth() * 0.12f);
    juce::Path circle;
    circle.addEllipse(disc);
    materials::raised(g, circle, std::max(2.0f, disc.getWidth() * 0.09f), true);

    // Inner inset ring.
    juce::Path ring;
    ring.addEllipse(disc.reduced(disc.getWidth() * 0.12f));
    materials::inset(g, ring, std::max(1.5f, disc.getWidth() * 0.05f), colour::surface);

    // Wave: three crests, amplitude growing then breaking (a stylised "nami").
    const auto area = disc.reduced(disc.getWidth() * 0.24f);
    juce::Path wave;
    constexpr int points = 64;
    for (int i = 0; i <= points; ++i)
    {
        const float t = static_cast<float>(i) / points;
        const float env = 0.35f + 0.65f * std::sin(t * juce::MathConstants<float>::pi);
        const float y = std::sin(t * juce::MathConstants<float>::twoPi * 1.5f + 0.3f) * env;
        const float px = area.getX() + area.getWidth() * t;
        const float py = area.getCentreY() - y * area.getHeight() * 0.32f;
        i == 0 ? wave.startNewSubPath(px, py) : wave.lineTo(px, py);
    }
    const float w = std::max(1.5f, disc.getWidth() * 0.075f);
    materials::strokeWithGlow(g, wave, colour::accent.interpolatedWith(colour::accent2, 0.5f), 0.0f, w * 3.0f, 0.35f);
    g.setGradientFill(materials::accentGradient(area));
    g.strokePath(wave, juce::PathStrokeType(w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void Logo::draw(juce::Graphics& g, juce::Rectangle<float> b, bool withWordmark)
{
    using namespace theme;
    const float h = b.getHeight();
    drawEmblem(g, b.withWidth(h));
    if (!withWordmark)
        return;

    // Wordmark: lowercase, tight, gradient fill with a soft raised shadow.
    const auto f = font(Face::Title, h * 0.62f).withExtraKerningFactor(-0.02f);
    juce::GlyphArrangement ga;
    ga.addLineOfText(f, "nami", b.getX() + h * 1.05f, b.getCentreY() + h * 0.2f);
    juce::Path text;
    ga.createPath(text);
    juce::DropShadow(colour::shadowDark.withAlpha(0.7f), juce::roundToInt(h * 0.08f) + 1,
                     { juce::roundToInt(h * 0.04f) + 1, juce::roundToInt(h * 0.05f) + 1 })
        .drawForPath(g, text);
    juce::DropShadow(colour::shadowLight, juce::roundToInt(h * 0.08f) + 1,
                     { -(juce::roundToInt(h * 0.03f) + 1), -(juce::roundToInt(h * 0.03f) + 1) })
        .drawForPath(g, text);
    g.setGradientFill(materials::accentGradient(text.getBounds()));
    g.fillPath(text);
}
} // namespace nami::ui
