#include "ui/components/Knob.h"

namespace nami::ui
{
Knob::Knob(const juce::String& labelText, Size s, bool isBipolar) : label(labelText), size(s), bipolar(isBipolar)
{
    setSliderStyle(juce::Slider::RotaryVerticalDrag);
    setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    setRotaryParameters(-theme::kKnobSweep, theme::kKnobSweep, true);
    setWantsKeyboardFocus(true);
    setScrollWheelEnabled(true);
    setTitle(labelText);
}

float Knob::knobDiameter() const noexcept
{
    switch (size)
    {
    case Size::Large: return theme::kKnobLarge;
    case Size::Medium: return theme::kKnobMedium;
    default: return theme::kKnobSmall;
    }
}

juce::Rectangle<float> Knob::getKnobBounds() const
{
    auto b = getLocalBounds().toFloat();
    b.removeFromBottom(theme::kKnobLabelHeight);
    const float d = std::min({ knobDiameter(), b.getWidth() - 14.0f, b.getHeight() - 12.0f }); // margin: rings + shadows
    return b.withSizeKeepingCentre(d, d);
}

void Knob::setModRings(std::vector<ModRing> rings)
{
    if (rings.size() == modRings.size())
    {
        bool same = true;
        for (size_t i = 0; i < rings.size() && same; ++i)
            same = rings[i].colour == modRings[i].colour && std::abs(rings[i].amount - modRings[i].amount) < 1e-4f
                   && std::abs(rings[i].live - modRings[i].live) < 1e-3f;
        if (same)
            return;
    }
    modRings = std::move(rings);
    repaint();
}

juce::String Knob::getTooltip()
{
    auto text = getTextFromValue(getValue());
    if (unit.isNotEmpty() && !text.endsWith(unit))
        text << " " << unit;
    return label + ": " + text;
}

void Knob::paint(juce::Graphics& g)
{
    const auto range = getRotaryParameters();
    getLookAndFeel().drawRotarySlider(g, 0, 0, getWidth(), getHeight(),
                                      static_cast<float>(valueToProportionOfLength(getValue())), range.startAngleRadians,
                                      range.endAngleRadians, *this);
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
