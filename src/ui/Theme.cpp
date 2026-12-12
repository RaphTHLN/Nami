#include "ui/Theme.h"

namespace nami::ui::theme
{
bool isValueText(const juce::String& text)
{
    const auto t = text.trim();
    if (t.isEmpty())
        return false;
    // A number, possibly signed, with or without its unit ("1/8 T", "+12 st", "100 %").
    auto first = t.getCharPointer();
    if (*first == '+' || *first == '-' || *first == 0x2212)
        ++first;
    if (juce::CharacterFunctions::isDigit(*first))
        return true;
    for (auto c : t)
        if (juce::CharacterFunctions::isLetter(c))
            return false;
    return true;
}

void drawText(juce::Graphics& g, const juce::Component& c, const juce::String& text, juce::Rectangle<float> area,
              juce::Justification just, juce::Colour colour, const kotoba::TextStyle& style)
{
    g.setColour(colour);
    g.setFont(kotoba::fontFor(c, style));
    g.drawFittedText(kotoba::applyCase(text, style), area.toNearestInt(), just, 1, 0.85f);
}

float textWidth(const juce::Component& c, const juce::String& text, const kotoba::TextStyle& style)
{
    return juce::GlyphArrangement::getStringWidth(kotoba::fontFor(c, style), kotoba::applyCase(text, style));
}

void drawCaption(juce::Graphics& g, const juce::Component& c, juce::Rectangle<float> area, const juce::String& text)
{
    drawText(g, c, text, area, juce::Justification::centredLeft, kotoba::paletteFor(c).textMuted, kotoba::type::caption);
}

juce::String shortSourceName(ModSource s)
{
    const int i = static_cast<int>(s);
    if (s >= ModSource::Env1 && s <= ModSource::Env4)
        return "E" + juce::String(i - static_cast<int>(ModSource::Env1) + 1);
    if (s >= ModSource::Lfo1 && s <= ModSource::Lfo4)
        return "L" + juce::String(i - static_cast<int>(ModSource::Lfo1) + 1);
    if (s >= ModSource::Macro1 && s <= ModSource::Macro4)
        return "M" + juce::String(i - static_cast<int>(ModSource::Macro1) + 1);
    switch (s)
    {
    case ModSource::Velocity: return "VEL";
    case ModSource::Note: return "KEY";
    case ModSource::Aftertouch: return "AT";
    case ModSource::ModWheel: return "MW";
    case ModSource::PitchBend: return "PB";
    case ModSource::Random: return "RND";
    case ModSource::Slide: return "SLD";
    default: return {};
    }
}

void drawIcon(juce::Graphics& g, Icon icon, juce::Rectangle<float> area, juce::Colour colour)
{
    const auto c = area.getCentre();
    const float s = std::min(area.getWidth(), area.getHeight());
    const juce::PathStrokeType stroke(1.5f, juce::PathStrokeType::mitered, juce::PathStrokeType::square);
    g.setColour(colour);
    juce::Path p;
    switch (icon)
    {
    case Icon::ChevronLeft:
    case Icon::ChevronRight:
    {
        const float d = icon == Icon::ChevronLeft ? -1.0f : 1.0f;
        const float a = std::min(4.0f, s * 0.22f);
        p.startNewSubPath(c.x - d * a * 0.5f, c.y - a);
        p.lineTo(c.x + d * a * 0.5f, c.y);
        p.lineTo(c.x - d * a * 0.5f, c.y + a);
        g.strokePath(p, stroke);
        break;
    }
    case Icon::ChevronDown:
    {
        const float a = std::min(4.0f, s * 0.22f);
        p.startNewSubPath(c.x - a, c.y - a * 0.5f);
        p.lineTo(c.x, c.y + a * 0.5f);
        p.lineTo(c.x + a, c.y - a * 0.5f);
        g.strokePath(p, stroke);
        break;
    }
    case Icon::Close:
    {
        const float a = std::min(4.5f, s * 0.25f);
        p.startNewSubPath(c.x - a, c.y - a);
        p.lineTo(c.x + a, c.y + a);
        p.startNewSubPath(c.x + a, c.y - a);
        p.lineTo(c.x - a, c.y + a);
        g.strokePath(p, stroke);
        break;
    }
    case Icon::Star:
    case Icon::StarFilled:
    {
        const float r = std::min(7.0f, s * 0.36f);
        p.addStar(c.translated(0.0f, r * 0.08f), 5, r * 0.45f, r, 0.0f);
        if (icon == Icon::StarFilled)
            g.fillPath(p);
        g.strokePath(p, juce::PathStrokeType(1.2f, juce::PathStrokeType::mitered));
        break;
    }
    case Icon::Info:
    {
        const float h = std::min(12.0f, s * 0.6f);
        g.fillRect(juce::Rectangle<float>(2.0f, 2.0f).withCentre({ c.x, c.y - h * 0.5f }));
        g.fillRect(juce::Rectangle<float>(c.x - 1.0f, c.y - h * 0.2f, 2.0f, h * 0.7f));
        break;
    }
    case Icon::Move:
    {
        // Four-way arrow: "drag me".
        const float a = std::min(7.0f, s * 0.34f), t = 2.5f;
        p.startNewSubPath(c.x - a, c.y);
        p.lineTo(c.x + a, c.y);
        p.startNewSubPath(c.x, c.y - a);
        p.lineTo(c.x, c.y + a);
        for (const auto dir : { juce::Point<float>(1, 0), juce::Point<float>(-1, 0), juce::Point<float>(0, 1),
                                juce::Point<float>(0, -1) })
        {
            const auto tip = c + dir * a;
            const juce::Point<float> side { dir.y, dir.x };
            p.startNewSubPath(tip - dir * t + side * t);
            p.lineTo(tip);
            p.lineTo(tip - dir * t - side * t);
        }
        g.strokePath(p, juce::PathStrokeType(1.3f, juce::PathStrokeType::mitered, juce::PathStrokeType::square));
        break;
    }
    }
}
} // namespace nami::ui::theme
