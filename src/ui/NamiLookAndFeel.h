#pragma once

#include "ui/Theme.h"

namespace nami::ui
{
/** The Kotoba Audio LookAndFeel (kotoba::LookAndFeel) with the few things Nami
    needs on top of it. Colours are always read from palette():
      - buttons and menu items whose text is a value ("1", "100 %", "1/16") are set
        in JetBrains Mono;
      - square alert windows (save-preset dialog) in the design-system type;
      - popup-menu section headers as muted captions.
    Popup menus and alert windows live on the desktop, outside the editor: show them
    with ui::showMenu() / setLookAndFeel() so they get this LookAndFeel too. */
class NamiLookAndFeel final : public kotoba::LookAndFeel
{
public:
    NamiLookAndFeel();

    juce::Font getTextButtonFont(juce::TextButton&, int buttonHeight) override;
    /** As kotoba::LookAndFeel, with a smaller side padding when the text would not fit
        (narrow segments such as "1 2 3 4"). */
    void drawButtonText(juce::Graphics&, juce::TextButton&, bool isHighlighted, bool isDown) override;

    void drawAlertBox(juce::Graphics&, juce::AlertWindow&, const juce::Rectangle<int>& textArea,
                      juce::TextLayout&) override;
    juce::Font getAlertWindowTitleFont() override;
    juce::Font getAlertWindowMessageFont() override;
    juce::Font getAlertWindowFont() override;

    void drawPopupMenuSectionHeader(juce::Graphics&, const juce::Rectangle<int>& area,
                                    const juce::String& sectionName) override;
    void drawPopupMenuItem(juce::Graphics&, const juce::Rectangle<int>& area, bool isSeparator, bool isActive,
                           bool isHighlighted, bool isTicked, bool hasSubMenu, const juce::String& text,
                           const juce::String& shortcutKeyText, const juce::Drawable* icon,
                           const juce::Colour* textColour) override;
    juce::Font getPopupMenuFont() override;

private:
    bool valueMenuItem = false; ///< set while the base class draws a value item
};
} // namespace nami::ui
