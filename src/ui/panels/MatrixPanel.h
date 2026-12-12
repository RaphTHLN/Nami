#pragma once

#include "ui/panels/Module.h"

namespace nami::ui
{
/** Framed horizontal bar for a bipolar -1..1 value (matrix amount / curve):
    fills from the centre (light ink, ink edge), shows the value in mono;
    drag, wheel, double-click = 0. */
class BipolarBar final : public juce::Slider
{
public:
    explicit BipolarBar(juce::String label);
    void paint(juce::Graphics&) override;

private:
    juce::String label;
};

/** One slot of the matrix. */
class MatrixRow final : public juce::Component
{
public:
    MatrixRow(NamiProcessor& processor, int slot);
    void refresh();
    void paint(juce::Graphics&) override;
    void resized() override;

    static constexpr int kHeight = 40;
    /** Column x positions (shared with the header captions). */
    static std::array<juce::Range<float>, 9> columns(float width);

private:
    NamiProcessor& processor;
    const int slot;
    ChoiceSelector source, aux, dest;
    BipolarBar amount { "Amount" }, curve { "Curve" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> amountAttachment, curveAttachment;
    BoundToggle bipolar;
    IconButton clear { theme::Icon::Close, "Clear this slot" };
    float live = 0.0f;
    int lastSource = -1;
};

/** The 32-slot modulation matrix (scrolling list). */
class MatrixPanel final : public Module
{
public:
    explicit MatrixPanel(NamiProcessor&);
    void refresh() override;

private:
    void layoutContent(juce::Rectangle<float> content, juce::Rectangle<float> header) override;
    void paintDecorations(juce::Graphics&) override;

    juce::Viewport viewport;
    juce::Component list;
    std::vector<std::unique_ptr<MatrixRow>> rows;
    juce::Rectangle<float> captions;
    juce::Rectangle<float> hint;
    juce::Rectangle<int> listFrame;
};
} // namespace nami::ui
