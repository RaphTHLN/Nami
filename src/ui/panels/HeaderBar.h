#pragma once

#include "ui/panels/PresetBrowser.h"

namespace nami::ui
{
/** Top bar: the Kotoba plug-in header ("NAMI ナミ" + version) holding the page
    tabs, the preset bar, master volume, output meters, zoom and credits. */
class HeaderBar final : public kotoba::PluginHeader
{
public:
    HeaderBar(NamiProcessor&, PresetController&);
    void refresh();
    void resized() override;

    TabStrip pages { { "Synth", "Matrix", "FX" }, "Page" };
    PresetBar presetBar;
    juce::TextButton zoom { "100 %" };
    IconButton credits { theme::Icon::Info, "About Nami / credits" };

private:
    NamiProcessor& processor;
    BoundKnob master;
    /** Output level, left / right: green segments, red above 0 dBFS (clipping). */
    std::array<kotoba::Meter, 2> meters { kotoba::Meter(kotoba::Meter::Orientation::horizontal, 16),
                                          kotoba::Meter(kotoba::Meter::Orientation::horizontal, 16) };
    std::array<float, 2> level { -100.0f, -100.0f }; ///< displayed, dB (fast attack, smooth fall)
    int slowCounter = 0;
};
} // namespace nami::ui
