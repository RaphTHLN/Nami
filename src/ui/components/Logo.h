#pragma once

#include "ui/Materials.h"

namespace nami::ui
{
/** The Nami brand mark ("nami" = wave): a raised disc holding a glowing
    three-crest wave, followed by the lowercase wordmark in the accent gradient.
    Drawn procedurally so it stays crisp at every scale. */
class Logo final : public juce::Component
{
public:
    explicit Logo(bool showWordmark = true) : wordmark(showWordmark) { setInterceptsMouseClicks(false, false); }
    void paint(juce::Graphics& g) override { draw(g, getLocalBounds().toFloat(), wordmark); }

    /** Draws the mark (and wordmark) left-aligned and vertically centred in `bounds`. */
    static void draw(juce::Graphics& g, juce::Rectangle<float> bounds, bool withWordmark);
    /** The emblem alone (disc + wave) in a square. */
    static void drawEmblem(juce::Graphics& g, juce::Rectangle<float> square);

private:
    bool wordmark;
};
} // namespace nami::ui
