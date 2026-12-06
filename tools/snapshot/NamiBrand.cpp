// Renders the brand assets (README banner, social preview, app icon) with the
// plug-in's own drawing code, so they always match the UI.
// Usage: NamiBrand [output-dir]
#include "DemoState.h"
#include "plugin/PluginEditor.h"
#include "ui/Materials.h"
#include "ui/NamiLookAndFeel.h"
#include "ui/components/Logo.h"

namespace
{
using namespace nami;
using namespace nami::ui;
using namespace nami::ui::theme;

constexpr float kRenderScale = 2.0f; // every asset is written at 2x for HiDPI screens

void save(const juce::Image& img, const juce::File& file)
{
    file.deleteFile();
    juce::FileOutputStream out(file);
    juce::PNGImageFormat().writeImageToStream(img, out);
    std::printf("wrote %s (%dx%d)\n", file.getFullPathName().toRawUTF8(), img.getWidth(), img.getHeight());
}

/** A morphing wave field: ghost frames receding in depth, one glowing frame in front. */
void drawWaveField(juce::Graphics& g, juce::Rectangle<float> area, float glowFrame)
{
    constexpr int frames = 26, points = 220;
    auto wave = [](float x, float morph) {
        // Sine morphing into a folded, harmonically richer shape.
        const float s = std::sin(x * juce::MathConstants<float>::twoPi * 2.0f);
        const float fold = std::sin(s * (1.0f + morph * 4.0f));
        const float env = 0.55f + 0.45f * std::sin(x * juce::MathConstants<float>::pi);
        return env * ((1.0f - morph) * s + morph * fold);
    };
    auto pathFor = [&](float morph, float depth) {
        juce::Path p;
        const float w = area.getWidth() * (1.0f - 0.25f * depth);
        const float x0 = area.getX() + area.getWidth() * 0.12f * depth;
        const float y0 = area.getCentreY() - area.getHeight() * 0.35f * depth;
        const float amp = area.getHeight() * 0.32f * (1.0f - 0.35f * depth);
        for (int i = 0; i <= points; ++i)
        {
            const float x = static_cast<float>(i) / points;
            const juce::Point<float> pt { x0 + w * x, y0 - wave(x, morph) * amp };
            i == 0 ? p.startNewSubPath(pt) : p.lineTo(pt);
        }
        return p;
    };
    for (int k = frames - 1; k >= 0; --k)
    {
        const float depth = static_cast<float>(k) / (frames - 1);
        g.setColour(colour::traceGhost.withAlpha(0.10f + 0.22f * (1.0f - depth)));
        g.strokePath(pathFor(depth, depth), juce::PathStrokeType(1.1f));
    }
    const auto front = pathFor(glowFrame, glowFrame);
    materials::strokeWithGlow(g, front, colour::accent.interpolatedWith(colour::accent2, 0.5f), 0.0f, 16.0f, 0.35f);
    g.setGradientFill(materials::accentGradient(front.getBounds()));
    g.strokePath(front, juce::PathStrokeType(3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

/** Raised rounded card holding a (high-resolution) screenshot. */
void drawScreenshotCard(juce::Graphics& g, const juce::Image& shot, juce::Rectangle<float> card)
{
    juce::Path frame;
    frame.addRoundedRectangle(card, 20.0f);
    materials::raised(g, frame, 12.0f);
    const auto inner = card.reduced(8.0f);
    juce::Path clip;
    clip.addRoundedRectangle(inner, 14.0f);
    juce::Graphics::ScopedSaveState s(g);
    g.reduceClipRegion(clip);
    g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
    g.setOpacity(1.0f);
    g.drawImage(shot, inner, juce::RectanglePlacement::fillDestination | juce::RectanglePlacement::xLeft
                                 | juce::RectanglePlacement::yTop);
}

/** Raised pill with a caption (format / platform chips). */
float drawChip(juce::Graphics& g, juce::Point<float> topLeft, const juce::String& text, bool accent = false)
{
    const auto f = font(Face::Title, 14.0f);
    const float w = juce::GlyphArrangement::getStringWidth(f, text) + 34.0f;
    const auto r = juce::Rectangle<float>(topLeft.x, topLeft.y, w, 36.0f);
    juce::Path p;
    p.addRoundedRectangle(r, 18.0f);
    materials::raised(g, p, 4.0f, true);
    materials::drawText(g, text, r, juce::Justification::centred, accent ? colour::accent : colour::text, Face::Title,
                        14.0f, false);
    return w;
}

juce::Image canvas(int w, int h, juce::Graphics*& gOut, std::unique_ptr<juce::Graphics>& holder)
{
    juce::Image img(juce::Image::ARGB, juce::roundToInt(w * kRenderScale), juce::roundToInt(h * kRenderScale), true);
    holder = std::make_unique<juce::Graphics>(img);
    holder->addTransform(juce::AffineTransform::scale(kRenderScale));
    gOut = holder.get();
    materials::drawBackdrop(*gOut, { 0.0f, 0.0f, static_cast<float>(w), static_cast<float>(h) });
    return img;
}

void textBlock(juce::Graphics& g, juce::Rectangle<float> area, float logoH)
{
    Logo::draw(g, area.removeFromTop(logoH), true);
    area.removeFromTop(18.0f);
    materials::drawText(g, "Polyphonic wavetable synthesizer", area.removeFromTop(34.0f), juce::Justification::centredLeft,
                        colour::textStrong, Face::Title, 26.0f, false);
    area.removeFromTop(4.0f);
    materials::drawText(g, "Two morphing oscillators, drawable LFOs, a 32-slot matrix and nine effects.",
                        area.removeFromTop(24.0f), juce::Justification::centredLeft, colour::text, Face::Label, 15.0f, false);
    area.removeFromTop(22.0f);
    float x = area.getX();
    for (const auto* chip : { "VST3", "AU", "Standalone" })
        x += drawChip(g, { x, area.getY() }, chip, true) + 12.0f;
    drawChip(g, { x, area.getY() }, juce::CharPointer_UTF8("Windows \xc2\xb7 macOS \xc2\xb7 Linux"));
}
} // namespace

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::File outDir = argc > 1 ? juce::File::getCurrentWorkingDirectory().getChildFile(argv[1])
                                       : juce::File::getCurrentWorkingDirectory();
    outDir.createDirectory();

    NamiLookAndFeel lnf;
    juce::LookAndFeel::setDefaultLookAndFeel(&lnf);

    NamiProcessor proc;
    tools::setUpDemoSound(proc);
    std::unique_ptr<NamiEditor> editor(dynamic_cast<NamiEditor*>(proc.createEditor()));
    editor->setScale(1.0f);
    editor->refreshAll();
    const auto shot = editor->createComponentSnapshot(editor->getLocalBounds(), true, 2.0f);

    juce::Graphics* g = nullptr;
    std::unique_ptr<juce::Graphics> holder;

    // ---- README banner: 1280 x 400 ----------------------------------------------------
    {
        auto img = canvas(1280, 400, g, holder);
        drawWaveField(*g, { -40.0f, 318.0f, 800.0f, 150.0f }, 0.35f);
        drawScreenshotCard(*g, shot, { 760.0f, 52.0f, 600.0f, 600.0f * kDesignHeight / kDesignWidth });
        textBlock(*g, { 72.0f, 40.0f, 660.0f, 300.0f }, 90.0f);
        holder.reset();
        save(img, outDir.getChildFile("banner.png"));
    }

    // ---- Social preview (GitHub "Open Graph" image): 1280 x 640 --------------------------
    {
        auto img = canvas(1280, 640, g, holder);
        drawWaveField(*g, { -40.0f, 430.0f, 760.0f, 260.0f }, 0.55f);
        drawScreenshotCard(*g, shot, { 690.0f, 110.0f, 560.0f, 560.0f * kDesignHeight / kDesignWidth });
        textBlock(*g, { 72.0f, 150.0f, 600.0f, 300.0f }, 104.0f);
        holder.reset();
        save(img, outDir.getChildFile("social-preview.png"));
    }

    // ---- App icon: 1024 x 1024 (and 256) --------------------------------------------------
    {
        juce::Image img(juce::Image::ARGB, 1024, 1024, true);
        {
            juce::Graphics ig(img);
            const auto tile = juce::Rectangle<float>(0.0f, 0.0f, 1024.0f, 1024.0f).reduced(64.0f);
            juce::Path squircle;
            squircle.addRoundedRectangle(tile, tile.getWidth() * 0.23f);
            materials::raised(ig, squircle, 22.0f);
            ig.saveState();
            ig.reduceClipRegion(squircle);
            materials::drawBackdrop(ig, tile);
            ig.restoreState();
            Logo::drawEmblem(ig, tile.reduced(tile.getWidth() * 0.08f));
        }
        save(img, outDir.getChildFile("icon-1024.png"));
        save(img.rescaled(256, 256, juce::Graphics::highResamplingQuality), outDir.getChildFile("icon-256.png"));
    }

    editor.reset();
    juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
    return 0;
}
