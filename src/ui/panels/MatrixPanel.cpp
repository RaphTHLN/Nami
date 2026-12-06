#include "ui/panels/MatrixPanel.h"

namespace nami::ui
{
using namespace theme;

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

void BipolarBar::setFillColour(juce::Colour c)
{
    if (c != fill)
    {
        fill = c;
        repaint();
    }
}

void BipolarBar::paint(juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced(3.0f, 5.0f);
    juce::Path pill;
    pill.addRoundedRectangle(r, r.getHeight() * 0.5f);
    materials::insetRounded(g, r, r.getHeight() * 0.5f, 2.5f);

    const auto inner = r.reduced(4.0f);
    const float v = static_cast<float>(getValue()); // -1..1
    const float cx = inner.getCentreX();
    const float x = cx + v * inner.getWidth() * 0.5f;
    auto bar = juce::Rectangle<float>(std::min(cx, x), inner.getY(), std::abs(x - cx), inner.getHeight());
    if (bar.getWidth() > 0.5f)
    {
        g.setColour(fill.withAlpha(isEnabled() ? 0.85f : 0.3f));
        g.fillRoundedRectangle(bar, inner.getHeight() * 0.5f);
    }
    g.setColour(colour::shadowDark.withAlpha(0.5f));
    g.fillRect(juce::Rectangle<float>(1.0f, inner.getHeight()).withCentre(inner.getCentre()));
    if (hasKeyboardFocus(false))
    {
        g.setColour(colour::accent.withAlpha(0.6f));
        g.strokePath(pill, juce::PathStrokeType(1.2f));
    }
    const auto text = juce::String(juce::roundToInt(v * 100.0f)) + " %";
    materials::drawText(g, text, inner, juce::Justification::centred, colour::textStrong, Face::Mono, 11.0f, false);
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
    clear.setTooltip("Clear this slot");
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
    auto place = [&](juce::Component& c, size_t col, float height = 36.0f) {
        c.setBounds(juce::Rectangle<float>(cols[col].getStart(), (h - height) * 0.5f, cols[col].getLength(), height).toNearestInt());
    };
    place(source, 1);
    place(aux, 2);
    place(dest, 3);
    place(amount, 4);
    place(curve, 5);
    place(*bipolar.button, 6, 38.0f);
    place(clear, 7, 38.0f);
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
        amount.setFillColour(active ? modSourceColour(static_cast<ModSource>(src)) : colour::textDim);
        repaint(0, 0, 44, getHeight());
    }
    for (juce::Component* c : std::initializer_list<juce::Component*> { &aux, &dest, &amount, &curve, bipolar.button.get() })
        c->setEnabled(active);
}

void MatrixRow::paint(juce::Graphics& g)
{
    const auto cols = columns(static_cast<float>(getWidth()));
    const auto num = juce::Rectangle<float>(cols[0].getStart(), 0.0f, 24.0f, static_cast<float>(getHeight()));
    const bool active = source.getIndex() != 0;
    materials::drawText(g, juce::String(slot + 1).paddedLeft('0', 2), num, juce::Justification::centredLeft,
                        active ? colour::textStrong : colour::textDim, Face::Mono, 11.0f, false);
    // Live source activity dot.
    const auto dot = juce::Rectangle<float>(10.0f, 10.0f).withCentre({ cols[0].getStart() + 34.0f, getHeight() * 0.5f });
    const auto c = active ? modSourceColour(static_cast<ModSource>(source.getIndex())) : colour::shadowDark;
    g.setColour(c.withAlpha(0.2f + 0.3f * std::abs(live)));
    g.fillEllipse(dot.expanded(3.0f * std::abs(live)));
    g.setColour(active ? c : c.withAlpha(0.4f));
    g.fillEllipse(dot.reduced(1.5f));
    // Separator.
    g.setColour(colour::shadowDark.withAlpha(0.2f));
    g.drawHorizontalLine(getHeight() - 1, 0.0f, static_cast<float>(getWidth()));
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
    viewport.setScrollBarThickness(8);
    viewport.getVerticalScrollBar().setColour(juce::ScrollBar::thumbColourId, colour::accent.withAlpha(0.45f));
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
    captions = b.removeFromTop(22.0f);
    auto vb = b.withTrimmedTop(4.0f);
    viewport.setBounds(vb.toNearestInt());
    const int w = viewport.getWidth() - viewport.getScrollBarThickness() - 4;
    list.setSize(w, kNumModSlots * MatrixRow::kHeight);
    for (size_t i = 0; i < rows.size(); ++i)
        rows[i]->setBounds(0, static_cast<int>(i) * MatrixRow::kHeight, w, MatrixRow::kHeight);
}

void MatrixPanel::paintDecorations(juce::Graphics& g)
{
    materials::drawText(g, "Tip: drag a source handle (Envelopes, LFO, Macros) onto any knob; right-click a knob to remove",
                        hint, juce::Justification::centredRight, colour::textDim, Face::Label, 10.0f, false);
    const auto cols = MatrixRow::columns(captions.getWidth() - 12.0f);
    const char* names[] = { "#", "Source", "Aux (x)", "Destination", "Amount", "Curve", "Mode", "" };
    for (size_t i = 0; i < 8; ++i)
        materials::drawText(g, names[i],
                            { captions.getX() + cols[i].getStart() + (i == 0 ? 0.0f : 8.0f), captions.getY(),
                              cols[i].getLength(), captions.getHeight() },
                            juce::Justification::centredLeft, colour::textDim);
    // Well behind the list.
    juce::Path well;
    well.addRoundedRectangle(viewport.getBounds().toFloat().expanded(4.0f, 4.0f), kWellRadius);
    materials::inset(g, well, 4.0f, colour::surface);
}
} // namespace nami::ui
