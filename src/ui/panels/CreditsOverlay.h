#pragma once

#include "ui/Materials.h"

namespace nami::ui
{
/** "About / credits" page: a raised card over a frosted veil. Closes with the
    × button, Escape, or a click outside the card. */
class CreditsOverlay final : public juce::Component
{
public:
    CreditsOverlay();

    /** Shows the overlay over its parent and takes keyboard focus. */
    void show();
    void hide();

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    bool keyPressed(const juce::KeyPress&) override;

    struct Section
    {
        juce::String title;
        juce::StringArray lines;
    };
    /** The credits content (also used by tests / docs). */
    static std::vector<Section> sections();

    static constexpr const char* kRepositoryUrl = "https://github.com/kotoba-audio/Nami";

private:
    juce::Rectangle<float> cardBounds() const;
    juce::TextButton close { juce::CharPointer_UTF8("\xc3\x97") };
    juce::HyperlinkButton repoLink;
};
} // namespace nami::ui
