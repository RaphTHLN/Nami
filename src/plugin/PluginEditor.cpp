#include "plugin/PluginEditor.h"

namespace nami
{
using namespace ui;

namespace
{
constexpr int kW = theme::kDesignWidth, kH = theme::kDesignHeight;
constexpr int kHeaderH = kotoba::PluginHeader::preferredHeight;
constexpr int kMargin = 16, kGap = kotoba::space::md;
constexpr int kKeyboardH = 100;
/** Area of the pages, between the header and the keyboard strip. */
const juce::Rectangle<int> kPageArea { kMargin, kHeaderH + kGap, kW - 2 * kMargin, kH - kHeaderH - 3 * kGap - kKeyboardH };
} // namespace

void NamiEditor::Canvas::paint(juce::Graphics& g)
{
    g.fillAll(kotoba::paletteFor(*this).bg);
}

NamiEditor::NamiEditor(NamiProcessor& p) : AudioProcessorEditor(p), processor(p)
{
    setLookAndFeel(&lookAndFeel);
    setTitle("Nami");
    addAndMakeVisible(canvas);
    canvas.setSize(kW, kH);
    canvas.setOpaque(true);

    for (auto* pg : { &synthPage, &matrixPage, &fxPage })
    {
        pg->setBounds(kPageArea);
        pg->setFocusContainerType(juce::Component::FocusContainerType::focusContainer);
        canvas.addChildComponent(*pg);
    }
    synthPage.setTitle("Synth");
    matrixPage.setTitle("Modulation matrix");
    fxPage.setTitle("Effects");

    // Synth page (page-local coordinates). Modules are numbered in signal order:
    // 01-02 oscillators, 03 sub, 04 noise, 05 filter, then the modulation sources.
    auto place = [&](Module& m, int x, int y, int w, int h) {
        synthPage.addAndMakeVisible(m);
        m.setBounds(x, y, w, h);
    };
    const int pw = kPageArea.getWidth(), ph = kPageArea.getHeight();
    const int topH = 440, bottomY = topH + kGap, bottomH = ph - bottomY;
    const int oscW = 384, rightX = 2 * (oscW + kGap), rightW = pw - rightX;
    const int subH = 152, halfW = (rightW - kGap) / 2;
    place(oscA, 0, 0, oscW, topH);
    place(oscB, oscW + kGap, 0, oscW, topH);
    place(sub, rightX, 0, halfW, subH);
    place(noise, rightX + halfW + kGap, 0, rightW - halfW - kGap, subH);
    place(filter, rightX, subH + kGap, rightW, topH - subH - kGap);
    const int envW = 404, lfoW = 480;
    place(envelopes, 0, bottomY, envW, bottomH);
    place(lfos, envW + kGap, bottomY, lfoW, bottomH);
    place(macros, envW + lfoW + 2 * kGap, bottomY, pw - (envW + lfoW + 2 * kGap), bottomH);

    matrixPage.addAndMakeVisible(matrix);
    matrix.setBounds(matrixPage.getLocalBounds());
    fxPage.addAndMakeVisible(fx);
    fx.setBounds(fxPage.getLocalBounds());

    canvas.addAndMakeVisible(keyboard);
    keyboard.setBounds(kMargin, kPageArea.getBottom() + kGap, kW - 2 * kMargin, kKeyboardH);
    canvas.addAndMakeVisible(header);
    header.setBounds(0, 0, kW, kHeaderH);

    canvas.addChildComponent(browser);
    canvas.addChildComponent(credits);
    browser.setBounds(canvas.getLocalBounds());
    credits.setBounds(canvas.getLocalBounds());

    header.pages.onChange = [this](int i) { setPage(i); };
    header.credits.onClick = [this] { showCredits(true); };
    header.zoom.onClick = [this] { showZoomMenu(); };
    header.presetBar.onOpenBrowser = [this] { showPresetBrowser(true); };
    presets.onChange = [this] {
        header.presetBar.refresh();
        if (browser.isVisible())
            browser.update();
    };

    setPage(SynthPage, false);
    refreshAll();

    // Size: stored scale, clamped to what fits on the main display.
    scale = fittingScale(processor.getUiScale());
    setResizable(true, true);
    setResizeLimits(juce::roundToInt(kW * theme::kMinScale), juce::roundToInt(kH * theme::kMinScale),
                    juce::roundToInt(kW * theme::kMaxScale), juce::roundToInt(kH * theme::kMaxScale));
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio(static_cast<double>(kW) / kH);
    setSize(juce::roundToInt(kW * scale), juce::roundToInt(kH * scale));
    startTimerHz(theme::kAnimationHz);
}

NamiEditor::~NamiEditor()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

float NamiEditor::fittingScale(float wanted)
{
    float maxScale = theme::kMaxScale;
    if (const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
    {
        const auto area = display->userBounds;
        maxScale = std::min({ maxScale, static_cast<float>(area.getWidth()) * 0.95f / kW,
                              static_cast<float>(area.getHeight()) * 0.9f / kH });
    }
    return std::clamp(std::min(wanted, maxScale), theme::kMinScale, theme::kMaxScale);
}

void NamiEditor::paint(juce::Graphics& g)
{
    g.fillAll(lookAndFeel.palette().bg);
}

void NamiEditor::resized()
{
    scale = static_cast<float>(getWidth()) / static_cast<float>(kW);
    canvas.setTransform(juce::AffineTransform::scale(scale));
    processor.setUiScale(scale);
    header.zoom.setButtonText(juce::String(juce::roundToInt(scale * 100.0f)) + " %");
}

void NamiEditor::setScale(float s)
{
    s = std::clamp(s, theme::kMinScale, theme::kMaxScale);
    setSize(juce::roundToInt(kW * s), juce::roundToInt(kH * s));
}

void NamiEditor::showZoomMenu()
{
    juce::PopupMenu menu;
    const int sizes[] = { 75, 85, 100, 115, 125, 150, 175, 200 };
    for (int s : sizes)
        menu.addItem(s, juce::String(s) + " %", true, juce::roundToInt(scale * 100.0f) == s);
    ui::showMenu(menu, header.zoom, [safe = juce::Component::SafePointer<NamiEditor>(this)](int r) {
        if (safe != nullptr && r > 0)
            safe->setScale(static_cast<float>(r) / 100.0f);
    });
}

void NamiEditor::setPage(int newPage, bool animate)
{
    page = std::clamp(newPage, 0, 2);
    header.pages.setSelected(page, juce::dontSendNotification);
    juce::Component* pages[] = { &synthPage, &matrixPage, &fxPage };
    for (int i = 0; i < 3; ++i)
    {
        auto* pg = pages[i];
        if (i != page)
        {
            pg->setVisible(false);
            continue;
        }
        const auto target = kPageArea;
        if (animate && isShowing())
        {
            // Drawer-style entrance: slide up a little and fade in.
            pg->setBounds(target.translated(0, 24));
            pg->setAlpha(0.0f);
            pg->setVisible(true);
            juce::Desktop::getInstance().getAnimator().animateComponent(pg, target, 1.0f, 200, false, 0.2, 0.0);
        }
        else
        {
            pg->setBounds(target);
            pg->setAlpha(1.0f);
            pg->setVisible(true);
        }
    }
    refreshAll();
}

void NamiEditor::showCredits(bool shouldShow)
{
    shouldShow ? credits.show() : credits.hide();
}

void NamiEditor::showPresetBrowser(bool shouldShow)
{
    shouldShow ? browser.show() : browser.hide();
}

void NamiEditor::refreshAll()
{
    header.refresh();
    keyboard.update();
    switch (page)
    {
    case SynthPage:
        for (Module* m : std::initializer_list<Module*> { &oscA, &oscB, &sub, &noise, &filter, &envelopes, &lfos, &macros })
            m->update();
        break;
    case MatrixPage: matrix.update(); break;
    default: fx.refresh(); break;
    }
}
} // namespace nami
