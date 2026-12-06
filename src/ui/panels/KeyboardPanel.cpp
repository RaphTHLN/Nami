#include "ui/panels/KeyboardPanel.h"

namespace nami::ui
{
using namespace theme;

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
    const auto s = slot();
    juce::Path well;
    well.addRoundedRectangle(s, s.getWidth() * 0.5f);
    materials::inset(g, well, 4.0f);

    const float norm = pitch ? (value + 1.0f) * 0.5f : value;
    const float thumbH = s.getWidth() * 1.1f;
    const float travel = s.getHeight() - thumbH - 6.0f;
    const auto thumb = juce::Rectangle<float>(s.getWidth() - 6.0f, thumbH)
                           .withCentre({ s.getCentreX(), s.getBottom() - 3.0f - thumbH * 0.5f - travel * norm });

    // Value fill (from centre for pitch, from bottom for mod).
    const float zeroY = pitch ? s.getCentreY() : s.getBottom() - 3.0f - thumbH * 0.5f;
    auto fill = juce::Rectangle<float>(s.getCentreX() - 2.0f, std::min(zeroY, thumb.getCentreY()), 4.0f,
                                       std::abs(zeroY - thumb.getCentreY()));
    g.setGradientFill(materials::accentGradient(s));
    g.fillRoundedRectangle(fill, 2.0f);

    juce::Path t;
    t.addRoundedRectangle(thumb, thumb.getWidth() * 0.45f);
    materials::raised(g, t, kElevationSmall, true);
    g.setColour(colour::accent.withAlpha(0.7f));
    g.fillRoundedRectangle(thumb.withSizeKeepingCentre(thumb.getWidth() * 0.5f, 2.5f), 1.25f);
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
    setColour(whiteNoteColourId, colour::surfaceDeep);
    setColour(shadowColourId, juce::Colours::transparentBlack);
    setColour(keySeparatorLineColourId, juce::Colours::transparentBlack);
    setTitle("Keyboard");
}

void NamiKeyboard::drawWhiteNote(int note, juce::Graphics& g, juce::Rectangle<float> area, bool isDown, bool isOver,
                                 juce::Colour, juce::Colour)
{
    const auto key = area.reduced(1.2f, 0.0f).withTrimmedBottom(1.0f);
    // Cheap fake relief (no blur: 50+ keys repaint on every note).
    g.setGradientFill(juce::ColourGradient(isDown ? colour::surfaceDeep : juce::Colour(0xfff4f5fa), key.getX(), key.getY(),
                                           isDown ? colour::surface : colour::surface, key.getX(), key.getBottom(), false));
    g.fillRoundedRectangle(key, 5.0f);
    g.setColour(colour::shadowDark.withAlpha(isDown ? 0.25f : 0.5f));
    g.drawRoundedRectangle(key.translated(0.6f, 0.8f), 5.0f, 1.0f);
    if (isDown || isOver)
    {
        const auto glow = key.withTrimmedTop(key.getHeight() * 0.72f).reduced(4.0f, 6.0f);
        g.setGradientFill(materials::accentGradient(glow));
        g.setOpacity(isDown ? 1.0f : 0.35f);
        g.fillRoundedRectangle(glow.withHeight(4.0f), 2.0f);
        g.setOpacity(1.0f);
    }
    if (note % 12 == 0)
        materials::drawText(g, "C" + juce::String(note / 12 - 1), key.withTrimmedTop(key.getHeight() - 16.0f).translated(0.0f, -10.0f),
                            juce::Justification::centred, colour::textDim, Face::Label, 8.0f, false);
}

void NamiKeyboard::drawBlackNote(int, juce::Graphics& g, juce::Rectangle<float> area, bool isDown, bool isOver, juce::Colour)
{
    const auto key = area.reduced(0.8f, 0.0f).withTrimmedBottom(2.0f);
    if (isDown)
        g.setGradientFill(materials::accentGradient(key));
    else
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff4a4f74), key.getX(), key.getY(),
                                               isOver ? juce::Colour(0xff5d5f9a) : colour::textStrong, key.getX(),
                                               key.getBottom(), false));
    g.fillRoundedRectangle(key, 4.0f);
    g.setColour(juce::Colours::white.withAlpha(0.18f));
    g.fillRoundedRectangle(key.reduced(2.5f).withHeight(key.getHeight() * 0.55f), 3.0f);
}

// ====================================================================================
KeyboardPanel::KeyboardPanel(NamiProcessor& p)
    : Module(p), pitchWheel(p, true), modWheel(p, false), voiceMode(p.getState(), P::VoiceMode, true),
      glideMode(p.getState(), P::GlideMode)
{
    setTitle("Keyboard and voices");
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
    wheelArea = b.removeFromLeft(78.0f);
    auto wa = wheelArea.withTrimmedBottom(14.0f);
    pitchWheel.setBounds(wa.removeFromLeft(36.0f).toNearestInt());
    wa.removeFromLeft(6.0f);
    modWheel.setBounds(wa.removeFromLeft(36.0f).toNearestInt());
    b.removeFromLeft(10.0f);

    auto right = b.removeFromRight(330.0f);
    b.removeFromRight(14.0f);
    keyboard.setBounds(b.toNearestInt());
    // C2..C7: 36 white keys exactly filling the strip (no scrolling).
    keyboard.setAvailableRange(36, 96);
    keyboard.setKeyWidth(b.getWidth() / 36.0f);
    keyboard.setLowestVisibleKey(36);

    voiceGroup = right.removeFromLeft(158.0f).withTrimmedTop(16.0f);
    voiceMode.setBounds(voiceGroup.withHeight(34.0f).toNearestInt());
    glideMode.setBounds(voiceGroup.withTrimmedTop(40.0f).withHeight(34.0f).toNearestInt());
    right.removeFromLeft(8.0f);
    glideGroup = right;
    layoutRow(right, { &polyphony, &glide, &bendRange });
}

void KeyboardPanel::paintDecorations(juce::Graphics& g)
{
    materials::drawText(g, "Pitch", { wheelArea.getX(), wheelArea.getBottom() - 12.0f, 42.0f, 12.0f },
                        juce::Justification::centred, colour::textDim);
    materials::drawText(g, "Mod", { wheelArea.getX() + 42.0f, wheelArea.getBottom() - 12.0f, 36.0f, 12.0f },
                        juce::Justification::centred, colour::textDim);
    drawCaption(g, voiceGroup, "Voice mode / glide");
}
} // namespace nami::ui
