#include "ui/NamiLookAndFeel.h"

namespace nami::ui
{
NamiLookAndFeel::NamiLookAndFeel()
{
    const auto& p = palette();
    setColour(juce::HyperlinkButton::textColourId, p.text);
}

juce::Font NamiLookAndFeel::getTextButtonFont(juce::TextButton& button, int buttonHeight)
{
    if (theme::isValueText(button.getButtonText()))
    {
        auto style = kotoba::type::value;
        style.size = buttonHeight < kotoba::size::controlHeight - 2 ? 12.0f : 14.0f;
        return font(style);
    }
    return kotoba::LookAndFeel::getTextButtonFont(button, buttonHeight);
}

void NamiLookAndFeel::drawAlertBox(juce::Graphics& g, juce::AlertWindow& alert, const juce::Rectangle<int>& textArea,
                                   juce::TextLayout& textLayout)
{
    const auto& p = palette();
    g.fillAll(p.bg);
    g.setColour(p.frame);
    g.drawRect(alert.getLocalBounds(), kotoba::size::border);
    textLayout.draw(g, textArea.withTrimmedLeft(kotoba::space::xs).toFloat());
}

juce::Font NamiLookAndFeel::getAlertWindowTitleFont()
{
    return font(kotoba::type::heading);
}

juce::Font NamiLookAndFeel::getAlertWindowMessageFont()
{
    return font(kotoba::type::body);
}

juce::Font NamiLookAndFeel::getAlertWindowFont()
{
    return font(kotoba::type::body);
}

void NamiLookAndFeel::drawPopupMenuSectionHeader(juce::Graphics& g, const juce::Rectangle<int>& area,
                                                 const juce::String& sectionName)
{
    g.setColour(palette().textMuted);
    g.setFont(font(kotoba::type::caption));
    g.drawFittedText(kotoba::applyCase(sectionName, kotoba::type::caption), area.reduced(kotoba::space::md, 0),
                     juce::Justification::bottomLeft, 1);
}
void NamiLookAndFeel::drawPopupMenuItem(juce::Graphics& g, const juce::Rectangle<int>& area, bool isSeparator,
                                        bool isActive, bool isHighlighted, bool isTicked, bool hasSubMenu,
                                        const juce::String& text, const juce::String& shortcutKeyText,
                                        const juce::Drawable* icon, const juce::Colour* textColour)
{
    valueMenuItem = theme::isValueText(text);
    kotoba::LookAndFeel::drawPopupMenuItem(g, area, isSeparator, isActive, isHighlighted, isTicked, hasSubMenu, text,
                                           shortcutKeyText, icon, textColour);
    valueMenuItem = false;
}

juce::Font NamiLookAndFeel::getPopupMenuFont()
{
    return valueMenuItem ? fontLibrary().font(kotoba::type::value) : kotoba::LookAndFeel::getPopupMenuFont();
}
void NamiLookAndFeel::drawButtonText(juce::Graphics& g, juce::TextButton& button, bool isHighlighted, bool isDown)
{
    const auto font = getTextButtonFont(button, button.getHeight());
    const auto text = kotoba::applyCase(button.getButtonText(), kotoba::type::button);
    if (juce::GlyphArrangement::getStringWidth(font, text) + 2.0f * kotoba::space::md <= static_cast<float>(button.getWidth()))
    {
        kotoba::LookAndFeel::drawButtonText(g, button, isHighlighted, isDown);
        return;
    }
    const auto& p = palette();
    const bool on = button.getToggleState();
    auto colour = p.text;
    switch (kotoba::getVariant(button))
    {
    case kotoba::ButtonVariant::action: colour = p.actionText; break;
    case kotoba::ButtonVariant::success: colour = p.successText; break;
    case kotoba::ButtonVariant::ink: colour = p.inkText; break;
    case kotoba::ButtonVariant::ghost: colour = p.textMuted; break;
    case kotoba::ButtonVariant::segment:
    case kotoba::ButtonVariant::outline: colour = on ? p.inkText : p.text; break;
    }
    if (!button.isEnabled())
        colour = p.textMuted;
    auto area = button.getLocalBounds().reduced(kotoba::space::xs, 0);
    if (isDown && button.isEnabled())
        area.translate(0, 1);
    g.setColour(colour);
    g.setFont(font);
    g.drawFittedText(text, area, juce::Justification::centred, 1, 0.8f);
}
} // namespace nami::ui
