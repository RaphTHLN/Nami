#pragma once

#include "ui/panels/Module.h"

#include <juce_audio_utils/juce_audio_utils.h>

namespace nami::ui
{
/** Pitch / mod wheel: a framed slot with an ink thumb and value line. The pitch
    wheel springs back to the centre. Sends MIDI to the processor's UI FIFO; when idle it
    follows the engine's value (host wheels). */
class Wheel final : public juce::Component, public juce::SettableTooltipClient
{
public:
    Wheel(NamiProcessor& processor, bool isPitch);
    void refresh();
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

private:
    void send(float v);
    juce::Rectangle<float> slot() const;

    NamiProcessor& processor;
    const bool pitch;
    float value; ///< pitch: -1..1, mod: 0..1
    float dragStartValue = 0.0f;
    bool dragging = false;
};

/** On-screen keyboard in paper and ink (velocity from the click height). */
class NamiKeyboard final : public juce::MidiKeyboardComponent
{
public:
    explicit NamiKeyboard(juce::MidiKeyboardState& s);

private:
    void drawWhiteNote(int note, juce::Graphics&, juce::Rectangle<float> area, bool isDown, bool isOver,
                       juce::Colour lineColour, juce::Colour textColour) override;
    void drawBlackNote(int note, juce::Graphics&, juce::Rectangle<float> area, bool isDown, bool isOver,
                       juce::Colour noteFillColour) override;
};

/** Bottom strip: wheels, keyboard, voice settings. */
class KeyboardPanel final : public Module, private juce::MidiKeyboardState::Listener
{
public:
    explicit KeyboardPanel(NamiProcessor&);
    ~KeyboardPanel() override;
    void refresh() override;

private:
    void layoutContent(juce::Rectangle<float> content, juce::Rectangle<float> header) override;
    void paintDecorations(juce::Graphics&) override;
    void handleNoteOn(juce::MidiKeyboardState*, int channel, int note, float velocity) override;
    void handleNoteOff(juce::MidiKeyboardState*, int channel, int note, float velocity) override;

    juce::MidiKeyboardState keyboardState;
    Wheel pitchWheel, modWheel;
    NamiKeyboard keyboard { keyboardState };
    ChoiceSelector voiceMode, glideMode;
    BoundKnob polyphony, glide, bendRange;
    juce::Rectangle<float> wheelArea, voiceGroup, glideGroup;
    float keyboardLeft = 0.0f, keyboardRight = 0.0f;
};
} // namespace nami::ui
