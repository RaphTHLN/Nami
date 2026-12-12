#pragma once

#include "ui/components/Controls.h"

namespace nami::ui
{
/** "About / credits" page: a framed card (Kotoba plug-in header, sections in
    captions and body text) over the modal scrim. Closes with the × button,
    Escape, or a click outside the card. */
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
    kotoba::PluginHeader identity;
    IconButton close { theme::Icon::Close, "Close" };
    juce::HyperlinkButton repoLink;
};
} // namespace nami::ui
