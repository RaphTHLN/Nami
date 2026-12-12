#include "ui/panels/KeyboardPanel.h"

namespace nami::ui
{
// ====================================================================================
Wheel::Wheel(NamiProcessor& p, bool isPitch) : processor(p), pitch(isPitch), value(isPitch ? 0.0f : 0.0f)
{
    setTitle(isPitch ? "Pitch wheel" : "Mod wheel");
    setTooltip(isPitch ? "Pitch bend (springs back)" : "Mod wheel (CC 1)");
    setWantsKeyboardFocus(false);
}

juce::Rectangle<float> Wheel::slot() const
{
    return getLocalBounds().toFloat().reduced(3.0f, 4.0f);
}

void Wheel::refresh()
{
    if (dragging)
        return;
    const float v = processor.getEngine().getLiveSourceValue(pitch ? ModSource::PitchBend : ModSource::ModWheel);
    if (std::abs(v - value) > 0.003f)
    {
        value = v;
        repaint();
    }
}

void Wheel::send(float v)
{
    value = pitch ? std::clamp(v, -1.0f, 1.0f) : std::clamp(v, 0.0f, 1.0f);
    if (pitch)
        processor.pushUiMidi(juce::MidiMessage::pitchWheel(1, juce::jlimit(0, 16383, juce::roundToInt((value + 1.0f) * 8191.5f))));
    else
        processor.pushUiMidi(juce::MidiMessage::controllerEvent(1, 1, juce::roundToInt(value * 127.0f)));
    repaint();
}

void Wheel::paint(juce::Graphics& g)
{
    const auto& p = kotoba::paletteFor(*this);
    const auto s = slot();
    g.setColour(p.display);
    g.fillRect(s);
    g.setColour(p.frame);
    g.drawRect(s, static_cast<float>(kotoba::size::border));

    const auto inner = s.reduced(3.0f);
    const float norm = pitch ? (value + 1.0f) * 0.5f : value;
    const float thumbH = 8.0f;
    const float travel = inner.getHeight() - thumbH;
    const auto thumb = juce::Rectangle<float>(inner.getWidth(), thumbH)
                           .withPosition(inner.getX(), inner.getBottom() - thumbH - travel * norm);

    // Value line from the rest position (centre for pitch, bottom for mod).
    const float zeroY = pitch ? inner.getCentreY() : inner.getBottom() - thumbH * 0.5f;
    g.setColour(p.value);
    g.fillRect(juce::Rectangle<float>(inner.getCentreX() - 1.0f, std::min(zeroY, thumb.getCentreY()), 2.0f,
                                      std::abs(zeroY - thumb.getCentreY())));
    if (pitch)
    {
        g.setColour(p.line);
        g.fillRect(juce::Rectangle<float>(inner.getX(), zeroY, inner.getWidth(), 1.0f));
    }
    g.setColour(p.ink);
    g.fillRect(thumb);
}

void Wheel::mouseDown(const juce::MouseEvent&)
{
    dragging = true;
    dragStartValue = value;
}

void Wheel::mouseDrag(const juce::MouseEvent& e)
{
    const float range = slot().getHeight() * 0.8f;
    const float delta = -static_cast<float>(e.getDistanceFromDragStartY()) / range * (pitch ? 2.0f : 1.0f);
    send(dragStartValue + delta);
}

void Wheel::mouseUp(const juce::MouseEvent&)
{
    if (pitch)
        send(0.0f);
    dragging = false;
}

void Wheel::mouseDoubleClick(const juce::MouseEvent&)
{
    send(0.0f);
}

std::unique_ptr<juce::AccessibilityHandler> Wheel::createAccessibilityHandler()
{
    struct Value final : juce::AccessibilityRangedNumericValueInterface
    {
        explicit Value(Wheel& w) : owner(w) {}
        bool isReadOnly() const override { return false; }
        double getCurrentValue() const override { return owner.value; }
        void setValue(double v) override { owner.send(static_cast<float>(v)); }
        AccessibleValueRange getRange() const override
        {
            return { { owner.pitch ? -1.0 : 0.0, 1.0 }, 0.05 };
        }
        Wheel& owner;
    };
    return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::slider,
                                                        juce::AccessibilityActions(),
                                                        juce::AccessibilityHandler::Interfaces { std::make_unique<Value>(*this) });
}

// ====================================================================================
NamiKeyboard::NamiKeyboard(juce::MidiKeyboardState& s)
    : juce::MidiKeyboardComponent(s, juce::KeyboardComponentBase::horizontalKeyboard)
{
    setScrollButtonsVisible(false);
    setVelocity(0.8f, true);
    setOctaveForMiddleC(4);
    setColour(shadowColourId, juce::Colours::transparentBlack);
    setColour(keySeparatorLineColourId, juce::Colours::transparentBlack);
    setTitle("Keyboard");
}

void NamiKeyboard::drawWhiteNote(int note, juce::Graphics& g, juce::Rectangle<float> area, bool isDown, bool isOver,
                                 juce::Colour, juce::Colour)
{
    const auto& p = kotoba::paletteFor(*this);
    g.setColour(isDown ? p.textMuted : (isOver ? p.bgHover : p.bg));
    g.fillRect(area);
    g.setColour(p.line);
    g.fillRect(area.withX(area.getRight() - 1.0f).withWidth(1.0f));
    if (note % 12 == 0)
        theme::drawText(g, *this, "C" + juce::String(note / 12 - 1), area.removeFromBottom(18.0f),
                        juce::Justification::centred, isDown ? p.inkText : p.textMuted, kotoba::type::valueSm);
}

