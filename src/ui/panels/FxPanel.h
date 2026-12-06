#pragma once

#include "dsp/fx/FxChain.h"
#include "ui/panels/Module.h"

namespace nami::ui
{
/** One effect: power, title, its selectors / toggles in the header, knobs below. */
class FxCard final : public Module
{
public:
    FxCard(NamiProcessor&, dsp::fx::FxType type);
    void refresh() override;
    dsp::fx::FxType getType() const noexcept { return type; }

private:
    void layoutContent(juce::Rectangle<float> content, juce::Rectangle<float> header) override;

    const dsp::fx::FxType type;
    std::vector<BoundKnob> knobs;
    std::vector<std::unique_ptr<ChoiceSelector>> selectors;
    std::vector<BoundToggle> toggles;
    bool lastOn = true;
};

/** The processing order: one pill per effect, drag to reorder, double-click to
    switch an effect on / off. */
class FxOrderStrip final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit FxOrderStrip(NamiProcessor&);
    void refresh();
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    bool keyPressed(const juce::KeyPress&) override;

private:
    juce::Rectangle<float> pillBounds(int position) const;
    int positionAt(float x) const;
    bool isOn(dsp::fx::FxType t) const;

    NamiProcessor& processor;
    dsp::fx::FxOrder order {};
    std::array<bool, dsp::fx::kNumFx> on {};
    int dragFrom = -1, dragTo = -1, focusPos = 0;
    float dragX = 0.0f;
};

class FxChainModule final : public Module
{
public:
    explicit FxChainModule(NamiProcessor& p);
    void refresh() override { strip.refresh(); }

private:
    void layoutContent(juce::Rectangle<float> content, juce::Rectangle<float> header) override;
    void paintDecorations(juce::Graphics&) override;
    FxOrderStrip strip;
    juce::Rectangle<float> hint;
};

/** FX page: the chain strip on top, the nine effect cards below in chain order. */
class FxPanel final : public juce::Component
{
public:
    explicit FxPanel(NamiProcessor&);
    void refresh();
    void resized() override;

private:
    void layoutCards(bool animate);

    NamiProcessor& processor;
    FxChainModule chain;
    std::vector<std::unique_ptr<FxCard>> cards;
    dsp::fx::FxOrder shownOrder {};
};
} // namespace nami::ui
