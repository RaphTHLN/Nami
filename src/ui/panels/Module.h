#pragma once

#include "ui/components/Controls.h"

namespace nami::ui
{
/** Base of every module: a raised card (cached, with its soft shadows) holding a
    header (optional power switch + title + header widgets) and a content area.

    The component's bounds extend kMargin beyond the card so the shadows are not
    clipped; neighbouring modules may overlap in that margin (hitTest only
    accepts the card). Static decorations (captions, groups) are painted by
    paintDecorations() into the same cached image, so knobs repainting at 60 Hz
    never re-render the blurred shadows. */
class Module : public juce::Component
{
public:
    Module(NamiProcessor& processor, juce::String title = {});
    ~Module() override;

    static constexpr int kMargin = 16;
    static constexpr float kPad = 14.0f;
    static constexpr float kHeader = 40.0f;

    /** Card rectangle in local coordinates. */
    juce::Rectangle<float> getCardBounds() const;
    /** Bounds for a module whose card should occupy `card` (in parent coordinates). */
    static juce::Rectangle<int> boundsForCard(juce::Rectangle<int> card) { return card.expanded(kMargin); }

    void resized() override;
    bool hitTest(int x, int y) override { return getCardBounds().contains(static_cast<float>(x), static_cast<float>(y)); }

    /** Called by the editor's timer (~60 Hz): live displays, mod rings. */
    virtual void refresh() {}

protected:
    /** Adds a power switch bound to `onParam` at the left of the header. */
    void setPowerParam(P onParam);
    /** Lays out the children. `header` is the strip right of the title. */
    virtual void layoutContent(juce::Rectangle<float> content, juce::Rectangle<float> header) = 0;
    /** Static drawing above the card and below the children (cached). */
    virtual void paintDecorations(juce::Graphics&) {}
    /** Re-renders the cached card (after a decoration changes). */
    void repaintCard();

    /** Small caption with an accent tick, drawn just above `area`. */
    static void drawCaption(juce::Graphics& g, juce::Rectangle<float> area, const juce::String& text);
    /** Lays knobs side by side in `area` (equal widths). */
    static void layoutRow(juce::Rectangle<float> area, std::initializer_list<BoundKnob*> knobs);

    NamiProcessor& processor;
    juce::AudioProcessorValueTreeState& state;
    juce::String title;

private:
    struct Background final : juce::Component
    {
        explicit Background(Module& o) : owner(o)
        {
            setInterceptsMouseClicks(false, false);
            setBufferedToImage(true);
        }
        void paint(juce::Graphics& g) override { owner.paintBackground(g); }
        Module& owner;
    };
    void paintBackground(juce::Graphics& g);

    Background background { *this };
    std::unique_ptr<juce::ToggleButton> power;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> powerAttachment;
};
} // namespace nami::ui
