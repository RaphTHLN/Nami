#include "ui/panels/Module.h"

namespace nami::ui
{
Module::Module(NamiProcessor& p, juce::String t, juce::String n)
    : kotoba::Panel(t, n), processor(p), state(p.getState()), title(std::move(t)), number(std::move(n))
{
    if (title.isEmpty())
        setHeaderHeight(0);
    juce::Component::setTitle(title);
    setFocusContainerType(FocusContainerType::focusContainer);
}

Module::~Module() = default;

void Module::setModuleNumber(const juce::String& n)
{
    if (n != number)
    {
        number = n;
        setNumber(n);
        resized();
    }
}

void Module::setPowerParam(P onParam)
{
    powerParam = onParam;
    power = std::make_unique<juce::ToggleButton>();
    power->setTitle(paramSpec(onParam).name);
    power->setTooltip(paramSpec(onParam).name);
    powerAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        state, paramSpec(onParam).id, *power);
    addAndMakeVisible(*power);
}

void Module::update()
{
    if (powerParam != P::Count)
        setDimmed(processor.paramValue(powerParam) < 0.5f);
    refresh();
}

void Module::resized()
{
    // kotoba::Panel::setHeaderHeight() calls resized() itself, also from our constructor,
    // before the subclass exists: nothing to lay out until the module has a size.
    if (getLocalBounds().isEmpty())
        return;
    juce::Rectangle<float> header;
    if (title.isNotEmpty())
    {
        header = getHeaderArea().toFloat().reduced(static_cast<float>(kotoba::space::lg), 0.0f);
        float titleWidth = theme::textWidth(*this, title, kotoba::type::heading);
        if (number.isNotEmpty())
            titleWidth += theme::textWidth(*this, number, kotoba::type::valueSm) + kotoba::space::sm;
        header.removeFromLeft(titleWidth + kotoba::space::lg);
        if (power != nullptr)
        {
            power->setBounds(header.removeFromRight(38.0f).withSizeKeepingCentre(38.0f, 24.0f).toNearestInt());
            header.removeFromRight(static_cast<float>(kotoba::space::sm));
        }
    }
    const auto content = getContentArea().toFloat().reduced(kPad);
    layoutContent(content, header);
}

void Module::paint(juce::Graphics& g)
{
    kotoba::Panel::paint(g);
    paintDecorations(g);
}

void Module::drawVerticalDivider(juce::Graphics& g, float x, float top, float bottom) const
{
    g.setColour(kotoba::paletteFor(*this).line);
    g.fillRect(juce::Rectangle<float>(std::round(x), top, 1.0f, bottom - top));
}

void Module::drawHorizontalDivider(juce::Graphics& g, float y) const
{
    const auto content = getContentArea();
    g.setColour(kotoba::paletteFor(*this).line);
    g.fillRect(content.getX(), juce::roundToInt(y), content.getWidth(), 1);
}

void Module::layoutRow(juce::Rectangle<float> area, std::initializer_list<BoundKnob*> knobs)
{
    const float w = area.getWidth() / static_cast<float>(knobs.size());
    for (auto* k : knobs)
        k->knob->setBounds(area.removeFromLeft(w).toNearestInt());
}
} // namespace nami::ui
