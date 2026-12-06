#pragma once

#include "ui/Materials.h"

namespace nami::ui
{
/** Panel LED: chrome bezel, coloured dome, halo when lit. */
class Led final : public juce::Component
{
public:
    explicit Led(juce::Colour c = theme::colour::ledRed) : colour(c) { setInterceptsMouseClicks(false, false); }
    void setLevel(float l)
    {
        l = std::clamp(l, 0.0f, 1.0f);
        if (std::abs(l - level) > 0.01f)
        {
            level = l;
            repaint();
        }
    }
    void setColour(juce::Colour c) { colour = c; repaint(); }
    void paint(juce::Graphics& g) override { draw(g, getLocalBounds().toFloat(), colour, level); }

    /** Static drawing (bounds include room for the halo: dome = 45 % of the size). */
    static void draw(juce::Graphics& g, juce::Rectangle<float> b, juce::Colour c, float level);

private:
    juce::Colour colour;
    float level = 0.0f;
};

/** Amber backlit dot-matrix style LCD: up to two lines of text. */
class LcdDisplay final : public juce::Component
{
public:
    LcdDisplay() { setInterceptsMouseClicks(false, false); }
    void setText(const juce::String& line1, const juce::String& line2 = {})
    {
        if (line1 != text1 || line2 != text2)
        {
            text1 = line1;
            text2 = line2;
            repaint();
        }
    }
    void paint(juce::Graphics& g) override { draw(g, getLocalBounds().toFloat(), text1, text2); }
    static void draw(juce::Graphics& g, juce::Rectangle<float> b, const juce::String& line1, const juce::String& line2);

private:
    juce::String text1, text2;
};
} // namespace nami::ui
