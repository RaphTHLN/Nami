#include "ui/NamiLookAndFeel.h"
#include "ui/Materials.h"
#include "ui/components/Knob.h"

#include <map>

namespace nami::ui
{
namespace
{
using namespace theme;
constexpr float kTwoPiF = juce::MathConstants<float>::twoPi;

inline float physicalScale(juce::Graphics& g)
{
    return std::max(1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
}

/** Point on a circle, JUCE angle convention (0 = 12 o'clock, clockwise). */
inline juce::Point<float> polar(juce::Point<float> c, float r, float a)
{
    return { c.x + r * std::sin(a), c.y - r * std::cos(a) };
}

/** The machined, concentrically-brushed knob cap. Rotation invariant (the
    highlight is fixed to the light), so it is rendered once per pixel size. */
juce::Image capImage(int px)
{
    static std::map<int, juce::Image> cache;
    if (auto it = cache.find(px); it != cache.end())
        return it->second;

    juce::Image img(juce::Image::ARGB, px, px, true);
    juce::Image::BitmapData data(img, juce::Image::BitmapData::writeOnly);
    const float c = static_cast<float>(px) * 0.5f, R = c - 0.5f;
    const auto base = colour::knobMetal;
    for (int y = 0; y < px; ++y)
        for (int x = 0; x < px; ++x)
        {
            const float dx = static_cast<float>(x) + 0.5f - c, dy = static_cast<float>(y) + 0.5f - c;
            const float rho = std::sqrt(dx * dx + dy * dy);
            if (rho > R + 0.5f)
                continue;
            const float coverage = std::clamp(R + 0.5f - rho, 0.0f, 1.0f);
            const float phi = std::atan2(dx, -dy); // JUCE convention
            const float rel = phi - kLightAngle;
            // Anisotropic reflection of circular grain: two radial lobes on the light axis.
            const float lobes = std::pow(std::abs(std::cos(rel)), 10.0f);
            const float facing = 0.5f + 0.5f * std::cos(rel); // brighter on the lit side
            // Fine concentric lathe rings.
            const auto ring = static_cast<uint32_t>(rho * 1.7f);
            const float lathe = (static_cast<float>((ring * 2654435761u) >> 24) / 255.0f - 0.5f) * 0.06f;
            // Rim: chamfer catches the light top-left, shadowed bottom-right.
            const float rimT = std::clamp((rho - (R - 2.2f)) / 2.2f, 0.0f, 1.0f);
            const float rim = rimT * (0.30f * std::cos(rel));
            const float v = 0.70f + 0.30f * lobes * (0.6f + 0.4f * facing) + 0.10f * (facing - 0.5f) + lathe + rim;
            data.setPixelColour(x, y, base.withMultipliedBrightness(v).withAlpha(coverage));
        }
    if (cache.size() > 32)
        cache.clear();
    cache[px] = img;
    return img;
}
} // namespace

NamiLookAndFeel::NamiLookAndFeel()
{
    setColour(juce::TooltipWindow::backgroundColourId, colour::graphite);
    setColour(juce::TooltipWindow::textColourId, colour::lcdAmber);
    setColour(juce::PopupMenu::backgroundColourId, colour::graphite);
    setColour(juce::PopupMenu::textColourId, colour::silkscreen);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, colour::lcdAmber.withAlpha(0.25f));
    setColour(juce::PopupMenu::highlightedTextColourId, colour::silkscreen);
    setDefaultSansSerifTypeface(theme::font(Face::Label, 12.0f).getTypefacePtr());
}

// ------------------------------------------------------------------------------------
void NamiLookAndFeel::drawKnob(juce::Graphics& g, juce::Rectangle<float> b, float proportion, float scale, bool,
                               bool focused)
{
    const float r = b.getWidth() * 0.5f;
    const auto c = b.getCentre();
    const float angle = -kKnobSweep + proportion * 2.0f * kKnobSweep;

    // 1. Shadow cast on the panel.
    juce::Path body;
    body.addEllipse(b);
    materials::drawDropShadow(g, body, r * 0.16f, 0.55f);

    // 2. Knurled skirt: ridges rotate with the knob, lighting stays put.
    g.setColour(colour::knobSkirt.darker(0.35f));
    g.fillEllipse(b);
    const int ridges = std::clamp(static_cast<int>(r * 1.9f), 28, 72);
    for (int k = 0; k < ridges; ++k)
    {
        const float a = angle + static_cast<float>(k) * kTwoPiF / static_cast<float>(ridges);
        const float lit = std::cos(a - kLightAngle);
        const auto col = colour::knobSkirt.withMultipliedBrightness(0.75f + 0.45f * lit);
        g.setColour(col);
        g.drawLine(juce::Line<float>(polar(c, r * 0.80f, a), polar(c, r - 0.6f, a)), std::max(0.8f, r * 0.055f));
    }
    // Skirt shading: dome-like falloff away from the light.
    juce::ColourGradient skirtShade(juce::Colours::white.withAlpha(0.18f), c.x - r * 0.7f, c.y - r * 0.7f,
                                    juce::Colours::black.withAlpha(0.35f), c.x + r * 0.7f, c.y + r * 0.7f, false);
    g.setGradientFill(skirtShade);
    g.fillEllipse(b);
    g.setColour(juce::Colours::black.withAlpha(0.6f));
    g.drawEllipse(b.reduced(0.3f), 0.8f);

    // 3. Step between skirt and cap.
    const float rc = r * 0.74f;
    g.setColour(juce::Colours::black.withAlpha(0.55f));
    g.fillEllipse(juce::Rectangle<float>(rc * 2.0f + 2.0f, rc * 2.0f + 2.0f).withCentre(c.translated(0.6f, 0.9f)));

    // 4. Machined cap (cached, rotation-invariant).
    const int px = std::max(8, juce::roundToInt(rc * 2.0f * scale));
    g.setOpacity(1.0f);
    g.drawImage(capImage(px), juce::Rectangle<float>(rc * 2.0f, rc * 2.0f).withCentre(c));

    // 5. Engraved indicator: dark groove + lit lower wall.
    const auto p0 = polar(c, rc * 0.22f, angle), p1 = polar(c, rc * 0.93f, angle);
    const float w = std::max(1.4f, r * 0.075f);
    g.setColour(colour::knobIndicator);
    g.drawLine(juce::Line<float>(p0, p1), w);
    g.setColour(juce::Colours::white.withAlpha(0.55f));
    g.drawLine(juce::Line<float>(p0.translated(0.45f, 0.6f), p1.translated(0.45f, 0.6f)), std::max(0.5f, w * 0.3f));

    if (focused)
    {
        g.setColour(colour::lcdAmber.withAlpha(0.8f));
        juce::Path ring;
        ring.addEllipse(b.expanded(2.5f));
        juce::Path dashed;
        const float dashes[] = { 2.0f, 2.0f };
        juce::PathStrokeType(1.0f).createDashedStroke(dashed, ring, dashes, 2);
        g.fillPath(dashed);
    }
}

void NamiLookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float startAngle,
                                       float endAngle, juce::Slider& slider)
{
    const float scale = physicalScale(g);
    auto* knob = dynamic_cast<Knob*>(&slider);
    const auto bounds = knob != nullptr ? knob->getKnobBounds()
                                        : juce::Rectangle<float>(static_cast<float>(x), static_cast<float>(y),
                                                                 static_cast<float>(w), static_cast<float>(h))
                                              .reduced(6.0f);
    const auto c = bounds.getCentre();
    const float r = bounds.getWidth() * 0.5f;
    const bool bipolar = knob != nullptr && knob->isBipolar();
    const float alpha = slider.isEnabled() ? 1.0f : 0.45f;

    // Silkscreen scale: ticks just outside the skirt.
    const int ticks = 11;
    for (int i = 0; i < ticks; ++i)
    {
        const float t = static_cast<float>(i) / static_cast<float>(ticks - 1);
        const float a = startAngle + t * (endAngle - startAngle);
        const bool major = i == 0 || i == ticks - 1 || (bipolar && i == ticks / 2);
        g.setColour((major ? colour::silkscreen : colour::silkscreenDim).withMultipliedAlpha(alpha));
        g.drawLine(juce::Line<float>(polar(c, r + 4.0f, a), polar(c, r + (major ? 8.5f : 7.0f), a)), major ? 1.3f : 1.0f);
    }

    // Modulation rings: depth arc from the knob value, dot at the live value.
    if (knob != nullptr)
    {
        float ringR = r + 2.6f;
        for (const auto& ring : knob->getModRings())
        {
            const float from = pos;
            const float to = std::clamp(pos + ring.amount, 0.0f, 1.0f);
            const float a0 = startAngle + from * (endAngle - startAngle);
            const float a1 = startAngle + to * (endAngle - startAngle);
            juce::Path arc;
            arc.addCentredArc(c.x, c.y, ringR, ringR, 0.0f, std::min(a0, a1), std::max(a0, a1), true);
            materials::strokeWithGlow(g, arc, ring.colour.withMultipliedAlpha(alpha), 2.0f, 4.0f, 0.35f);
            if (ring.live >= 0.0f)
            {
                const auto p = polar(c, ringR, startAngle + std::clamp(ring.live, 0.0f, 1.0f) * (endAngle - startAngle));
                g.setColour(ring.colour.brighter(0.6f));
                g.fillEllipse(juce::Rectangle<float>(4.0f, 4.0f).withCentre(p));
            }
            ringR += 3.2f;
        }
    }

    {
        juce::Graphics::ScopedSaveState s(g);
        if (!slider.isEnabled())
            g.setOpacity(0.6f);
        drawKnob(g, bounds, pos, scale, bipolar, slider.hasKeyboardFocus(false));
    }

    if (knob != nullptr)
    {
        auto labelArea = slider.getLocalBounds().toFloat().removeFromBottom(kKnobLabelHeight);
        materials::drawSilkscreen(g, knob->getLabel(), labelArea, juce::Justification::centred,
                                  colour::silkscreen.withMultipliedAlpha(alpha));
    }
}

