#include <map>
#include "ui/Materials.h"

namespace nami::ui::materials
{
namespace
{
using namespace theme;

void shadow(juce::Graphics& g, const juce::Path& p, juce::Colour c, float radius, juce::Point<float> offset)
{
    juce::DropShadow(c, std::max(1, juce::roundToInt(radius)),
                     { juce::roundToInt(offset.x), juce::roundToInt(offset.y) })
        .drawForPath(g, p);
}
} // namespace

void drawBackdrop(juce::Graphics& g, juce::Rectangle<float> area)
{
    g.setColour(colour::surface);
    g.fillRect(area);
    // Two huge, barely-there discs (like light falling on a moulded wall).
    const float w = area.getWidth(), h = area.getHeight();
    g.setColour(colour::shadowLight.withAlpha(0.22f));
    g.fillEllipse(area.getX() - w * 0.25f, area.getY() - h * 0.9f, w * 0.75f, h * 1.6f);
    g.setColour(colour::shadowDark.withAlpha(0.08f));
    g.fillEllipse(area.getX() + w * 0.55f, area.getY() + h * 0.45f, w * 0.8f, h * 1.2f);
}

void raised(juce::Graphics& g, const juce::Path& shape, float elev, bool convex, juce::Colour fill)
{
    const float d = elev * 0.6f;
    shadow(g, shape, colour::shadowDark.withAlpha(0.75f), elev * 2.0f, { d, d });
    shadow(g, shape, colour::shadowLight.withAlpha(0.95f), elev * 2.0f, { -d, -d });

    const auto b = shape.getBounds();
    if (convex)
    {
        juce::ColourGradient dome(fill.brighter(0.06f), b.getX(), b.getY(), fill.darker(0.06f), b.getRight(),
                                  b.getBottom(), false);
        g.setGradientFill(dome);
    }
    else
    {
        juce::ColourGradient sheen(fill.brighter(0.025f), b.getX(), b.getY(), fill.darker(0.015f), b.getRight(),
                                   b.getBottom(), false);
        g.setGradientFill(sheen);
    }
    g.fillPath(shape);
    // Crisp rim: a hair of light on the lit edge.
    g.setColour(colour::shadowLight.withAlpha(0.6f));
    g.strokePath(shape, juce::PathStrokeType(0.8f));
}

void inset(juce::Graphics& g, const juce::Path& shape, float depth, juce::Colour floor)
{
    g.setColour(floor);
    g.fillPath(shape);

    juce::Graphics::ScopedSaveState s(g);
    g.reduceClipRegion(shape);
    // Shadow cast by "the rest of the surface" onto the floor of the well.
    juce::Path frame;
    frame.addRectangle(shape.getBounds().expanded(depth * 4.0f));
    frame.addPath(shape);
    frame.setUsingNonZeroWinding(false);
    const float d = depth * 0.6f;
    shadow(g, frame, colour::shadowDark.withAlpha(0.85f), depth * 1.8f, { d, d });
    shadow(g, frame, colour::shadowLight.withAlpha(0.95f), depth * 1.8f, { -d, -d });
}

void drawText(juce::Graphics& g, const juce::String& text, juce::Rectangle<float> area, juce::Justification just,
              juce::Colour colour, Face face, float size, bool caps)
{
    juce::AttributedString s;
    s.setJustification(just);
    s.setWordWrap(juce::AttributedString::none);
    auto f = theme::font(face, size);
    if (caps)
        f = f.withExtraKerningFactor(kLabelTracking);
    s.append(caps ? text.toUpperCase() : text, f, colour);
    juce::TextLayout layout;
    layout.createLayout(s, area.getWidth());
    const float h = layout.getHeight();
    auto box = area;
    if (just.testFlags(juce::Justification::verticallyCentred))
        box = box.withSizeKeepingCentre(area.getWidth(), h);
    else if (just.testFlags(juce::Justification::bottom))
        box = box.removeFromBottom(h);
    else
        box = box.removeFromTop(h);
    layout.draw(g, box);
}

void strokeWithGlow(juce::Graphics& g, const juce::Path& p, juce::Colour c, float coreWidth, float glowWidth,
                    float glowAlpha)
{
    constexpr int steps = 5;
    for (int i = steps; i >= 1; --i)
    {
        const float t = static_cast<float>(i) / steps;
        g.setColour(c.withAlpha(glowAlpha * (1.0f - t) * (1.0f - t) + 0.015f));
        g.strokePath(p, juce::PathStrokeType(coreWidth + glowWidth * t, juce::PathStrokeType::curved,
                                             juce::PathStrokeType::rounded));
    }
    g.setColour(c);
    g.strokePath(p, juce::PathStrokeType(coreWidth, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

juce::ColourGradient accentGradient(juce::Rectangle<float> a)
{
    return juce::ColourGradient(colour::accent, a.getX(), a.getBottom(), colour::accent2, a.getRight(), a.getY(), false);
}

void drawCached(juce::Graphics& g, juce::Rectangle<float> area, const juce::String& key,
                const std::function<void(juce::Graphics&, juce::Rectangle<float>)>& painter)
{
    if (area.isEmpty())
        return;
    const float scale = std::max(0.25f, g.getInternalContext().getPhysicalPixelScaleFactor());
    const auto fullKey = key + "|" + juce::String(area.getWidth(), 2) + "x" + juce::String(area.getHeight(), 2) + "@"
                         + juce::String(scale, 3);
    const juce::SharedResourcePointer<SharedUiResources> res;
    auto& cache = res->imageCache;
    auto it = cache.find(fullKey);
    if (it == cache.end())
    {
        if (cache.size() > 512)
            cache.clear(); // bounded: sizes only change on resize / zoom
        juce::Image img(juce::Image::ARGB, std::max(1, juce::roundToInt(std::ceil(area.getWidth() * scale))),
                        std::max(1, juce::roundToInt(std::ceil(area.getHeight() * scale))), true);
        {
            juce::Graphics ig(img);
            ig.addTransform(juce::AffineTransform::scale(scale));
            painter(ig, { 0.0f, 0.0f, area.getWidth(), area.getHeight() });
        }
        it = cache.emplace(fullKey, std::move(img)).first;
    }
    juce::Graphics::ScopedSaveState state(g);
    g.setOpacity(1.0f);
    g.drawImageTransformed(it->second, juce::AffineTransform::scale(1.0f / scale).translated(area.getX(), area.getY()));
}

void insetRounded(juce::Graphics& g, juce::Rectangle<float> r, float radius, float depth, juce::Colour floor)
{
    const float corner = std::min(radius, r.getHeight() * 0.5f);
    drawCached(g, r, "inset|" + juce::String(corner, 2) + "|" + juce::String(depth, 2) + "|" + floor.toString(),
               [&](juce::Graphics& ig, juce::Rectangle<float> local) {
                   juce::Path p;
                   p.addRoundedRectangle(local, corner);
                   inset(ig, p, depth, floor);
               });
}

void drawPowerIcon(juce::Graphics& g, juce::Point<float> c, float size, juce::Colour col, float stroke)
{
    const float r = size * 0.5f;
    juce::Path arc;
    arc.addCentredArc(c.x, c.y, r, r, 0.0f, 0.65f, juce::MathConstants<float>::twoPi - 0.65f, true);
    arc.startNewSubPath(c.x, c.y - r * 1.15f);
    arc.lineTo(c.x, c.y - r * 0.15f);
    g.setColour(col);
    g.strokePath(arc, juce::PathStrokeType(stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}
} // namespace nami::ui::materials
