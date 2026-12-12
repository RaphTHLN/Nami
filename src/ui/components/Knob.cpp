#include "ui/components/Knob.h"

namespace nami::ui
{
namespace
{
constexpr float kTopMargin = 5.0f;  ///< room for the modulation rings above the knob
constexpr float kTextGap = 4.0f;    ///< knob -> name
constexpr float kValueHeight = 14.0f;
constexpr float kRingGap = 3.0f, kRingStep = 2.5f, kRingWidth = 1.5f;
} // namespace

Knob::Knob(const juce::String& labelText, Size s, bool isBipolar) : label(labelText), size(s), bipolar(isBipolar)
{
    setSliderStyle(juce::Slider::RotaryVerticalDrag);
    setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    setRotaryParameters(-theme::kKnobSweep, theme::kKnobSweep, true);
    kotoba::setBipolar(*this, isBipolar);
    setWantsKeyboardFocus(true);
    setScrollWheelEnabled(true);
    setTitle(labelText);
}

float Knob::knobDiameter() const noexcept
{
    switch (size)
    {
    case Size::Large: return static_cast<float>(kotoba::size::knobLg);
    case Size::Medium: return static_cast<float>(kotoba::size::knobMd);
    default: return static_cast<float>(kotoba::size::knobSm);
    }
}

const kotoba::TextStyle& Knob::labelStyle() const noexcept
{
    // Small knobs sit in dense rows (tune, unison, EQ): their names use the caption size.
    return size == Size::Small ? kotoba::type::caption : kotoba::type::label;
}

int Knob::getIdealHeight() const
{
    return juce::roundToInt(kTopMargin + knobDiameter() + kTextGap + labelStyle().size + 3.0f + kValueHeight);
}

juce::Rectangle<float> Knob::getKnobBounds() const
{
    auto b = getLocalBounds().toFloat();
    if (layout == Layout::Inline)
    {
        const float d = std::min(knobDiameter(), b.getHeight() - 2.0f);
        return b.removeFromLeft(d + 4.0f).withSizeKeepingCentre(d, d);
    }
    const float textH = kTextGap + labelStyle().size + 3.0f + kValueHeight;
    const float d = std::max(12.0f, std::min({ knobDiameter(), b.getWidth() - 6.0f, b.getHeight() - textH - kTopMargin }));
    return { b.getCentreX() - d * 0.5f, b.getY() + kTopMargin, d, d };
}

juce::String Knob::getValueText() const
{
    // juce::Slider::getTextFromValue() is not const.
    return formatter ? formatter(getValue()) : const_cast<Knob*>(this)->getTextFromValue(getValue());
}

void Knob::setModRings(std::vector<ModRing> rings)
{
    if (rings.size() == modRings.size())
    {
        bool same = true;
        for (size_t i = 0; i < rings.size() && same; ++i)
            same = rings[i].source == modRings[i].source && std::abs(rings[i].amount - modRings[i].amount) < 1e-4f
                   && std::abs(rings[i].live - modRings[i].live) < 1e-3f;
        if (same)
            return;
    }
    modRings = std::move(rings);
    repaint();
}

juce::String Knob::getTooltip()
{
    auto text = getValueText();
    if (unit.isNotEmpty() && !text.containsIgnoreCase(unit))
        text << " " << unit;
    text = label + ": " + text;
    const auto names = juce::StringArray::fromTokens(kModSourceNames, "|", "");
    for (const auto& ring : modRings)
        text << "  |  " << names[static_cast<int>(ring.source)] << " " << (ring.amount >= 0.0f ? "+" : "")
             << juce::roundToInt(ring.amount * 100.0f) << " %";
    return text;
}

void Knob::paintRings(juce::Graphics& g, juce::Rectangle<float> body, float pos, float startAngle, float endAngle) const
{
    const auto& p = kotoba::paletteFor(*this);
    const auto c = body.getCentre();
    float ringR = body.getWidth() * 0.5f + kRingGap;
    int index = 0;
    for (const auto& ring : modRings)
    {
        const float to = std::clamp(pos + ring.amount, 0.0f, 1.0f);
        const float a0 = startAngle + pos * (endAngle - startAngle);
        const float a1 = startAngle + to * (endAngle - startAngle);
        juce::Path arc;
        arc.addCentredArc(c.x, c.y, ringR, ringR, 0.0f, std::min(a0, a1), std::max(a0, a1), true);
        const juce::PathStrokeType stroke(kRingWidth, juce::PathStrokeType::mitered, juce::PathStrokeType::butt);
        g.setColour(isEnabled() ? p.value : p.textMuted);
        if (index == 0)
        {
            g.strokePath(arc, stroke);
        }
        else
        {
            // Second and third routings: dashed, then dotted.
            const float dashes[] = { index == 1 ? 3.0f : 1.0f, 2.0f };
            juce::Path dashed;
            stroke.createDashedStroke(dashed, arc, dashes, 2);
            g.fillPath(dashed);
        }
        if (ring.live >= 0.0f)
        {
            const auto at = c.getPointOnCircumference(ringR, startAngle + std::clamp(ring.live, 0.0f, 1.0f) * (endAngle - startAngle));
            const auto marker = juce::Rectangle<float>(4.0f, 4.0f).withCentre(at);
            g.setColour(p.bg);
            g.fillRect(marker.expanded(1.0f));
            g.setColour(p.value);
            g.fillRect(marker);
        }
        ringR += kRingStep;
        ++index;
    }
}

void Knob::paint(juce::Graphics& g)
{
    const auto& p = kotoba::paletteFor(*this);
    const auto range = getRotaryParameters();
    const auto pos = static_cast<float>(valueToProportionOfLength(getValue()));
    const auto body = getKnobBounds();

    getLookAndFeel().drawRotarySlider(g, juce::roundToInt(body.getX()), juce::roundToInt(body.getY()),
                                      juce::roundToInt(body.getWidth()), juce::roundToInt(body.getHeight()), pos,
                                      range.startAngleRadians, range.endAngleRadians, *this);
    paintRings(g, body, pos, range.startAngleRadians, range.endAngleRadians);

    if (dropHighlight)
    {
        // Drop target: an ink square around the knob, like a keyboard focus ring.
        const float r = body.getWidth() * 0.5f + kRingGap + 2.0f * kRingStep + 2.0f;
        g.setColour(p.text);
        g.drawRect(juce::Rectangle<float>(r * 2.0f, r * 2.0f).withCentre(body.getCentre()), 1.0f);
    }

    const auto labelColour = isEnabled() ? p.text : p.textMuted;
    if (layout == Layout::Inline)
    {
        auto text = getLocalBounds().toFloat().withTrimmedLeft(body.getRight() + kotoba::space::sm);
        const float h = labelStyle().size + 3.0f + kValueHeight;
        text = text.withSizeKeepingCentre(text.getWidth(), h);
        theme::drawText(g, *this, label, text.removeFromTop(labelStyle().size + 3.0f), juce::Justification::centredLeft,
                        labelColour, kotoba::type::caption);
        theme::drawText(g, *this, getValueText(), text, juce::Justification::centredLeft, p.textMuted,
                        kotoba::type::valueSm);
        return;
    }

    // 3 px kept clear on each side, so neighbouring labels and values never touch.
    auto text = getLocalBounds().toFloat().withTop(body.getBottom() + kTextGap).reduced(3.0f, 0.0f);
    theme::drawText(g, *this, label, text.removeFromTop(labelStyle().size + 3.0f), juce::Justification::centred,
                    labelColour, labelStyle());
    // Narrow columns (EQ, unison): "6.00 kHz" becomes "6.00kHz" rather than being cut.
    auto value = getValueText();
    if (theme::textWidth(*this, value, kotoba::type::valueSm) > text.getWidth() - 2.0f)
        value = value.replace(" ", "");
    theme::drawText(g, *this, value, text.removeFromTop(kValueHeight), juce::Justification::centred, p.textMuted,
                    kotoba::type::valueSm);
}

ModSource Knob::sourceFromDescription(const juce::var& description)
{
    const auto text = description.toString();
    if (!text.startsWith("modsrc:"))
        return ModSource::None;
    const int index = text.fromFirstOccurrenceOf(":", false, false).getIntValue();
    return index > 0 && index < kNumModSources ? static_cast<ModSource>(index) : ModSource::None;
}

bool Knob::isInterestedInDragSource(const SourceDetails& d)
{
    return onModSourceDropped != nullptr && isEnabled() && sourceFromDescription(d.description) != ModSource::None;
}

void Knob::itemDragEnter(const SourceDetails&)
{
    dropHighlight = true;
    repaint();
}

void Knob::itemDragExit(const SourceDetails&)
{
    dropHighlight = false;
    repaint();
}

void Knob::itemDropped(const SourceDetails& d)
{
    dropHighlight = false;
    repaint();
    if (const auto src = sourceFromDescription(d.description); src != ModSource::None && onModSourceDropped)
        onModSourceDropped(src);
}

void Knob::mouseDown(const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        if (onContextMenu)
            onContextMenu();
        return;
    }
    lastDragY = e.position.y;
    dragProportion = static_cast<float>(valueToProportionOfLength(getValue()));
    juce::Slider::mouseDown(e); // starts the host gesture (attachment listens for drag start)
}