// ------------------------------------------------------------------------------------
void NamiLookAndFeel::drawBatSwitch(juce::Graphics& g, juce::Rectangle<float> b, bool on)
{
    const auto c = b.getCentre();
    const float s = std::min(b.getWidth(), b.getHeight());
    const float nutR = s * 0.26f;

    // Hex nut + washer.
    g.setColour(juce::Colours::black.withAlpha(0.45f));
    g.fillEllipse(juce::Rectangle<float>(nutR * 2.5f, nutR * 2.5f).withCentre(c.translated(1.0f, 1.5f)));
    juce::ColourGradient washer(juce::Colour(0xffd9dcdf), c.x - nutR, c.y - nutR, juce::Colour(0xff55585c), c.x + nutR,
                                c.y + nutR, false);
    g.setGradientFill(washer);
    g.fillEllipse(juce::Rectangle<float>(nutR * 2.4f, nutR * 2.4f).withCentre(c));
    juce::Path hex;
    for (int i = 0; i < 6; ++i)
    {
        const auto p = polar(c, nutR * 1.02f, static_cast<float>(i) * kTwoPiF / 6.0f);
        i == 0 ? hex.startNewSubPath(p) : hex.lineTo(p);
    }
    hex.closeSubPath();
    juce::ColourGradient nut(juce::Colour(0xfff2f3f4), c.x - nutR, c.y - nutR, juce::Colour(0xff6c7075), c.x + nutR,
                             c.y + nutR, false);
    g.setGradientFill(nut);
    g.fillPath(hex);
    g.setColour(juce::Colours::black.withAlpha(0.5f));
    g.strokePath(hex, juce::PathStrokeType(0.6f));

    // Bat lever: tapered chrome, pointing up (on) or down (off), slightly foreshortened.
    const float len = s * 0.52f;
    const float dir = on ? -1.0f : 1.0f;
    const juce::Point<float> tip { c.x, c.y + dir * len };
    juce::Path lever;
    const float wBase = s * 0.13f, wTip = s * 0.2f;
    lever.startNewSubPath(c.x - wBase * 0.5f, c.y);
    lever.lineTo(tip.x - wTip * 0.35f, tip.y);
    lever.lineTo(tip.x + wTip * 0.35f, tip.y);
    lever.lineTo(c.x + wBase * 0.5f, c.y);
    lever.closeSubPath();
    materials::drawDropShadow(g, lever, 3.0f, 0.5f);
    juce::ColourGradient chrome(juce::Colour(0xff6a6e73), c.x - wTip * 0.5f, 0.0f, juce::Colour(0xff4a4d51),
                                c.x + wTip * 0.5f, 0.0f, false);
    chrome.addColour(0.32, juce::Colour(0xfff7f8f9));
    chrome.addColour(0.55, juce::Colour(0xffa8acb0));
    g.setGradientFill(chrome);
    g.fillPath(lever);
    const auto ball = juce::Rectangle<float>(wTip, wTip).withCentre(tip);
    juce::ColourGradient ballG(juce::Colours::white, ball.getX() + wTip * 0.3f, ball.getY() + wTip * 0.25f,
                               juce::Colour(0xff55595e), ball.getRight(), ball.getBottom(), true);
    g.setGradientFill(ballG);
    g.fillEllipse(ball);
    g.setColour(juce::Colours::black.withAlpha(0.4f));
    g.drawEllipse(ball, 0.5f);
}

