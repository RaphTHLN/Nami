#include "plugin/PluginEditor.h"
#include "ui/Materials.h"

namespace nami
{
using namespace ui;

namespace
{
constexpr int kW = theme::kDesignWidth, kH = theme::kDesignHeight;
constexpr int kHeaderH = 64;
const juce::Rectangle<int> kPageArea { 16, 64, 1248, 708 }; ///< card area of the pages
} // namespace

void NamiEditor::Canvas::paint(juce::Graphics& g)
{
    materials::drawBackdrop(g, getLocalBounds().toFloat());
}

NamiEditor::NamiEditor(NamiProcessor& p) : AudioProcessorEditor(p), processor(p)
{
    setLookAndFeel(&lookAndFeel);
    setTitle("Nami");
    addAndMakeVisible(canvas);
    canvas.setSize(kW, kH);
    canvas.setOpaque(true);

    // Page containers cover the page area plus the module margin (shadows).
    const auto pageBounds = kPageArea.expanded(Module::kMargin);
    for (auto* pg : { &synthPage, &matrixPage, &fxPage })
    {
        pg->setBounds(pageBounds);
        pg->setFocusContainerType(juce::Component::FocusContainerType::focusContainer);
        canvas.addChildComponent(*pg);
    }
    synthPage.setTitle("Synth");
    matrixPage.setTitle("Modulation matrix");
    fxPage.setTitle("Effects");

    // Synth page cards (page-local coordinates: card origin is at (kMargin, kMargin)).
    auto place = [&](Module& m, int x, int y, int w, int h) {
        synthPage.addAndMakeVisible(m);
        m.setBounds(Module::boundsForCard({ x - kPageArea.getX() + Module::kMargin, y - kPageArea.getY() + Module::kMargin, w, h }));
    };
    place(oscA, 16, 64, 380, 414);
    place(oscB, 410, 64, 380, 414);
    place(subNoise, 804, 64, 460, 140);
    place(filter, 804, 218, 460, 260);
    place(envelopes, 16, 492, 404, 280);
    place(lfos, 434, 492, 486, 280);
    place(macros, 934, 492, 330, 280);

    matrixPage.addAndMakeVisible(matrix);
    matrix.setBounds(matrixPage.getLocalBounds());
    fxPage.addAndMakeVisible(fx);
    fx.setBounds(fxPage.getLocalBounds());

    canvas.addAndMakeVisible(keyboard);
    keyboard.setBounds(Module::boundsForCard({ 16, 786, 1248, 118 }));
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
    g.fillAll(theme::colour::surface);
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
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&header.zoom),
                       [safe = juce::Component::SafePointer<NamiEditor>(this)](int r) {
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
        const auto target = kPageArea.expanded(Module::kMargin);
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
    keyboard.refresh();
    switch (page)
    {
    case SynthPage:
        for (Module* m : std::initializer_list<Module*> { &oscA, &oscB, &subNoise, &filter, &envelopes, &lfos, &macros })
            m->refresh();
        break;
    case MatrixPage: matrix.refresh(); break;
    default: fx.refresh(); break;
    }
}
} // namespace nami
