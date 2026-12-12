#include "ui/panels/MatrixPanel.h"

namespace nami::ui
{
// ====================================================================================
BipolarBar::BipolarBar(juce::String l) : label(std::move(l))
{
    setSliderStyle(juce::Slider::LinearHorizontal);
    setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    setSliderSnapsToMousePosition(false);
    setVelocityBasedMode(false);
    setMouseDragSensitivity(300);
    setDoubleClickReturnValue(true, 0.0);
    setTitle(label);
    setWantsKeyboardFocus(true);
}

void BipolarBar::paint(juce::Graphics& g)
{
    const auto& p = kotoba::paletteFor(*this);
    const auto r = getLocalBounds().toFloat().reduced(1.0f, 4.0f);
    const bool enabled = isEnabled();
    g.setColour(enabled && isMouseOverOrDragging() ? p.bgHover : p.bg);
    g.fillRect(r);

    const auto inner = r.reduced(3.0f);
    const float v = static_cast<float>(getValue()); // -1..1
    const float cx = inner.getCentreX();
    const float x = cx + v * inner.getWidth() * 0.5f;
    const auto bar = juce::Rectangle<float>(std::min(cx, x), inner.getY(), std::abs(x - cx), inner.getHeight());
    if (bar.getWidth() > 0.5f)
    {
        g.setColour(p.ink.withAlpha(enabled ? 0.12f : 0.05f));
        g.fillRect(bar);
        g.setColour(enabled ? p.value : p.textMuted);
        g.fillRect(juce::Rectangle<float>(2.0f, inner.getHeight()).withCentre({ x, inner.getCentreY() }));
    }
    // Centre (0) as two short ticks, clear of the value text.
    g.setColour(p.line);
    g.fillRect(juce::Rectangle<float>(cx - 0.5f, r.getY(), 1.0f, 4.0f));
    g.fillRect(juce::Rectangle<float>(cx - 0.5f, r.getBottom() - 4.0f, 1.0f, 4.0f));
    g.setColour(enabled ? p.frame : p.lineSubtle);
    g.drawRect(r, static_cast<float>(kotoba::size::border));
    if (hasKeyboardFocus(false))
    {
        g.setColour(p.text);
        g.drawRect(r.expanded(2.0f), 1.0f);
    }
    const auto pc = juce::roundToInt(v * 100.0f);
    // Value at the end opposite to the fill, clear of the centre ticks.
    theme::drawText(g, *this, (pc > 0 ? "+" : "") + juce::String(pc) + " %", inner.reduced(4.0f, 0.0f),
                    v > 0.0f ? juce::Justification::centredLeft : juce::Justification::centredRight,
                    enabled ? p.text : p.textMuted, kotoba::type::valueSm);
}

// ====================================================================================
std::array<juce::Range<float>, 9> MatrixRow::columns(float w)
{
    // #, source, aux, destination, amount, curve, bipolar, clear (+ live dot inside #)
    const float fixed = 44.0f + 160.0f + 140.0f + 140.0f + 96.0f + 40.0f;
    const float flex = std::max(200.0f, w - fixed - 8 * 8.0f);
    const float widths[] = { 44.0f, 160.0f, 140.0f, flex * 0.52f, flex * 0.48f, 140.0f, 96.0f, 40.0f, 0.0f };
    std::array<juce::Range<float>, 9> cols {};
    float x = 0.0f;
    for (size_t i = 0; i < cols.size(); ++i)
    {
        cols[i] = { x, x + widths[i] };
        x += widths[i] + 8.0f;
    }
    return cols;
}

MatrixRow::MatrixRow(NamiProcessor& p, int s)
    : processor(p), slot(s), source(p.getState(), modParam(s, ModField::Source)),
      aux(p.getState(), modParam(s, ModField::Aux)), dest(p.getState(), modParam(s, ModField::Dest))
{
    auto& st = p.getState();
    source.setMenuBuilder([](int current) { return routing::sourceMenu(current, true); });
    aux.setMenuBuilder([](int current) { return routing::sourceMenu(current, true); });
    aux.setTextFunction([](int i) { return i == 0 ? juce::String("-") : routing::sourceName(static_cast<ModSource>(i)); });
    aux.setTooltip("Aux source: multiplies the amount (e.g. mod wheel controls the depth)");
    dest.setMenuBuilder([](int current) { return routing::destinationMenu(current); });
    dest.setTextFunction([](int i) { return routing::destinationName(i); });

    amount.setRange(-1.0, 1.0);
    curve.setRange(-1.0, 1.0);
    amountAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        st, paramSpec(modParam(s, ModField::Amount)).id, amount);
    curveAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        st, paramSpec(modParam(s, ModField::Curve)).id, curve);
    amount.setTooltip("Amount (double-click: 0)");
    curve.setTooltip("Response curve: negative = exponential, positive = logarithmic");
    bipolar = makeToggle(st, modParam(s, ModField::Bipolar), "Bipolar");
    bipolar.button->setTooltip("Bipolar: the source swings around 0 instead of 0..1");
    kotoba::setVariant(clear, kotoba::ButtonVariant::ghost);
    clear.onClick = [&st, s] { routing::clear(st, s); };
    for (juce::Component* c : std::initializer_list<juce::Component*> { &source, &aux, &dest, &amount, &curve,
                                                                         bipolar.button.get(), &clear })
        addAndMakeVisible(c);
    setTitle("Modulation slot " + juce::String(s + 1));
    setFocusContainerType(FocusContainerType::focusContainer);
}