void NamiLookAndFeel::drawToggleButton(juce::Graphics& g, juce::ToggleButton& b, bool, bool)
{
    drawBatSwitch(g, b.getLocalBounds().toFloat(), b.getToggleState());
}

void NamiLookAndFeel::drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour&, bool highlighted,
                                           bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced(1.5f);
    const bool lit = b.getToggleState();
    // Well around the cap.
    g.setColour(juce::Colours::black.withAlpha(0.6f));
    g.fillRoundedRectangle(r.expanded(1.0f), 3.5f);
    if (down)
        r = r.translated(0.4f, 0.6f);
    else
    {
        juce::Path cap;
        cap.addRoundedRectangle(r, 3.0f);
        materials::drawDropShadow(g, cap, 1.5f, 0.5f);
    }
    juce::ColourGradient grad(juce::Colour(0xff4d5054), r.getX(), r.getY(), juce::Colour(0xff26282b), r.getX(),
                              r.getBottom(), false);
    if (highlighted && !down)
        grad.multiplyOpacity(1.0f), grad.addColour(0.0, juce::Colour(0xff5a5e62));
    g.setGradientFill(grad);
    g.fillRoundedRectangle(r, 3.0f);
    g.setColour(juce::Colours::white.withAlpha(down ? 0.05f : 0.18f));
    g.drawLine(r.getX() + 3.0f, r.getY() + 0.7f, r.getRight() - 3.0f, r.getY() + 0.7f, 0.8f);
    if (lit)
    {
        g.setColour(colour::lcdAmber.withAlpha(0.85f));
        g.fillRoundedRectangle(r.removeFromBottom(2.0f).reduced(4.0f, 0.0f), 1.0f);
    }
}

