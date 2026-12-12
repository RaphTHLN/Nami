#pragma once

#include "ui/components/Controls.h"

namespace nami::ui
{
/** Base of every module: a kotoba::Panel (ink frame, numbered header, hairline
    dividers) with an optional power switch at the right of the header. When the
    module is switched off the panel is dimmed (its controls stay usable).

    Subclasses lay out their children in layoutContent() and may draw static
    decorations (section captions, vertical hairlines) in paintDecorations(). */
class Module : public kotoba::Panel
{
public:
    Module(NamiProcessor& processor, juce::String title = {}, juce::String number = {});
    ~Module() override;

    static constexpr float kPad = 12.0f; ///< inner padding of the content area

    void resized() override;
    void paint(juce::Graphics&) override;

    /** Called by the editor's timer (~60 Hz): power state, then refresh(). */
    void update();
    /** Live displays, mod rings. */
    virtual void refresh() {}

    /** Changes the module number shown before the title ("01"). */
    void setModuleNumber(const juce::String& number);

protected:
    /** Adds a power switch bound to `onParam` at the right of the header. */
    void setPowerParam(P onParam);
    /** Lays out the children. `header` is the free strip of the header, right of the title. */
    virtual void layoutContent(juce::Rectangle<float> content, juce::Rectangle<float> header) = 0;
    /** Static drawing over the panel background, below the children. */
    virtual void paintDecorations(juce::Graphics&) {}
    void repaintCard() { repaint(); }

    /** Lays knobs side by side in `area` (equal widths). */
    static void layoutRow(juce::Rectangle<float> area, std::initializer_list<BoundKnob*> knobs);
    /** A vertical hairline (panel divider colour). */
    void drawVerticalDivider(juce::Graphics& g, float x, float top, float bottom) const;
    /** A horizontal hairline across the content area, at `y` (local coordinates). */
    void drawHorizontalDivider(juce::Graphics& g, float y) const;

    NamiProcessor& processor;
    juce::AudioProcessorValueTreeState& state;
    juce::String title, number;

private:
    std::unique_ptr<juce::ToggleButton> power;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> powerAttachment;
    P powerParam = P::Count;
};
} // namespace nami::ui
