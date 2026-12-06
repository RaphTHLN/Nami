#include "ui/panels/HeaderBar.h"

namespace nami::ui
{
using namespace theme;

void VuMeter::refresh()
{
    bool changed = false;
    for (int ch = 0; ch < 2; ++ch)
    {
        const float db = juce::Decibels::gainToDecibels(processor.getOutputPeak(ch), -60.0f);
        auto& l = level[static_cast<size_t>(ch)];
        const float next = db > l ? db : std::max(db, l - 1.2f); // ~70 dB/s fall at 60 fps
        if (std::abs(next - l) > 0.05f)
        {
            l = next;
            changed = true;
        }
    }
    if (changed)
        repaint();
}

void VuMeter::paint(juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced(2.0f, 4.0f);
    const float w = (b.getWidth() - 4.0f) * 0.5f;
    for (int ch = 0; ch < 2; ++ch)
    {
        const auto slot = b.removeFromLeft(w);
        b.removeFromLeft(4.0f);
        materials::insetRounded(g, slot, w * 0.5f, 2.0f);
        const float norm = juce::jmap(std::clamp(level[static_cast<size_t>(ch)], -48.0f, 6.0f), -48.0f, 6.0f, 0.0f, 1.0f);
        if (norm <= 0.0f)
            continue;
        const auto inner = slot.reduced(2.0f);
        const auto lit = inner.withTrimmedTop(inner.getHeight() * (1.0f - norm));
        juce::ColourGradient grad(colour::accent, inner.getX(), inner.getBottom(), colour::accent2, inner.getX(),
                                  inner.getY() + inner.getHeight() * 0.15f, false);
        grad.addColour(0.9, colour::warn);
        g.setGradientFill(level[static_cast<size_t>(ch)] > 0.0f ? juce::ColourGradient(colour::danger, 0, 0, colour::danger, 0, 1, false) : grad);
        g.fillRoundedRectangle(lit, (w - 4.0f) * 0.5f);
    }
}

// ====================================================================================
HeaderBar::HeaderBar(NamiProcessor& p, PresetController& c) : presetBar(p, c), processor(p), meter(p)
{
    master = makeKnob(p.getState(), P::MasterVolume, "Master", Knob::Size::Small);
    zoom.setTooltip("Interface size");
    credits.setTooltip("About Nami / credits");
    credits.setTitle("Credits");
    for (juce::Component* comp : std::initializer_list<juce::Component*> { &logo, &pages, &presetBar, master.knob.get(),
                                                                            &meter, &zoom, &credits })
        addAndMakeVisible(comp);
    setTitle("Header");
    setFocusContainerType(FocusContainerType::focusContainer);
}

void HeaderBar::refresh()
{
    meter.refresh();
    if (++slowCounter >= 15) // preset name / favourite: a few times a second is plenty
    {
        slowCounter = 0;
        presetBar.refresh();
    }
}

void HeaderBar::resized()
{
    auto b = getLocalBounds().reduced(20, 8);
    logo.setBounds(b.removeFromLeft(150).reduced(0, 2));
    b.removeFromLeft(16);
    pages.setBounds(b.removeFromLeft(246).withSizeKeepingCentre(246, 42));
    credits.setBounds(b.removeFromRight(46).withSizeKeepingCentre(46, 42));
    b.removeFromRight(4);
    zoom.setBounds(b.removeFromRight(82).withSizeKeepingCentre(82, 42));
    b.removeFromRight(16);
    meter.setBounds(b.removeFromRight(26));
    b.removeFromRight(2);
    master.knob->setBounds(b.removeFromRight(62).withSizeKeepingCentre(62, 56));
    b.removeFromRight(24);
    b.removeFromLeft(24);
    presetBar.setBounds(b.withSizeKeepingCentre(b.getWidth(), 44));
}
} // namespace nami::ui
