#pragma once

#include "ui/components/Logo.h"
#include "ui/panels/PresetBrowser.h"

namespace nami::ui
{
/** Stereo output meter: two inset slots, peak with smooth fall, red above 0 dBFS. */
class VuMeter final : public juce::Component
{
public:
    explicit VuMeter(NamiProcessor& p) : processor(p)
    {
        setInterceptsMouseClicks(false, false);
        setTitle("Output level");
    }
    void refresh();
    void paint(juce::Graphics&) override;

private:
    NamiProcessor& processor;
    std::array<float, 2> level {}; ///< displayed, dB
};

/** Top bar: logo, page tabs, preset bar, master volume + meter, zoom, credits. */
class HeaderBar final : public juce::Component
{
public:
    HeaderBar(NamiProcessor&, PresetController&);
    void refresh();
    void resized() override;

    TabStrip pages { { "Synth", "Matrix", "FX" }, "Page" };
    PresetBar presetBar;
    juce::TextButton zoom { "100 %" }, credits { "i" };

private:
    NamiProcessor& processor;
    Logo logo;
    BoundKnob master;
    VuMeter meter;
    int slowCounter = 0;
};
} // namespace nami::ui
