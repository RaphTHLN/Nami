#pragma once

#include "ui/Theme.h"

namespace nami::ui
{
/** Central drawing code for every standard widget (knobs, buttons, power
    switches, tooltips, menus). Custom components (display, read-outs, LEDs)
    use the same `materials` primitives so depth and palette stay consistent. */
class NamiLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    NamiLookAndFeel();

    void drawRotarySlider(juce::Graphics&, int x, int y, int w, int h, float pos, float startAngle, float endAngle,
                          juce::Slider&) override;

    void drawToggleButton(juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    void drawButtonText(juce::Graphics&, juce::TextButton&, bool highlighted, bool down) override;

    juce::Rectangle<int> getTooltipBounds(const juce::String& tipText, juce::Point<int> screenPos,
                                          juce::Rectangle<int> parentArea) override;
    void drawTooltip(juce::Graphics&, const juce::String& text, int width, int height) override;

    void drawPopupMenuBackground(juce::Graphics&, int width, int height) override;
    void fillTextEditorBackground(juce::Graphics&, int width, int height, juce::TextEditor&) override;
    void drawTextEditorOutline(juce::Graphics&, int width, int height, juce::TextEditor&) override;
    void drawScrollbar(juce::Graphics&, juce::ScrollBar&, int x, int y, int width, int height, bool isScrollbarVertical,
                       int thumbStartPosition, int thumbSize, bool isMouseOver, bool isMouseDown) override;
    juce::Font getPopupMenuFont() override;

    /** The knob body: inset well, glowing value arc, raised dome with an accent dot. */
    static void drawKnob(juce::Graphics& g, juce::Rectangle<float> bounds, float proportion, bool bipolar,
                         bool focused, bool hovered);

    /** Round power switch: raised when off, pressed in and glowing green when on. */
    static void drawPowerSwitch(juce::Graphics& g, juce::Rectangle<float> bounds, bool on, bool hovered);
};
} // namespace nami::ui
