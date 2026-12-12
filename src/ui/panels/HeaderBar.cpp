#include "ui/panels/HeaderBar.h"

#ifndef NAMI_VERSION_STRING
#define NAMI_VERSION_STRING "dev"
#endif

namespace nami::ui
{
HeaderBar::HeaderBar(NamiProcessor& p, PresetController& c)
    : kotoba::PluginHeader("Nami", juce::String(juce::CharPointer_UTF8("\xe3\x83\x8a\xe3\x83\x9f")),
                           "v" NAMI_VERSION_STRING),
      presetBar(p, c), processor(p)
{
    master = makeKnob(p.getState(), P::MasterVolume, "Master", Knob::Size::Small);
    master.knob->setLayout(Knob::Layout::Inline);
    zoom.setTooltip("Interface size");
    credits.setTitle("Credits");
    for (auto& m : meters)
    {
        m.setRange(-48.0f, 6.0f);
        m.setWarningDb(0.0f);
        m.setTitle("Output level");
        addAndMakeVisible(m);
    }
    for (juce::Component* comp : std::initializer_list<juce::Component*> { &pages, &presetBar, master.knob.get(), &zoom,
                                                                            &credits })
        addAndMakeVisible(comp);
    juce::Component::setTitle("Header");
    setFocusContainerType(FocusContainerType::focusContainer);
}

void HeaderBar::refresh()
{
    for (size_t ch = 0; ch < 2; ++ch)
    {
        const float db = juce::Decibels::gainToDecibels(processor.getOutputPeak(static_cast<int>(ch)), -100.0f);
        auto& l = level[ch];
        l = db > l ? db : std::max(db, l - 1.2f); // ~70 dB/s fall at 60 fps
        meters[ch].setLevelDb(l);
    }
    if (++slowCounter >= 15) // preset name / favourite: a few times a second is plenty
    {
        slowCounter = 0;
        presetBar.refresh();
    }
}

void HeaderBar::resized()
{
    const auto content = getContentArea();
    auto b = content.withSizeKeepingCentre(content.getWidth(), kotoba::size::controlHeight);
    credits.setBounds(b.removeFromRight(b.getHeight()));
    b.removeFromRight(kotoba::space::sm);
    zoom.setBounds(b.removeFromRight(72));
    b.removeFromRight(kotoba::space::lg);
    auto meterArea = b.removeFromRight(84);
    meters[0].setBounds(meterArea.removeFromTop(13));
    meters[1].setBounds(meterArea.removeFromBottom(13));
    b.removeFromRight(kotoba::space::md);
    master.knob->setBounds(b.removeFromRight(98).withSizeKeepingCentre(98, 40));
    b.removeFromRight(kotoba::space::lg);
    pages.setBounds(b.removeFromLeft(222));
    b.removeFromLeft(kotoba::space::lg);
    presetBar.setBounds(b);
}
} // namespace nami::ui
