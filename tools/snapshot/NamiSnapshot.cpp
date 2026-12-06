// Renders UI panels off-screen to PNG, so the look can be reviewed without a
// host (and diffed in CI later). Usage: NamiSnapshot [output-dir]
#include "plugin/PluginProcessor.h"
#include "ui/Materials.h"
#include "ui/NamiLookAndFeel.h"
#include "ui/panels/OscPanel.h"
#include "plugin/PluginEditor.h"
#include "DemoState.h"

namespace
{
using namespace nami;

} // namespace

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::File outDir = argc > 1 ? juce::File::getCurrentWorkingDirectory().getChildFile(argv[1])
                                       : juce::File::getCurrentWorkingDirectory();
    outDir.createDirectory();

    ui::NamiLookAndFeel lnf;
    juce::LookAndFeel::setDefaultLookAndFeel(&lnf);

    NamiProcessor proc;
    tools::setUpDemoSound(proc);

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
