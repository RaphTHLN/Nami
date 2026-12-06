#include "ui/NamiLookAndFeel.h"
#include "ui/Materials.h"
#include "ui/components/Knob.h"

namespace nami::ui
{
namespace
{
using namespace theme;

/** Point on a circle, JUCE angle convention (0 = 12 o'clock, clockwise). */
inline juce::Point<float> polar(juce::Point<float> c, float r, float a)
{
    return { c.x + r * std::sin(a), c.y - r * std::cos(a) };
}

inline float angleFor(float proportion)
{
    return -kKnobSweep + proportion * 2.0f * kKnobSweep;
}
} // namespace

NamiLookAndFeel::NamiLookAndFeel()
{
    setColour(juce::TooltipWindow::backgroundColourId, colour::surface);
    setColour(juce::TooltipWindow::textColourId, colour::textStrong);
    setColour(juce::PopupMenu::backgroundColourId, colour::surface);
    setColour(juce::PopupMenu::textColourId, colour::text);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, colour::accent.withAlpha(0.14f));
    setColour(juce::PopupMenu::highlightedTextColourId, colour::accent);
    setColour(juce::ResizableWindow::backgroundColourId, colour::surface);
    setColour(juce::TextEditor::backgroundColourId, juce::Colours::transparentBlack);
    setColour(juce::TextEditor::textColourId, colour::textStrong);
    setColour(juce::TextEditor::highlightColourId, colour::accent.withAlpha(0.25f));
    setColour(juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    setColour(juce::TextEditor::focusedOutlineColourId, colour::accent.withAlpha(0.6f));
    setColour(juce::CaretComponent::caretColourId, colour::accent);
    setColour(juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    setColour(juce::ScrollBar::thumbColourId, colour::accent.withAlpha(0.45f));
    setColour(juce::AlertWindow::backgroundColourId, colour::surface);
    setColour(juce::AlertWindow::textColourId, colour::textStrong);
    setColour(juce::AlertWindow::outlineColourId, colour::shadowDark);
    setColour(juce::ComboBox::backgroundColourId, colour::surfaceDeep);
    setColour(juce::ComboBox::textColourId, colour::textStrong);
    setColour(juce::ComboBox::outlineColourId, juce::Colours::transparentBlack);
    setColour(juce::ComboBox::arrowColourId, colour::textDim);
    setColour(juce::HyperlinkButton::textColourId, colour::accent);
    setDefaultSansSerifTypeface(theme::font(Face::Label, 12.0f).getTypefacePtr());
}

// ------------------------------------------------------------------------------------
void NamiLookAndFeel::drawKnob(juce::Graphics& g, juce::Rectangle<float> b, float proportion, bool bipolar,
                               bool focused, bool hovered)
{
    const auto c = b.getCentre();
    const float R = b.getWidth() * 0.5f;

    // 1. Inset well (cached: its blurred shadows never change).
    materials::drawCached(g, b, "knobWell", [R](juce::Graphics& ig, juce::Rectangle<float> local) {
        juce::Path well;
        well.addEllipse(local);
        materials::inset(ig, well, std::max(2.5f, R * 0.12f));
    });

    // 2. Track + glowing value arc inside the well.
    const float arcR = R * 0.84f;
    const float arcW = std::max(2.0f, R * 0.11f);
    juce::Path track;
    track.addCentredArc(c.x, c.y, arcR, arcR, 0.0f, -kKnobSweep, kKnobSweep, true);
    g.setColour(colour::shadowDark.withAlpha(0.28f));
    g.strokePath(track, juce::PathStrokeType(arcW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float from = bipolar ? 0.0f : -kKnobSweep;
    const float to = angleFor(proportion);
    if (std::abs(to - from) > 0.01f)
    {
        juce::Path value;
        value.addCentredArc(c.x, c.y, arcR, arcR, 0.0f, std::min(from, to), std::max(from, to), true);
        materials::strokeWithGlow(g, value, colour::accent.interpolatedWith(colour::accent2, 0.4f), 0.0f,
                                  arcW * 2.2f, hovered ? 0.55f : 0.40f);
        g.setGradientFill(materials::accentGradient(b));
        g.strokePath(value, juce::PathStrokeType(arcW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // 3. Raised dome.
    const float domeR = R * 0.62f;
    const float domeElev = std::max(2.5f, R * 0.13f);
    const float pad = domeElev * 3.0f;
    const auto domeArea = juce::Rectangle<float>(domeR * 2.0f, domeR * 2.0f).withCentre(c).expanded(pad);
    materials::drawCached(g, domeArea, "knobDome", [domeElev, pad](juce::Graphics& ig, juce::Rectangle<float> local) {
        juce::Path dome;
        dome.addEllipse(local.reduced(pad));
        materials::raised(ig, dome, domeElev, true);
    });

    // 4. Indicator: small glowing accent dot near the dome's rim.
    const auto dot = polar(c, domeR * 0.68f, to);
    const float dotD = std::max(3.0f, R * 0.14f);
    g.setColour(colour::accent.withAlpha(0.25f));
    g.fillEllipse(juce::Rectangle<float>(dotD * 2.2f, dotD * 2.2f).withCentre(dot));
    g.setGradientFill(materials::accentGradient(juce::Rectangle<float>(dotD, dotD).withCentre(dot)));
    g.fillEllipse(juce::Rectangle<float>(dotD, dotD).withCentre(dot));

    if (focused)
    {
        juce::Path ring;
        ring.addEllipse(b.expanded(2.0f));
        juce::Path dashed;
        const float dashes[] = { 3.0f, 3.0f };
        juce::PathStrokeType(1.2f).createDashedStroke(dashed, ring, dashes, 2);
        g.setColour(colour::accent.withAlpha(0.8f));
        g.fillPath(dashed);
    }
}

void NamiLookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float startAngle,
                                       float endAngle, juce::Slider& slider)
{
    auto* knob = dynamic_cast<Knob*>(&slider);
    const auto bounds = knob != nullptr ? knob->getKnobBounds()
                                        : juce::Rectangle<float>(static_cast<float>(x), static_cast<float>(y),
                                                                 static_cast<float>(w), static_cast<float>(h))
                                              .reduced(8.0f);
    const auto c = bounds.getCentre();
    const float r = bounds.getWidth() * 0.5f;
    const bool bipolar = knob != nullptr && knob->isBipolar();

    juce::Graphics::ScopedSaveState state(g);
    if (!slider.isEnabled())
        g.setOpacity(0.4f);

    drawKnob(g, bounds, pos, bipolar, slider.hasKeyboardFocus(false), slider.isMouseOverOrDragging());

    // Modulation rings outside the well: depth arc from the knob value, dot at the live value.
    if (knob != nullptr)
    {
        float ringR = r + 3.5f;
        for (const auto& ring : knob->getModRings())
        {
            const float to = std::clamp(pos + ring.amount, 0.0f, 1.0f);
            const float a0 = startAngle + pos * (endAngle - startAngle);
            const float a1 = startAngle + to * (endAngle - startAngle);
            juce::Path arc;
            arc.addCentredArc(c.x, c.y, ringR, ringR, 0.0f, std::min(a0, a1), std::max(a0, a1), true);
            materials::strokeWithGlow(g, arc, ring.colour, 2.0f, 5.0f, 0.35f);
            if (ring.live >= 0.0f)
            {
                const auto p = polar(c, ringR, startAngle + std::clamp(ring.live, 0.0f, 1.0f) * (endAngle - startAngle));
                g.setColour(colour::shadowLight);
                g.fillEllipse(juce::Rectangle<float>(6.0f, 6.0f).withCentre(p));
                g.setColour(ring.colour);
                g.fillEllipse(juce::Rectangle<float>(4.0f, 4.0f).withCentre(p));
            }
            ringR += 3.4f;
        }

        if (knob->isDropHighlighted())
        {
            juce::Path target;
            target.addEllipse(bounds.expanded(5.0f));
            materials::strokeWithGlow(g, target, colour::accent2, 2.0f, 8.0f, 0.5f);
        }

        auto labelArea = slider.getLocalBounds().toFloat().removeFromBottom(kKnobLabelHeight);
        materials::drawText(g, knob->getLabel(), labelArea, juce::Justification::centred, colour::text);
    }
}

// ------------------------------------------------------------------------------------
void NamiLookAndFeel::drawPowerSwitch(juce::Graphics& g, juce::Rectangle<float> b, bool on, bool hovered)
{
    const float d = std::min(b.getWidth(), b.getHeight()) - 10.0f;
    const auto r = juce::Rectangle<float>(d, d).withCentre(b.getCentre());
    juce::Path circle;
    circle.addEllipse(r);
    if (on)
        materials::inset(g, circle, 3.0f, colour::surface);
    else
        materials::raised(g, circle, kElevationSmall, true);

    const auto iconColour = on ? colour::on : (hovered ? colour::text : colour::textDim);
    if (on)
    {
        g.setColour(colour::on.withAlpha(0.18f));
        g.fillEllipse(r.reduced(d * 0.18f));
    }
    materials::drawPowerIcon(g, r.getCentre().translated(0.0f, d * 0.04f), d * 0.42f, iconColour,
                             std::max(1.4f, d * 0.07f));
}

void NamiLookAndFeel::drawToggleButton(juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool)
{
    drawPowerSwitch(g, b.getLocalBounds().toFloat(), b.getToggleState(), highlighted);
}

void NamiLookAndFeel::drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour&, bool highlighted,
                                           bool down)
{
    const auto r = b.getLocalBounds().toFloat().reduced(5.0f);
    juce::Path pill;
    pill.addRoundedRectangle(r, std::min(r.getHeight() * 0.5f, 12.0f));
    if (down || b.getToggleState())
        materials::inset(g, pill, 2.5f, colour::surface);
    else
        materials::raised(g, pill, highlighted ? kElevationSmall + 1.0f : kElevationSmall, true);
}

void NamiLookAndFeel::drawButtonText(juce::Graphics& g, juce::TextButton& b, bool highlighted, bool down)
{
    auto r = b.getLocalBounds().toFloat();
    if (down)
        r = r.translated(0.3f, 0.5f);
    const auto col = !b.isEnabled() ? colour::textDim : (highlighted || b.getToggleState() ? colour::accent : colour::text);
    materials::drawText(g, b.getButtonText(), r, juce::Justification::centred, col, Face::Title, 12.0f, false);
}

// ------------------------------------------------------------------------------------
juce::Rectangle<int> NamiLookAndFeel::getTooltipBounds(const juce::String& tipText, juce::Point<int> screenPos,
                                                       juce::Rectangle<int> parentArea)
{
    const auto f = theme::font(Face::Label, 13.0f);
    const int w = juce::roundToInt(juce::GlyphArrangement::getStringWidth(f, tipText)) + 28;
    const int h = 30;
    return juce::Rectangle<int>(screenPos.x > parentArea.getCentreX() ? screenPos.x - (w + 12) : screenPos.x + 24,
                                screenPos.y > parentArea.getCentreY() ? screenPos.y - (h + 6) : screenPos.y + 6, w, h)
        .constrainedWithin(parentArea);
}

void NamiLookAndFeel::drawTooltip(juce::Graphics& g, const juce::String& text, int width, int height)
{
    const auto r = juce::Rectangle<float>(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height));
    g.setColour(colour::surface);
    g.fillRoundedRectangle(r, 8.0f);
    g.setColour(colour::shadowDark.withAlpha(0.6f));
    g.drawRoundedRectangle(r.reduced(0.5f), 8.0f, 1.0f);
    g.setColour(colour::accent);
    g.fillRoundedRectangle(r.withWidth(3.0f).reduced(0.0f, 7.0f).translated(6.0f, 0.0f), 1.5f);
    materials::drawText(g, text, r.withTrimmedLeft(16.0f), juce::Justification::centredLeft, colour::textStrong,
                        Face::Label, 13.0f, false);
}

void NamiLookAndFeel::fillTextEditorBackground(juce::Graphics& g, int width, int height, juce::TextEditor&)
{
    const auto r = juce::Rectangle<float>(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height)).reduced(2.0f);
    juce::Path pill;
    pill.addRoundedRectangle(r, std::min(r.getHeight() * 0.5f, 12.0f));
    materials::inset(g, pill, 2.5f);
}

void NamiLookAndFeel::drawTextEditorOutline(juce::Graphics& g, int width, int height, juce::TextEditor& editor)
{
    if (!editor.hasKeyboardFocus(true))
        return;
    const auto r = juce::Rectangle<float>(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height)).reduced(2.0f);
    g.setColour(colour::accent.withAlpha(0.6f));
    g.drawRoundedRectangle(r, std::min(r.getHeight() * 0.5f, 12.0f), 1.2f);
}

void NamiLookAndFeel::drawScrollbar(juce::Graphics& g, juce::ScrollBar&, int x, int y, int width, int height, bool vertical,
                                    int thumbStart, int thumbSize, bool over, bool down)
{
    auto thumb = vertical ? juce::Rectangle<int>(x, thumbStart, width, thumbSize) : juce::Rectangle<int>(thumbStart, y, thumbSize, height);
    g.setColour(colour::accent.withAlpha(down ? 0.7f : (over ? 0.55f : 0.35f)));
    g.fillRoundedRectangle(thumb.toFloat().reduced(1.5f), 3.0f);
}

void NamiLookAndFeel::drawPopupMenuBackground(juce::Graphics& g, int width, int height)
{
    g.fillAll(colour::surface);
    g.setColour(colour::shadowDark.withAlpha(0.5f));
    g.drawRect(0, 0, width, height);
}

juce::Font NamiLookAndFeel::getPopupMenuFont()
{
    return theme::font(Face::Label, 14.0f);
}
} // namespace nami::ui
