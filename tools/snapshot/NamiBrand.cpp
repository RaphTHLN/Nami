// Renders the brand assets (README banner, social preview, app icon) with the
// Kotoba Audio design system (kotoba_ui), so they always match the UI.
// Usage: NamiBrand [output-dir]
#include "DemoState.h"
#include "plugin/PluginEditor.h"
#include "ui/NamiLookAndFeel.h"

namespace
{
using namespace nami;
using namespace nami::ui;

constexpr float kRenderScale = 2.0f; // every asset is written at 2x for HiDPI screens

kotoba::Palette palette()
{
    return kotoba::Palette::forTheme(kotoba::Theme::light);
}

void save(const juce::Image& img, const juce::File& file)
{
    file.deleteFile();
    juce::FileOutputStream out(file);
    juce::PNGImageFormat().writeImageToStream(img, out);
    std::printf("wrote %s (%dx%d)\n", file.getFullPathName().toRawUTF8(), img.getWidth(), img.getHeight());
}

kotoba::TextStyle sized(kotoba::TextStyle style, float size)
{
    style.size = size;
    return style;
}

/** Draws a run of text at `x` on `baseline`, returns its width. */
float run(juce::Graphics& g, const kotoba::FontLibrary& fonts, const juce::String& text, const kotoba::TextStyle& style,
          float x, float baseline, juce::Colour colour)
{
    const auto f = fonts.font(style);
    const auto t = kotoba::applyCase(text, style);
    g.setColour(colour);
    g.setFont(f);
    g.drawSingleLineText(t, juce::roundToInt(x), juce::roundToInt(baseline));
    return juce::GlyphArrangement::getStringWidth(f, t);
}

/** A morphing wave field: ghost frames receding in depth (grey), one ink frame in front. */
void drawWaveField(juce::Graphics& g, juce::Rectangle<float> area, float front)
{
    constexpr int frames = 26, points = 220;
    auto wave = [](float x, float morph) {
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
        g.setColour(palette().textMuted.withAlpha(0.10f + 0.25f * (1.0f - depth)));
        g.strokePath(pathFor(depth, depth), juce::PathStrokeType(1.0f));
    }
    g.setColour(palette().value);
    g.strokePath(pathFor(front, front), juce::PathStrokeType(2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

/** Screenshot in an ink frame. */
void drawScreenshot(juce::Graphics& g, const juce::Image& shot, juce::Rectangle<float> frame)
{
    g.setColour(palette().bg);
    g.fillRect(frame);
    g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
    g.drawImage(shot, frame.reduced(1.0f), juce::RectanglePlacement::fillDestination | juce::RectanglePlacement::xLeft
                                               | juce::RectanglePlacement::yTop);
    g.setColour(palette().frame);
    g.drawRect(frame, 1.0f);
}

/** Outline tag ("VST3", "AU"...), like a kotoba outline button. */
float drawTag(juce::Graphics& g, const kotoba::FontLibrary& fonts, juce::Point<float> topLeft, const juce::String& text)
{
    const auto style = kotoba::type::button;
    const float w = juce::GlyphArrangement::getStringWidth(fonts.font(style), kotoba::applyCase(text, style)) + 32.0f;
    const auto r = juce::Rectangle<float>(topLeft.x, topLeft.y, w, static_cast<float>(kotoba::size::controlHeight));
    g.setColour(palette().frame);
    g.drawRect(r, 1.0f);
    g.setColour(palette().text);
    g.setFont(fonts.font(style));
    g.drawText(kotoba::applyCase(text, style), r, juce::Justification::centred);
    return w;
}

juce::Image canvas(int w, int h, juce::Graphics*& gOut, std::unique_ptr<juce::Graphics>& holder)
{
    juce::Image img(juce::Image::ARGB, juce::roundToInt(w * kRenderScale), juce::roundToInt(h * kRenderScale), true);
    holder = std::make_unique<juce::Graphics>(img);
    holder->addTransform(juce::AffineTransform::scale(kRenderScale));
    gOut = holder.get();
    gOut->fillAll(palette().bg);
    return img;
}

void textBlock(juce::Graphics& g, const kotoba::FontLibrary& fonts, juce::Rectangle<float> area, float nameSize)
{
    const auto& p = palette();
    // Identity: the Kotoba Audio wordmark above NAME + katakana (a K mark right next to
    // the name would read "K NAMI"; same layout as the other Kotoba plug-in banners).
    const float wordmarkH = nameSize * 0.17f;
    kotoba::logo::drawWordmark(g, { area.getX(), area.getY(), nameSize * 4.0f, wordmarkH }, p.text,
                               juce::RectanglePlacement::xLeft | juce::RectanglePlacement::yTop);
    const float baseline = area.getY() + wordmarkH + nameSize * 0.2f + nameSize;
    float x = area.getX();
    x += run(g, fonts, "Nami", sized(kotoba::type::display, nameSize), x, baseline, p.text) + nameSize * 0.4f;
    run(g, fonts, juce::String(juce::CharPointer_UTF8("\xe3\x83\x8a\xe3\x83\x9f")), sized(kotoba::type::kana, nameSize), x,
        baseline, p.text);

    float y = baseline + nameSize * 0.75f;
    run(g, fonts, "Polyphonic wavetable synthesizer", sized(kotoba::type::heading, 24.0f), area.getX(), y, p.text);
    y += 32.0f;
    run(g, fonts, "Two morphing oscillators, drawable LFOs, a 32-slot matrix and nine effects.",
        sized(kotoba::type::body, 17.0f), area.getX(), y, p.textMuted);
    y += 26.0f;
    float tx = area.getX();
    for (const auto* tag : { "VST3", "AU", "Standalone" })
        tx += drawTag(g, fonts, { tx, y }, tag) + 10.0f;
    drawTag(g, fonts, { tx + 10.0f, y }, juce::CharPointer_UTF8("Windows \xc2\xb7 macOS \xc2\xb7 Linux"));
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
    const auto& fonts = lnf.fontLibrary();

    NamiProcessor proc;
    tools::setUpDemoSound(proc);
    std::unique_ptr<NamiEditor> editor(dynamic_cast<NamiEditor*>(proc.createEditor()));
    editor->setScale(1.0f);
    editor->refreshAll();
    const auto shot = editor->createComponentSnapshot(editor->getLocalBounds(), true, 2.0f);
    constexpr float aspect = static_cast<float>(theme::kDesignHeight) / theme::kDesignWidth;

    juce::Graphics* g = nullptr;
    std::unique_ptr<juce::Graphics> holder;

    // ---- README banner: 1280 x 400 ----------------------------------------------------
    {
        auto img = canvas(1280, 400, g, holder);
        drawWaveField(*g, { -40.0f, 300.0f, 760.0f, 110.0f }, 0.35f);
        drawScreenshot(*g, shot, { 760.0f, 48.0f, 600.0f, 600.0f * aspect });
        textBlock(*g, fonts, { 72.0f, 56.0f, 660.0f, 300.0f }, 64.0f);
        holder.reset();
        save(img, outDir.getChildFile("banner.png"));
    }

    // ---- Social preview (GitHub "Open Graph" image): 1280 x 640 --------------------------
    {
        auto img = canvas(1280, 640, g, holder);
        drawWaveField(*g, { -40.0f, 440.0f, 760.0f, 240.0f }, 0.55f);
        drawScreenshot(*g, shot, { 700.0f, 110.0f, 560.0f, 560.0f * aspect });
        textBlock(*g, fonts, { 72.0f, 150.0f, 600.0f, 300.0f }, 76.0f);
        holder.reset();
        save(img, outDir.getChildFile("social-preview.png"));
    }

    // ---- App icon: 1024 x 1024 (and 256): the katakana name in ink on the paper tile,
    // same tile as the Kotoba Audio app icon. -------------------------------------------
    {
        juce::Image img(juce::Image::ARGB, 1024, 1024, true);
        {
            juce::Graphics ig(img);
            const auto tile = juce::Rectangle<float>(0.0f, 0.0f, 1024.0f, 1024.0f);
            ig.setColour(palette().bg);
            ig.fillRoundedRectangle(tile, 200.0f); // app-icon tile, as assets/brand/kotoba-app-icon.svg
            auto kana = kotoba::type::kana;
            kana.weight = 700;
            kana.size = 300.0f;
            juce::GlyphArrangement ga;
            ga.addLineOfText(fonts.font(kana), juce::String(juce::CharPointer_UTF8("\xe3\x83\x8a\xe3\x83\x9f")), 0.0f, 0.0f);
            juce::Path text;
            ga.createPath(text);
            const auto target = tile.reduced(190.0f, 300.0f);
            ig.setColour(palette().text);
            ig.fillPath(text, text.getTransformToScaleToFit(target, true));
        }
        save(img, outDir.getChildFile("icon-1024.png"));
        save(img.rescaled(256, 256, juce::Graphics::highResamplingQuality), outDir.getChildFile("icon-256.png"));
    }

    editor.reset();
    juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
    return 0;
}
