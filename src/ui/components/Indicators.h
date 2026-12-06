#pragma once

#include "ui/Materials.h"

namespace nami::ui
{
/** Status light: a small glowing dot set into the surface. */
class Led final : public juce::Component
{
public:
    explicit Led(juce::Colour c = theme::colour::on) : colour(c) { setInterceptsMouseClicks(false, false); }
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
    static void draw(juce::Graphics& g, juce::Rectangle<float> b, juce::Colour c, float level);

private:
    juce::Colour colour;
    float level = 0.0f;
};

/** Read-out: an inset pill showing a title line and an optional value line. */
class Readout final : public juce::Component
{
public:
    Readout() { setInterceptsMouseClicks(false, false); }
    void setText(const juce::String& title, const juce::String& value = {})
    {
        if (title != line1 || value != line2)
        {
            line1 = title;
            line2 = value;
            repaint();
        }
    }
    void paint(juce::Graphics& g) override { draw(g, getLocalBounds().toFloat(), line1, line2); }
    static void draw(juce::Graphics& g, juce::Rectangle<float> b, const juce::String& title, const juce::String& value);

private:
    juce::String line1, line2;
};
} // namespace nami::ui
