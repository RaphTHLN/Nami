#pragma once

#include "plugin/PluginProcessor.h"
#include "ui/NamiLookAndFeel.h"
#include "ui/panels/CreditsOverlay.h"
#include "ui/panels/FxPanel.h"
#include "ui/panels/HeaderBar.h"
#include "ui/panels/KeyboardPanel.h"
#include "ui/panels/MatrixPanel.h"
#include "ui/panels/OscPanel.h"
#include "ui/panels/SynthPanels.h"

namespace nami
{
/** The editor, in the Kotoba Audio design system (module kotoba_ui). Everything
    is laid out on a fixed design canvas (theme::kDesignWidth x kDesignHeight) and
    scaled with one transform, so the window resizes from 75 % to 200 % with a
    fixed aspect ratio. Pages: Synth (oscillators, sub, noise, filter, envelopes,
    LFOs, macros), Matrix, FX; the keyboard strip and the header stay visible. */
class NamiEditor final : public juce::AudioProcessorEditor, public juce::DragAndDropContainer, private juce::Timer
{
public:
    explicit NamiEditor(NamiProcessor&);
    ~NamiEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;

    enum Page
    {
        SynthPage = 0,
        MatrixPage,
        FxPage
    };
    void setPage(int page, bool animate = true);
    void showCredits(bool shouldShow);
    void showPresetBrowser(bool shouldShow);
    void setScale(float scale);
    /** Pulls every live value once (the timer does it at 60 Hz). */
    void refreshAll();

private:
    void timerCallback() override { refreshAll(); }
    void showZoomMenu();
    static float fittingScale(float wanted);

    struct Canvas final : juce::Component
    {
        void paint(juce::Graphics& g) override;
    };

    NamiProcessor& processor;
    /** Declared before every component. It holds the shared kotoba::FontLibrary
        (a SharedResourcePointer: no static typeface), released with the last editor. */
    ui::NamiLookAndFeel lookAndFeel;
    juce::TooltipWindow tooltips { this, 600 };
    ui::PresetController presets { processor };

    Canvas canvas;
    ui::HeaderBar header { processor, presets };
    juce::Component synthPage, matrixPage, fxPage;
    ui::OscPanel oscA { processor, 0 }, oscB { processor, 1 };
    ui::SubPanel sub { processor };
    ui::NoisePanel noise { processor };
    ui::FilterPanel filter { processor };
    ui::EnvPanel envelopes { processor };
    ui::LfoPanel lfos { processor };
    ui::MacroPanel macros { processor };
    ui::MatrixPanel matrix { processor };
    ui::FxPanel fx { processor };
    ui::KeyboardPanel keyboard { processor };
    ui::PresetBrowser browser { processor, presets };
    ui::CreditsOverlay credits;

    int page = SynthPage;
    float scale = 1.0f;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(NamiEditor)
};
} // namespace nami
