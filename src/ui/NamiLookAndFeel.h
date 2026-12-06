#pragma once

#include "ui/Theme.h"

namespace nami::ui
{
/** Central drawing code for every standard widget (knobs, switches, buttons,
    tooltips, popup menus). Custom components (CRT, LCD, LEDs) call the helpers
    in `materials` so the light direction and palette stay consistent. */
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
    juce::Font getPopupMenuFont() override;

    /** The machined knob itself (also used by the snapshot / static renders). */
    static void drawKnob(juce::Graphics& g, juce::Rectangle<float> bounds, float proportion, float scale,
                         bool bipolar, bool focused);

    /** Bat-handle toggle switch on a hex nut. */
    static void drawBatSwitch(juce::Graphics& g, juce::Rectangle<float> bounds, bool on);
};
} // namespace nami::ui