void Knob::mouseDrag(const juce::MouseEvent& e)
{
    if (!isEnabled() || e.mods.isPopupMenu())
        return;
    const float dy = lastDragY - e.position.y;
    lastDragY = e.position.y;
    const float pixels = kDragPixels * (e.mods.isShiftDown() ? kFineFactor : 1.0f);
    dragProportion = std::clamp(dragProportion + dy / pixels, 0.0f, 1.0f);
    setValue(proportionOfLengthToValue(dragProportion), juce::sendNotificationSync);
}

void Knob::mouseUp(const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
        return;
    juce::Slider::mouseUp(e); // ends the gesture
}

void Knob::mouseDoubleClick(const juce::MouseEvent&)
{
    if (!isEnabled())
        return;
    setValue(proportionOfLengthToValue(defaultProportion), juce::sendNotificationSync);
}

void Knob::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (!isEnabled())
        return;
    const float dir = w.isReversed ? -1.0f : 1.0f;
    const float delta = (std::abs(w.deltaY) > std::abs(w.deltaX) ? w.deltaY : -w.deltaX) * dir;
    nudge(delta * (e.mods.isShiftDown() ? 0.02f : 0.12f));
}

bool Knob::keyPressed(const juce::KeyPress& k)
{
    const bool fine = k.getModifiers().isShiftDown();
    const float step = fine ? 0.002f : 0.01f;
    const auto code = k.getKeyCode();
    if (code == juce::KeyPress::upKey || code == juce::KeyPress::rightKey)
        nudge(step);
    else if (code == juce::KeyPress::downKey || code == juce::KeyPress::leftKey)
        nudge(-step);
    else if (code == juce::KeyPress::pageUpKey)
        nudge(0.1f);
    else if (code == juce::KeyPress::pageDownKey)
        nudge(-0.1f);
    else if (code == juce::KeyPress::homeKey)
        setValue(proportionOfLengthToValue(defaultProportion), juce::sendNotificationSync);
    else
        return false;
    return true;
}

void Knob::nudge(float delta)
{
    const auto p = std::clamp(static_cast<float>(valueToProportionOfLength(getValue())) + delta, 0.0f, 1.0f);
    // Integer / choice parameters: make sure a small move still reaches the next step.
    auto v = proportionOfLengthToValue(p);
    const auto interval = getInterval();
    if (interval > 0.0)
    {
        const auto current = getValue();
        v = current + std::round((v - current) / interval) * interval;
        if (v == current && std::abs(delta) > 0.004f)
            v = current + (delta > 0 ? interval : -interval);
    }
    setValue(v, juce::sendNotificationSync);
}
} // namespace nami::ui
