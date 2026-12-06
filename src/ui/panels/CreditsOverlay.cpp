#include "ui/panels/CreditsOverlay.h"
#include "ui/components/Logo.h"

#ifndef NAMI_VERSION_STRING
#define NAMI_VERSION_STRING "dev"
#endif

namespace nami::ui
{
namespace
{
constexpr float kCardWidth = 380.0f;
constexpr float kCardHeight = 500.0f;
constexpr float kLineHeight = 15.0f;
} // namespace

std::vector<CreditsOverlay::Section> CreditsOverlay::sections()
{
    return {
        { "Design & development", { juce::String(juce::CharPointer_UTF8("Rapha\xc3\xabl Thieulen")) } },
        { "Built with",
          { juce::SystemStats::getJUCEVersion() + " (AGPLv3 / JUCE licence)", "Catch2 (BSL-1.0) for the test suite" } },
        { "Typefaces",
          { "Montserrat, The Montserrat Project Authors (SIL OFL 1.1)",
            "Noto Sans Mono, The Noto Project Authors (SIL OFL 1.1)" } },
        { "DSP references",
          { "V. Zavalishin, The Art of VA Filter Design (TPT ladder)", "A. Simper, linear trapezoidal SVF",
            "R. Bristow-Johnson, Audio EQ Cookbook", "P. Kellet, pink noise filter",
            "J.-M. Jot, feedback delay network reverberation" } },
    };
}

CreditsOverlay::CreditsOverlay()
{
    setWantsKeyboardFocus(true);
    setVisible(false);
    close.setTooltip("Close");
    close.onClick = [this] { hide(); };
    addAndMakeVisible(close);
    repoLink.setButtonText("github.com/RaphTHLN/nami");
    repoLink.setURL(juce::URL(kRepositoryUrl));
    repoLink.setFont(theme::font(theme::Face::Label, 11.0f), false, juce::Justification::centredLeft);
    repoLink.setColour(juce::HyperlinkButton::textColourId, theme::colour::accent);
    repoLink.setTooltip(kRepositoryUrl);
    addAndMakeVisible(repoLink);
    setTitle("About Nami");
}

void CreditsOverlay::show()
{
    if (auto* parent = getParentComponent())
        setBounds(parent->getLocalBounds());
    setVisible(true);
    toFront(true);
    grabKeyboardFocus();
}

void CreditsOverlay::hide()
{
    setVisible(false);
}

juce::Rectangle<float> CreditsOverlay::cardBounds() const
{
    const auto b = getLocalBounds().toFloat();
    return juce::Rectangle<float>(std::min(kCardWidth, b.getWidth() - 32.0f), std::min(kCardHeight, b.getHeight() - 32.0f))
        .withCentre(b.getCentre());
}

void CreditsOverlay::resized()
{
    const auto card = cardBounds();
    close.setBounds(juce::Rectangle<float>(card.getRight() - 54.0f, card.getY() + 12.0f, 42.0f, 42.0f).toNearestInt());
    // "Source code" line sits just above the copyright footer (see paint()).
    repoLink.setBounds(card.reduced(28.0f, 16.0f).removeFromBottom(58.0f).removeFromTop(18.0f).withTrimmedLeft(12.0f)
                           .withWidth(220.0f).toNearestInt());
}

void CreditsOverlay::mouseDown(const juce::MouseEvent& e)
{
    if (!cardBounds().contains(e.position))
        hide();
}

bool CreditsOverlay::keyPressed(const juce::KeyPress& k)
{
    if (k == juce::KeyPress::escapeKey)
    {
        hide();
        return true;
    }
    return false;
}

void CreditsOverlay::paint(juce::Graphics& g)
{
    using namespace theme;
    // Frosted veil over the instrument.
    g.fillAll(colour::surface.withAlpha(0.82f));

    const auto card = cardBounds();
    juce::Path cardPath;
    cardPath.addRoundedRectangle(card, kCardRadius);
    materials::raised(g, cardPath, kElevationCard);

    auto area = card.reduced(28.0f, 22.0f);
    Logo::draw(g, area.removeFromTop(56.0f), true);
    area.removeFromTop(6.0f);
    materials::drawText(g, "Wavetable synthesizer", area.removeFromTop(18.0f), juce::Justification::centredLeft,
                        colour::text, Face::Label, 12.0f, false);
    materials::drawText(g, juce::String("Version ") + NAMI_VERSION_STRING, area.removeFromTop(16.0f),
                        juce::Justification::centredLeft, colour::accent, Face::Mono, 11.0f, false);
    area.removeFromTop(10.0f);

    for (const auto& section : sections())
    {
        auto caption = area.removeFromTop(18.0f);
        g.setGradientFill(materials::accentGradient(caption));
        g.fillRoundedRectangle(caption.getX(), caption.getCentreY() - 1.5f, 6.0f, 3.0f, 1.5f);
        materials::drawText(g, section.title, caption.withTrimmedLeft(12.0f), juce::Justification::centredLeft,
                            colour::textDim);
        for (const auto& line : section.lines)
            materials::drawText(g, line, area.removeFromTop(kLineHeight).withTrimmedLeft(12.0f),
                                juce::Justification::centredLeft, colour::textStrong, Face::Label, 11.0f, false);
        area.removeFromTop(8.0f);
    }

    {
        auto footer = card.reduced(28.0f, 16.0f).removeFromBottom(58.0f);
        auto caption = footer.removeFromTop(18.0f).translated(0.0f, -18.0f);
        g.setGradientFill(materials::accentGradient(caption));
        g.fillRoundedRectangle(caption.getX(), caption.getCentreY() - 1.5f, 6.0f, 3.0f, 1.5f);
        materials::drawText(g, "Source code", caption.withTrimmedLeft(12.0f), juce::Justification::centredLeft,
                            colour::textDim);
    }
    materials::drawText(g, juce::CharPointer_UTF8("\xc2\xa9 2026 Nami. All rights reserved."),
                        card.reduced(28.0f, 16.0f).removeFromBottom(16.0f), juce::Justification::centredLeft,
                        colour::textDim, Face::Label, 10.0f, false);
}
} // namespace nami::ui
