// Renders UI panels off-screen to PNG, so the look can be reviewed without a
// host (and diffed in CI later). Usage: NamiSnapshot [output-dir]
#include "plugin/PluginProcessor.h"
#include "ui/Materials.h"
#include "ui/NamiLookAndFeel.h"
#include "ui/panels/OscPanel.h"
#include "plugin/PluginEditor.h"

namespace
{
using namespace nami;

void setParam(NamiProcessor& p, const juce::String& id, float plainValue)
{
    if (auto* param = p.getState().getParameter(id))
        param->setValueNotifyingHost(param->convertTo0to1(plainValue));
}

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

    std::unique_ptr<NamiEditor> editor(dynamic_cast<NamiEditor*>(proc.createEditor()));
    auto write = [&](const juce::String& name, float scale) {
        const auto image = editor->createComponentSnapshot(editor->getLocalBounds(), true, scale);
        const auto file = outDir.getChildFile(name + "_" + juce::String(juce::roundToInt(scale * 100)) + ".png");
        file.deleteFile();
        juce::FileOutputStream out(file);
        juce::PNGImageFormat().writeImageToStream(image, out);
        std::printf("wrote %s (%dx%d)\n", file.getFullPathName().toRawUTF8(), image.getWidth(), image.getHeight());
    };
    editor->setScale(1.0f);
    editor->refreshAll();
    write("editor", 1.0f);
    write("editor", 2.0f);
    editor->setPage(NamiEditor::MatrixPage, false);
    write("matrix", 1.0f);
    editor->setPage(NamiEditor::FxPage, false);
    write("fx", 1.0f);
    editor->setPage(NamiEditor::SynthPage, false);
    editor->showPresetBrowser(true);
    write("presets", 1.0f);
    editor->showPresetBrowser(false);
    editor->showCredits(true);
    write("credits", 1.0f);
    editor.reset();
    juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
    return 0;
}
