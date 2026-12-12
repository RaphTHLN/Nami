#include "ui/panels/CreditsOverlay.h"

#ifndef NAMI_VERSION_STRING
#define NAMI_VERSION_STRING "dev"
#endif

namespace nami::ui
{
namespace
{
constexpr float kCardWidth = 500.0f;
constexpr float kCardHeight = 540.0f;
constexpr float kLineHeight = 18.0f;
constexpr float kCaptionHeight = 20.0f;
} // namespace

std::vector<CreditsOverlay::Section> CreditsOverlay::sections()
{
    return {
        { "Design & development", { "Kotoba Audio" } },
        { "Built with",
          { juce::SystemStats::getJUCEVersion() + " (AGPLv3 / JUCE licence)", "Catch2 (BSL-1.0) for the test suite" } },
        { "Typefaces",
          { "Unageo, The Unageo Project Authors (SIL OFL 1.1)",
            "JetBrains Mono, The JetBrains Mono Project Authors (SIL OFL 1.1)",
            "Kotoba Kana, from Noto Sans CJK JP (SIL OFL 1.1)" } },
        { "DSP references",
          { "V. Zavalishin, The Art of VA Filter Design (TPT ladder)", "A. Simper, linear trapezoidal SVF",
            "R. Bristow-Johnson, Audio EQ Cookbook", "P. Kellet, pink noise filter",
            "J.-M. Jot, feedback delay network reverberation" } },
    };
}

CreditsOverlay::CreditsOverlay()
    : identity("Nami", juce::String(juce::CharPointer_UTF8("\xe3\x83\x8a\xe3\x83\x9f")), "v" NAMI_VERSION_STRING)
{
    setWantsKeyboardFocus(true);
    setVisible(false);
    identity.setInterceptsMouseClicks(false, true);
    addAndMakeVisible(identity);
    kotoba::setVariant(close, kotoba::ButtonVariant::ghost);
    close.onClick = [this] { hide(); };
    identity.addAndMakeVisible(close);
    repoLink.setButtonText("github.com/kotoba-audio/Nami");
    repoLink.setURL(juce::URL(kRepositoryUrl));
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
    auto card = cardBounds().reduced(1.0f);
    identity.setBounds(card.removeFromTop(static_cast<float>(kotoba::PluginHeader::preferredHeight)).toNearestInt());
    const auto c = identity.getContentArea();
    close.setBounds(c.withLeft(c.getRight() - kotoba::size::controlHeight)
                        .withSizeKeepingCentre(kotoba::size::controlHeight, kotoba::size::controlHeight));

    repoLink.setFont(kotoba::fontFor(*this, kotoba::type::body), true, juce::Justification::centredLeft);
    // "Source code" link sits just above the copyright footer (see paint()).
    auto body = card.reduced(28.0f, 18.0f);
    body.removeFromBottom(kLineHeight + 8.0f);
    repoLink.setBounds(body.removeFromBottom(kLineHeight).withWidth(260.0f).toNearestInt());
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
    const auto& p = kotoba::paletteFor(*this);
    g.fillAll(p.scrim);

    const auto card = cardBounds();
    g.setColour(p.bg);
    g.fillRect(card);
    g.setColour(p.frame);
    g.drawRect(card, static_cast<float>(kotoba::size::border));

    auto area = card.reduced(28.0f, 18.0f).withTrimmedTop(static_cast<float>(kotoba::PluginHeader::preferredHeight));
    theme::drawText(g, *this, "Wavetable synthesizer", area.removeFromTop(kLineHeight + 4.0f),
                    juce::Justification::centredLeft, p.text, kotoba::type::body);
    area.removeFromTop(8.0f);

    for (const auto& section : sections())
    {
        theme::drawText(g, *this, section.title, area.removeFromTop(kCaptionHeight), juce::Justification::centredLeft,
                        p.textMuted, kotoba::type::caption);
        for (const auto& line : section.lines)
            theme::drawText(g, *this, line, area.removeFromTop(kLineHeight), juce::Justification::centredLeft, p.text,
                            kotoba::type::body);
        area.removeFromTop(10.0f);
    }

    auto footer = card.reduced(28.0f, 18.0f);
    const auto copyright = footer.removeFromBottom(kLineHeight);
    footer.removeFromBottom(8.0f + kLineHeight);
    theme::drawText(g, *this, "Source code", footer.removeFromBottom(kCaptionHeight), juce::Justification::centredLeft,
                    p.textMuted, kotoba::type::caption);
    theme::drawText(g, *this, juce::CharPointer_UTF8("\xc2\xa9 2026 Kotoba Audio. All rights reserved."), copyright,
                    juce::Justification::centredLeft, p.textMuted, kotoba::type::body);
}
} // namespace nami::ui