void NamiKeyboard::drawBlackNote(int, juce::Graphics& g, juce::Rectangle<float> area, bool isDown, bool isOver, juce::Colour)
{
    const auto& p = kotoba::paletteFor(*this);
    g.setColour(isDown ? p.textMuted : (isOver ? p.ink.withAlpha(0.85f) : p.ink));
    g.fillRect(area);
}

// ====================================================================================
KeyboardPanel::KeyboardPanel(NamiProcessor& p)
    : Module(p), pitchWheel(p, true), modWheel(p, false), voiceMode(p.getState(), P::VoiceMode, true),
      glideMode(p.getState(), P::GlideMode)
{
    juce::Component::setTitle("Keyboard and voices");
    keyboardState.addListener(this);
    polyphony = makeKnob(state, P::Polyphony, "Voices", Knob::Size::Small);
    glide = makeKnob(state, P::GlideTime, "Glide", Knob::Size::Small);
    bendRange = makeKnob(state, P::PitchBendRange, "Bend", Knob::Size::Small);
    for (juce::Component* c : std::initializer_list<juce::Component*> {
             &pitchWheel, &modWheel, &keyboard, &voiceMode, &glideMode, polyphony.knob.get(), glide.knob.get(),
             bendRange.knob.get() })
        addAndMakeVisible(c);
}

KeyboardPanel::~KeyboardPanel()
{
    keyboardState.removeListener(this);
}

void KeyboardPanel::handleNoteOn(juce::MidiKeyboardState*, int channel, int note, float velocity)
{
    processor.pushUiMidi(juce::MidiMessage::noteOn(channel, note, velocity));
}

void KeyboardPanel::handleNoteOff(juce::MidiKeyboardState*, int channel, int note, float velocity)
{
    processor.pushUiMidi(juce::MidiMessage::noteOff(channel, note, velocity));
}

void KeyboardPanel::refresh()
{
    pitchWheel.refresh();
    modWheel.refresh();
    polyphony.knob->setEnabled(voiceMode.getIndex() == 0);
}

void KeyboardPanel::layoutContent(juce::Rectangle<float> b, juce::Rectangle<float>)
{
    b = b.expanded(0.0f, 2.0f); // the strip is short: a little less padding than other modules

    wheelArea = b.removeFromLeft(64.0f);
    auto wa = wheelArea.withTrimmedBottom(16.0f);
    pitchWheel.setBounds(wa.removeFromLeft(28.0f).toNearestInt());
    wa.removeFromLeft(8.0f);
    modWheel.setBounds(wa.removeFromLeft(28.0f).toNearestInt());
    b.removeFromLeft(static_cast<float>(kotoba::space::md));

    auto right = b.removeFromRight(330.0f);
    b.removeFromRight(static_cast<float>(kotoba::space::md));
    keyboardLeft = b.getX();
    keyboardRight = b.getRight();
    keyboard.setBounds(b.toNearestInt());
    // C2..C7: 36 white keys exactly filling the strip (no scrolling).
    keyboard.setAvailableRange(36, 96);
    keyboard.setKeyWidth(static_cast<float>(keyboard.getWidth()) / 36.0f);
    keyboard.setLowestVisibleKey(36);

    right.removeFromLeft(static_cast<float>(kotoba::space::sm));
    voiceGroup = right.removeFromLeft(150.0f);
    const float h = static_cast<float>(kotoba::size::controlHeightCompact);
    auto v = voiceGroup.withTrimmedTop(18.0f);
    voiceMode.setBounds(v.removeFromTop(h).toNearestInt());
    v.removeFromTop(4.0f);
    glideMode.setBounds(v.removeFromTop(h).toNearestInt());
    right.removeFromLeft(static_cast<float>(kotoba::space::sm));
    glideGroup = right;
    layoutRow(right, { &polyphony, &glide, &bendRange });
}

void KeyboardPanel::paintDecorations(juce::Graphics& g)
{
    const auto& p = kotoba::paletteFor(*this);
    theme::drawText(g, *this, "Pitch", { wheelArea.getX() - 4.0f, wheelArea.getBottom() - 14.0f, 36.0f, 14.0f },
                    juce::Justification::centred, p.textMuted, kotoba::type::caption);
    theme::drawText(g, *this, "Mod", { wheelArea.getX() + 32.0f, wheelArea.getBottom() - 14.0f, 36.0f, 14.0f },
                    juce::Justification::centred, p.textMuted, kotoba::type::caption);
    // Frame of the keyboard, and the hairline that sets the voice section apart.
    g.setColour(p.frame);
    g.drawRect(keyboard.getBounds().toFloat().expanded(1.0f), 1.0f);
    drawVerticalDivider(g, keyboardRight + kotoba::space::md, 1.0f, static_cast<float>(getHeight() - 1));
    theme::drawCaption(g, *this, voiceGroup.withHeight(14.0f), "Voice mode / glide");
}
} // namespace nami::ui