void MatrixRow::resized()
{
    const auto cols = columns(static_cast<float>(getWidth()));
    const auto h = static_cast<float>(getHeight());
    auto place = [&](juce::Component& c, size_t col, float height = 26.0f) {
        c.setBounds(juce::Rectangle<float>(cols[col].getStart(), (h - height) * 0.5f, cols[col].getLength(), height).toNearestInt());
    };
    place(source, 1);
    place(aux, 2);
    place(dest, 3);
    place(amount, 4);
    place(curve, 5);
    place(*bipolar.button, 6, 26.0f);
    place(clear, 7, 26.0f);
}

void MatrixRow::refresh()
{
    const int src = source.getIndex();
    const bool active = src != 0;
    const float v = active ? processor.getEngine().getLiveSourceValue(static_cast<ModSource>(src)) : 0.0f;
    if (src != lastSource || std::abs(v - live) > 0.01f)
    {
        live = v;
        lastSource = src;
        repaint(0, 0, 44, getHeight());
    }
    for (juce::Component* c : std::initializer_list<juce::Component*> { &aux, &dest, &amount, &curve, bipolar.button.get() })
        c->setEnabled(active);
}

void MatrixRow::paint(juce::Graphics& g)
{
    const auto& p = kotoba::paletteFor(*this);
    const auto cols = columns(static_cast<float>(getWidth()));
    const bool active = source.getIndex() != 0;
    const auto num = juce::Rectangle<float>(cols[0].getStart() + 8.0f, 0.0f, 24.0f, static_cast<float>(getHeight()));
    theme::drawText(g, *this, juce::String(slot + 1).paddedLeft('0', 2), num, juce::Justification::centredLeft,
                    active ? p.text : p.textMuted, kotoba::type::valueSm);
    // Live source level: a small grey track filled with ink.
    const auto track = juce::Rectangle<float>(4.0f, 16.0f).withCentre({ cols[0].getStart() + 38.0f, getHeight() * 0.5f });
    g.setColour(p.lineSubtle);
    g.fillRect(track);
    if (active)
    {
        g.setColour(p.value);
        g.fillRect(track.withTrimmedTop(track.getHeight() * (1.0f - std::clamp(std::abs(live), 0.0f, 1.0f))));
    }
    // Separator.
    g.setColour(p.lineSubtle);
    g.fillRect(0, getHeight() - 1, getWidth(), 1);
}

// ====================================================================================
MatrixPanel::MatrixPanel(NamiProcessor& p) : Module(p, "Modulation matrix")
{
    for (int s = 0; s < kNumModSlots; ++s)
    {
        rows.push_back(std::make_unique<MatrixRow>(p, s));
        list.addAndMakeVisible(*rows.back());
    }
    viewport.setViewedComponent(&list, false);
    viewport.setScrollBarsShown(true, false);
    viewport.setScrollBarThickness(10);
    addAndMakeVisible(viewport);
}

void MatrixPanel::refresh()
{
    // Only rows in view are worth refreshing.
    const auto visible = viewport.getViewArea();
    for (auto& r : rows)
        if (r->getBounds().intersects(visible))
            r->refresh();
}

void MatrixPanel::layoutContent(juce::Rectangle<float> b, juce::Rectangle<float> header)
{
    hint = header;
    captions = b.removeFromTop(20.0f);
    b.removeFromTop(4.0f);
    listFrame = b.toNearestInt();
    viewport.setBounds(listFrame.reduced(1));
    const int w = viewport.getWidth() - viewport.getScrollBarThickness();
    list.setSize(w, kNumModSlots * MatrixRow::kHeight);
    for (size_t i = 0; i < rows.size(); ++i)
        rows[i]->setBounds(0, static_cast<int>(i) * MatrixRow::kHeight, w, MatrixRow::kHeight);
}

void MatrixPanel::paintDecorations(juce::Graphics& g)
{
    const auto& p = kotoba::paletteFor(*this);
    theme::drawText(g, *this, "Drag a source handle (envelopes, LFO, macros) onto a knob; right-click the knob to remove",
                    hint, juce::Justification::centredRight, p.textMuted, kotoba::type::caption);
    const auto cols = MatrixRow::columns(static_cast<float>(viewport.getWidth() - viewport.getScrollBarThickness()));
    const char* names[] = { "#", "Source", "Aux (x)", "Destination", "Amount", "Curve", "Mode", "" };
    const float x0 = static_cast<float>(viewport.getX());
    for (size_t i = 0; i < 8; ++i)
        theme::drawCaption(g, *this,
                           { x0 + cols[i].getStart() + (i == 0 ? 8.0f : 0.0f), captions.getY(), cols[i].getLength(),
                             captions.getHeight() },
                           names[i]);
    g.setColour(p.frame);
    g.drawRect(listFrame, kotoba::size::border);
}
} // namespace nami::ui