void NamiLookAndFeel::drawButtonText(juce::Graphics& g, juce::TextButton& b, bool, bool down)
{
    auto r = b.getLocalBounds().toFloat();
    if (down)
        r = r.translated(0.4f, 0.6f);
    materials::drawSilkscreen(g, b.getButtonText(), r, juce::Justification::centred,
                              b.isEnabled() ? colour::silkscreen : colour::silkscreenDim);
}

// ------------------------------------------------------------------------------------
juce::Rectangle<int> NamiLookAndFeel::getTooltipBounds(const juce::String& tipText, juce::Point<int> screenPos,
                                                       juce::Rectangle<int> parentArea)
{
    const auto f = theme::font(Face::Mono, 13.0f);
    const int w = juce::roundToInt(juce::GlyphArrangement::getStringWidth(f, tipText)) + 20;
    const int h = 24;
    return juce::Rectangle<int>(screenPos.x > parentArea.getCentreX() ? screenPos.x - (w + 12) : screenPos.x + 24,
                                screenPos.y > parentArea.getCentreY() ? screenPos.y - (h + 6) : screenPos.y + 6, w, h)
        .constrainedWithin(parentArea);
}

void NamiLookAndFeel::drawTooltip(juce::Graphics& g, const juce::String& text, int width, int height)
{
    const auto r = juce::Rectangle<float>(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height));
    g.setColour(colour::lcdBack);
    g.fillRoundedRectangle(r, 3.0f);
    g.setColour(colour::lcdAmber.withAlpha(0.4f));
    g.drawRoundedRectangle(r.reduced(0.5f), 3.0f, 1.0f);
    g.setColour(colour::lcdAmber);
    g.setFont(theme::font(Face::Mono, 13.0f));
    g.drawText(text, r.reduced(8.0f, 0.0f), juce::Justification::centredLeft, true);
}

void NamiLookAndFeel::drawPopupMenuBackground(juce::Graphics& g, int width, int height)
{
    g.fillAll(colour::graphite);
    g.setColour(juce::Colours::white.withAlpha(0.08f));
    g.drawRect(0, 0, width, height);
}

juce::Font NamiLookAndFeel::getPopupMenuFont()
{
    return theme::font(Face::Label, 14.0f);
}
} // namespace nami::ui
