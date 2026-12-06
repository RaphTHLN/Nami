// Renders UI panels off-screen to PNG, so the look can be reviewed without a
// host (and diffed in CI later). Usage: NamiSnapshot [output-dir]
#include "plugin/PluginProcessor.h"
#include "ui/Materials.h"
#include "ui/NamiLookAndFeel.h"
#include "ui/panels/OscPanel.h"

namespace
{
using namespace nami;

void setParam(NamiProcessor& p, const juce::String& id, float plainValue)
{
    if (auto* param = p.getState().getParameter(id))
        param->setValueNotifyingHost(param->convertTo0to1(plainValue));
}

/** A slice of the instrument: walnut cheek, aluminium frame, one module plate. */
class MockupFrame final : public juce::Component
{
public:
    explicit MockupFrame(NamiProcessor& proc) : panel(proc, 0)
    {
        addAndMakeVisible(panel);
        setSize(static_cast<int>(ui::theme::kWalnutWidth) + 2 * kFrame + ui::OscPanel::kWidth,
                2 * kFrame + ui::OscPanel::kHeight);
    }

    void paint(juce::Graphics& g) override
    {
        using namespace ui;
        const float scale = std::max(1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
        auto b = getLocalBounds().toFloat();
        auto cheek = b.removeFromLeft(theme::kWalnutWidth);
        materials::drawBrushedMetal(g, b, theme::colour::aluminium, 0.22f, scale, 7u);
        materials::drawWalnut(g, cheek, scale, 3u);
        // Shadow the cheek casts onto the frame.
        g.setGradientFill(juce::ColourGradient(juce::Colours::black.withAlpha(0.35f), b.getX(), 0.0f,
                                               juce::Colours::transparentBlack, b.getX() + 7.0f, 0.0f, false));
        g.fillRect(b.withWidth(7.0f));
        const float in = 9.0f;
        materials::drawScrew(g, { b.getX() + in, b.getY() + in }, 8.0f, 0.3f);
        materials::drawScrew(g, { b.getRight() - in, b.getY() + in }, 8.0f, 1.1f);
        materials::drawScrew(g, { b.getX() + in, b.getBottom() - in }, 8.0f, 2.0f);
        materials::drawScrew(g, { b.getRight() - in, b.getBottom() - in }, 8.0f, 0.7f);
    }

    void resized() override
    {
        panel.setBounds(static_cast<int>(ui::theme::kWalnutWidth) + kFrame, kFrame, ui::OscPanel::kWidth,
                        ui::OscPanel::kHeight);
    }

    ui::OscPanel panel;
    static constexpr int kFrame = 18;
};
} // namespace

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::File outDir = argc > 1 ? juce::File::getCurrentWorkingDirectory().getChildFile(argv[1])
                                       : juce::File::getCurrentWorkingDirectory();
    outDir.createDirectory();

    ui::NamiLookAndFeel lnf;
    juce::LookAndFeel::setDefaultLookAndFeel(&lnf);

    // A representative sound: a moving wavetable with a bit of everything.
    NamiProcessor proc;
    setParam(proc, "osc_a_table", 6); // Wavefold
    proc.updateWavetables();
    setParam(proc, "osc_a_wt_pos", 0.3f);
    setParam(proc, "osc_a_level", 0.8f);
    setParam(proc, "osc_a_pan", -0.15f);
    setParam(proc, "osc_a_unison", 7);
    setParam(proc, "osc_a_detune", 0.3f);
    setParam(proc, "osc_a_blend", 0.6f);
    setParam(proc, "osc_a_semi", 7);
    setParam(proc, "osc_a_warp_mode", 2); // Bend +
    setParam(proc, "osc_a_warp_amount", 0.4f);
    setParam(proc, "lfo1_rate", 0.7f);
    setParam(proc, "mod1_source", static_cast<float>(ModSource::Lfo1));
    setParam(proc, "mod1_dest", static_cast<float>(modDestinationIndex(P::OscAWtPos)));
    setParam(proc, "mod1_amount", 0.4f);
    setParam(proc, "mod2_source", static_cast<float>(ModSource::Env2));
    setParam(proc, "mod2_dest", static_cast<float>(modDestinationIndex(P::OscADetune)));
    setParam(proc, "mod2_amount", -0.2f);

    // Run the engine for a moment with a note held so live modulation values exist.
    proc.prepareToPlay(48000.0, 256);
    juce::AudioBuffer<float> buffer(2, 256);
    for (int block = 0; block < 90; ++block)
    {
        juce::MidiBuffer midi;
        if (block == 0)
            midi.addEvent(juce::MidiMessage::noteOn(1, 57, 0.9f), 0);
        proc.processBlock(buffer, midi);
    }

    MockupFrame frame(proc);
    frame.panel.refresh();
    for (float scale : { 1.0f, 2.0f })
    {
        const auto image = frame.createComponentSnapshot(frame.getLocalBounds(), true, scale);
        const auto file = outDir.getChildFile("osc_panel_" + juce::String(juce::roundToInt(scale * 100)) + ".png");
        file.deleteFile();
        juce::FileOutputStream out(file);
        juce::PNGImageFormat().writeImageToStream(image, out);
        std::printf("wrote %s (%dx%d)\n", file.getFullPathName().toRawUTF8(), image.getWidth(), image.getHeight());
    }
    juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
    return 0;
}
