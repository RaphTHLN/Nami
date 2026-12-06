#include "ui/panels/Module.h"

namespace nami::ui
{
Module::Module(NamiProcessor& p, juce::String t) : processor(p), state(p.getState()), title(std::move(t))
{
    addAndMakeVisible(background);
    background.toBack();
    setTitle(title);
    setFocusContainerType(FocusContainerType::focusContainer);
}

Module::~Module() = default;

juce::Rectangle<float> Module::getCardBounds() const
{
    return getLocalBounds().toFloat().reduced(static_cast<float>(kMargin));
}

void Module::setPowerParam(P onParam)
{
    power = std::make_unique<juce::ToggleButton>();
    power->setTitle(paramSpec(onParam).name);
    power->setTooltip(paramSpec(onParam).name);
    powerAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        state, paramSpec(onParam).id, *power);
    addAndMakeVisible(*power);
}

void Module::repaintCard()
{
    background.repaint();
}

void Module::resized()
{
    background.setBounds(getLocalBounds());
    auto content = getCardBounds().reduced(kPad, 0.0f);
    juce::Rectangle<float> header;
    if (title.isNotEmpty())
    {
        header = content.removeFromTop(kHeader + 6.0f).withTrimmedTop(6.0f);
        if (power != nullptr)
            power->setBounds(header.removeFromLeft(36.0f).withSizeKeepingCentre(36.0f, 36.0f).toNearestInt());
        const auto f = theme::font(theme::Face::Title, theme::kTitleSize);
        header.removeFromLeft(juce::GlyphArrangement::getStringWidth(f, title) + (power != nullptr ? 8.0f : 4.0f) + 10.0f);
    }
    else
    {
        content.removeFromTop(kPad);
    }
    content.removeFromBottom(kPad);
    layoutContent(content, header);
}

void Module::paintBackground(juce::Graphics& g)
{
    using namespace theme;
    const auto card = getCardBounds();
    juce::Path cardPath;
    cardPath.addRoundedRectangle(card, kCardRadius);
    materials::raised(g, cardPath, kElevationCard);

    if (title.isNotEmpty())
    {
        auto header = card.reduced(kPad, 0.0f).withHeight(kHeader + 6.0f).withTrimmedTop(6.0f);
        if (power != nullptr)
            header.removeFromLeft(44.0f);
        else
            header.removeFromLeft(4.0f);
        materials::drawText(g, title, header, juce::Justification::centredLeft, colour::textStrong, Face::Title,
                            kTitleSize, false);
    }
    paintDecorations(g);
}

void Module::drawCaption(juce::Graphics& g, juce::Rectangle<float> area, const juce::String& text)
{
    using namespace theme;
    const auto cap = area.withHeight(14.0f).translated(0.0f, -14.0f);
    g.setGradientFill(materials::accentGradient(cap));
    g.fillRoundedRectangle(cap.getX() + 2.0f, cap.getCentreY() - 1.5f, 6.0f, 3.0f, 1.5f);
    materials::drawText(g, text, cap.withTrimmedLeft(12.0f), juce::Justification::centredLeft, colour::textDim);
}

void Module::layoutRow(juce::Rectangle<float> area, std::initializer_list<BoundKnob*> knobs)
{
    const float w = area.getWidth() / static_cast<float>(knobs.size());
    for (auto* k : knobs)
        k->knob->setBounds(area.removeFromLeft(w).toNearestInt());
}
} // namespace nami::ui
