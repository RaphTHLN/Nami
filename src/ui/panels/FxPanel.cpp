#include "ui/panels/FxPanel.h"

namespace nami::ui
{
using dsp::fx::FxType;

namespace
{
struct FxSpec
{
    std::vector<std::pair<P, const char*>> knobs;
    std::vector<std::pair<P, const char*>> selectors; ///< param, caption
    std::vector<std::pair<P, const char*>> toggles;
};

FxSpec specFor(FxType t)
{
    switch (t)
    {
    case FxType::Distortion:
        return { { { P::DistDrive, "Drive" }, { P::DistTone, "Tone" }, { P::DistMix, "Mix" } }, { { P::DistModel, "" } }, {} };
    case FxType::Chorus:
        return { { { P::ChorusRate, "Rate" }, { P::ChorusDepth, "Depth" }, { P::ChorusDelay, "Delay" },
                   { P::ChorusFeedback, "Fdbk" }, { P::ChorusMix, "Mix" } }, {}, {} };
    case FxType::Phaser:
        return { { { P::PhaserRate, "Rate" }, { P::PhaserDepth, "Depth" }, { P::PhaserFreq, "Freq" },
                   { P::PhaserFeedback, "Fdbk" }, { P::PhaserMix, "Mix" } },
                 { { P::PhaserStages, "Stages" } }, {} };
    case FxType::Flanger:
        return { { { P::FlangerRate, "Rate" }, { P::FlangerDepth, "Depth" }, { P::FlangerFeedback, "Fdbk" },
                   { P::FlangerMix, "Mix" } }, {}, {} };
    case FxType::Delay:
        return { { { P::DelayTime, "Time" }, { P::DelayFeedback, "Fdbk" }, { P::DelayTone, "Tone" }, { P::DelayMix, "Mix" } },
                 { { P::DelayDiv, "" } },
                 { { P::DelaySync, "Sync" }, { P::DelayPingPong, "Ping-pong" } } };
    case FxType::Reverb:
        return { { { P::ReverbSize, "Size" }, { P::ReverbDecay, "Decay" }, { P::ReverbDamping, "Damp" },
                   { P::ReverbPreDelay, "Pre" }, { P::ReverbWidth, "Width" }, { P::ReverbMix, "Mix" } }, {}, {} };
    case FxType::Compressor:
        return { { { P::CompThreshold, "Thresh" }, { P::CompRatio, "Ratio" }, { P::CompAttack, "Attack" },
                   { P::CompRelease, "Release" }, { P::CompMakeup, "Makeup" }, { P::CompDepth, "Depth" },
                   { P::CompMix, "Mix" } },
                 { { P::CompMode, "" } }, {} };
    case FxType::Eq:
        return { { { P::EqLowGain, "Low" }, { P::EqLowFreq, "Low f" }, { P::EqMidGain, "Mid" }, { P::EqMidFreq, "Mid f" },
                   { P::EqMidQ, "Q" }, { P::EqHighGain, "High" }, { P::EqHighFreq, "High f" }, { P::EqMix, "Mix" } }, {}, {} };
    case FxType::Filter:
        return { { { P::FfxCutoff, "Cutoff" }, { P::FfxResonance, "Reso" }, { P::FfxDrive, "Drive" }, { P::FfxMix, "Mix" } },
                 { { P::FfxType, "" } }, {} };
    default:
        return {};
    }
}
} // namespace

// ====================================================================================
FxCard::FxCard(NamiProcessor& p, FxType t) : Module(p, dsp::fx::fxName(t), "00"), type(t)
{
    setPowerParam(dsp::fx::fxEnableParam(t));
    const auto spec = specFor(t);
    const auto size = spec.knobs.size() > 6 ? Knob::Size::Small : Knob::Size::Medium;
    for (const auto& [param, label] : spec.knobs)
    {
        knobs.push_back(makeKnob(state, param, label, size));
        addAndMakeVisible(*knobs.back().knob);
    }
    for (const auto& [param, caption] : spec.selectors)
    {
        selectors.push_back(std::make_unique<ChoiceSelector>(state, param, false, caption));
        if (param == P::DelayDiv)
            selectors.back()->setTooltip("Delay time in beats (Sync on)");
        addAndMakeVisible(*selectors.back());
    }
    for (const auto& [param, text] : spec.toggles)
    {
        toggles.push_back(makeToggle(state, param, text));
        addAndMakeVisible(*toggles.back().button);
    }
}

void FxCard::refresh()
{
    std::vector<BoundKnob*> ptrs;
    for (auto& k : knobs)
        ptrs.push_back(&k);
    updateModRings(processor, ptrs);

    if (type == FxType::Delay)
    {
        const bool synced = processor.paramValue(P::DelaySync) > 0.5f;
        knobs[0].knob->setEnabled(!synced);
        selectors[0]->setEnabled(synced);
    }
}

void FxCard::layoutContent(juce::Rectangle<float> b, juce::Rectangle<float> header)
{
    const float h = static_cast<float>(kotoba::size::controlHeightCompact);
    if (type == FxType::Delay)
    {
        // Header: ping-pong. Content: a tempo-sync column (Sync over the division), then the knobs.
        toggles[1].button->setBounds(header.removeFromRight(92.0f).withSizeKeepingCentre(92.0f, h).toNearestInt());
        syncGroup = b.removeFromLeft(88.0f);
        auto column = syncGroup.withSizeKeepingCentre(syncGroup.getWidth(), 14.0f + 4.0f + h * 2.0f + 4.0f).withTrimmedTop(18.0f);
        toggles[0].button->setBounds(column.removeFromTop(h).toNearestInt());
        column.removeFromTop(4.0f);
        selectors[0]->setBounds(column.removeFromTop(h).toNearestInt());
        b.removeFromLeft(static_cast<float>(kotoba::space::md));
    }
    else
    {
        for (auto it = selectors.rbegin(); it != selectors.rend(); ++it)
        {
            const float w = type == FxType::Phaser ? 104.0f : 124.0f;
            (*it)->setBounds(header.removeFromRight(w).withSizeKeepingCentre(w, h).toNearestInt());
            header.removeFromRight(4.0f);
        }
    }

    // Up to six knobs: one row, vertically centred. More (EQ, compressor): two rows of small knobs, so
    // every column stays wide enough for its value ("1.00 kHz", "-18.0 dB") without truncation.
    const size_t n = knobs.size();
    const size_t rows = n > 6 ? 2 : 1;
    const size_t cols = (n + rows - 1) / rows;
    const float knobH = static_cast<float>(knobs[0].knob->getIdealHeight());
    const float w = b.getWidth() / static_cast<float>(std::max<size_t>(cols, 4));
    // Two rows borrow most of the vertical padding so the knobs keep a usable diameter.
    const auto area = rows > 1 ? b.expanded(0.0f, Module::kPad - 4.0f) : b;
    const float rowH = std::min(area.getHeight() / static_cast<float>(rows), knobH);
    auto grid = area.withSizeKeepingCentre(area.getWidth(), rowH * static_cast<float>(rows));
    for (size_t r = 0; r < rows; ++r)
    {
        const size_t first = r * cols, count = std::min(cols, n - first);
        auto row = grid.removeFromTop(rowH).withSizeKeepingCentre(w * static_cast<float>(count), rowH);
        for (size_t i = first; i < first + count; ++i)
            knobs[i].knob->setBounds(row.removeFromLeft(w).toNearestInt());
    }
}

void FxCard::paintDecorations(juce::Graphics& g)
{
    if (type == FxType::Delay)
        theme::drawCaption(g, *this, syncGroup.withSizeKeepingCentre(syncGroup.getWidth(), 14.0f + 4.0f + 26.0f * 2.0f + 4.0f)
                                         .withHeight(14.0f),
                           "Tempo sync");
}

// ====================================================================================
FxOrderStrip::FxOrderStrip(NamiProcessor& p) : processor(p)
{
    setWantsKeyboardFocus(true);
    setTitle("Effects order");
    setDescription("Left / right: select an effect. Alt + left / right: move it. Space: switch it on or off.");
    setTooltip("Drag to reorder the effects; double-click to switch one on or off");
    refresh();
}

bool FxOrderStrip::isOn(FxType t) const
{
    return processor.paramValue(dsp::fx::fxEnableParam(t)) > 0.5f;
}

void FxOrderStrip::refresh()
{
    const auto o = processor.getFxOrder();
    std::array<bool, dsp::fx::kNumFx> states {};
    for (int i = 0; i < dsp::fx::kNumFx; ++i)
        states[static_cast<size_t>(i)] = isOn(static_cast<FxType>(i));
    if (o != order || states != on)
    {
        order = o;
        on = states;
        repaint();
    }
}

juce::Rectangle<float> FxOrderStrip::pillBounds(int pos) const
{
    const auto b = getLocalBounds().toFloat();
    const float arrow = 14.0f;
    const float w = (b.getWidth() - arrow * (dsp::fx::kNumFx - 1)) / dsp::fx::kNumFx;
    return { b.getX() + static_cast<float>(pos) * (w + arrow), b.getY(), w, b.getHeight() };
}

int FxOrderStrip::positionAt(float x) const
{
    for (int i = 0; i < dsp::fx::kNumFx; ++i)
        if (x < pillBounds(i).getRight() + 7.0f)
            return i;
    return dsp::fx::kNumFx - 1;
}

void FxOrderStrip::paint(juce::Graphics& g)
{
    const auto& p = kotoba::paletteFor(*this);
    // Display order while dragging: the dragged cell removed and re-inserted at dragTo.
    std::vector<int> shown(order.begin(), order.end());
    if (dragFrom >= 0 && dragTo >= 0)
    {
        const int moved = shown[static_cast<size_t>(dragFrom)];
        shown.erase(shown.begin() + dragFrom);
        shown.insert(shown.begin() + dragTo, moved);
    }

    for (int pos = 0; pos < dsp::fx::kNumFx; ++pos)
    {
        const auto r = pillBounds(pos).reduced(0.0f, 2.0f);
        const int fx = shown[static_cast<size_t>(pos)];
        const bool fxOn = on[static_cast<size_t>(fx)];
        const bool isDragged = dragFrom >= 0 && pos == dragTo;
        g.setColour(isDragged ? p.ink : p.bg);
        g.fillRect(r);
        g.setColour(p.frame);
        g.drawRect(r, static_cast<float>(kotoba::size::border));
        if (hasKeyboardFocus(false) && pos == focusPos && dragFrom < 0)
        {
            g.setColour(p.text);
            g.drawRect(r.expanded(2.0f), 1.0f);
        }

        auto text = r.reduced(static_cast<float>(kotoba::space::sm), 0.0f);
        const auto led = text.removeFromLeft(8.0f).withSizeKeepingCentre(8.0f, 8.0f);
        if (fxOn)
        {
            g.setColour(p.success);
            g.fillRect(led);
        }
        else
        {
            g.setColour(isDragged ? p.inkText : p.textMuted);
            g.drawRect(led, 1.0f);
        }
        text.removeFromLeft(5.0f);
        const auto ink = isDragged ? p.inkText : p.text;
        theme::drawText(g, *this, juce::String(pos + 1).paddedLeft('0', 2), text.removeFromRight(16.0f),
                        juce::Justification::centredRight, isDragged ? p.inkText : p.textMuted, kotoba::type::valueSm);
        text.removeFromRight(4.0f);
        theme::drawText(g, *this, dsp::fx::fxName(static_cast<FxType>(fx)), text, juce::Justification::centredLeft, ink,
                        kotoba::type::caption);

        if (pos < dsp::fx::kNumFx - 1)
            theme::drawIcon(g, theme::Icon::ChevronRight,
                            juce::Rectangle<float>(pillBounds(pos).getRight(), r.getY(), 14.0f, r.getHeight()), p.textMuted);
    }
}

void FxOrderStrip::mouseDown(const juce::MouseEvent& e)
{
    dragFrom = positionAt(e.position.x);
    focusPos = dragFrom;
    dragTo = -1;
}

void FxOrderStrip::mouseDrag(const juce::MouseEvent& e)
{
    if (dragFrom < 0 || e.getDistanceFromDragStart() < 4)
        return;
    dragX = e.position.x;
    const int to = positionAt(dragX);
    if (to != dragTo)
    {
        dragTo = to;
        repaint();
    }
}

void FxOrderStrip::mouseUp(const juce::MouseEvent&)
{
    if (dragFrom >= 0 && dragTo >= 0 && dragTo != dragFrom)
    {
        std::vector<int> v(order.begin(), order.end());
        const int moved = v[static_cast<size_t>(dragFrom)];
        v.erase(v.begin() + dragFrom);
        v.insert(v.begin() + dragTo, moved);
        dsp::fx::FxOrder o {};
        for (size_t i = 0; i < o.size(); ++i)
            o[i] = static_cast<uint8_t>(v[i]);
        processor.setFxOrder(o);
        focusPos = dragTo;
    }
    dragFrom = dragTo = -1;
    refresh();
    repaint();
}

void FxOrderStrip::mouseDoubleClick(const juce::MouseEvent& e)
{
    const auto fx = static_cast<FxType>(order[static_cast<size_t>(positionAt(e.position.x))]);
    routing::setParam(processor.getState(), dsp::fx::fxEnableParam(fx), isOn(fx) ? 0.0f : 1.0f);
    refresh();
}

bool FxOrderStrip::keyPressed(const juce::KeyPress& k)
{
    const int code = k.getKeyCode();
    const bool move = k.getModifiers().isAltDown();
    int delta = code == juce::KeyPress::leftKey ? -1 : (code == juce::KeyPress::rightKey ? 1 : 0);
    if (delta != 0)
    {
        const int target = std::clamp(focusPos + delta, 0, dsp::fx::kNumFx - 1);
        if (move && target != focusPos)
        {
            auto o = order;
            std::swap(o[static_cast<size_t>(focusPos)], o[static_cast<size_t>(target)]);
            processor.setFxOrder(o);
        }
        focusPos = target;
        refresh();
        repaint();
        return true;
    }
    if (code == juce::KeyPress::spaceKey || code == juce::KeyPress::returnKey)
    {
        const auto fx = static_cast<FxType>(order[static_cast<size_t>(focusPos)]);
        routing::setParam(processor.getState(), dsp::fx::fxEnableParam(fx), isOn(fx) ? 0.0f : 1.0f);
        refresh();
        return true;
    }
    return false;
}

// ====================================================================================
FxChainModule::FxChainModule(NamiProcessor& p) : Module(p, "Effects chain"), strip(p)
{
    addAndMakeVisible(strip);
}

void FxChainModule::layoutContent(juce::Rectangle<float> b, juce::Rectangle<float> header)
{
    hint = header;
    strip.setBounds(b.toNearestInt());
}

void FxChainModule::paintDecorations(juce::Graphics& g)
{
    theme::drawText(g, *this, "Drag to reorder, double-click to switch on / off", hint, juce::Justification::centredRight,
                    kotoba::paletteFor(*this).textMuted, kotoba::type::caption);
}

// ====================================================================================
FxPanel::FxPanel(NamiProcessor& p) : processor(p), chain(p)
{
    addAndMakeVisible(chain);
    for (int i = 0; i < dsp::fx::kNumFx; ++i)
    {
        cards.push_back(std::make_unique<FxCard>(p, static_cast<FxType>(i)));
        addAndMakeVisible(*cards.back());
    }
    setTitle("Effects");
    setFocusContainerType(FocusContainerType::focusContainer);
    shownOrder = p.getFxOrder();
}

void FxPanel::refresh()
{
    chain.update();
    for (auto& c : cards)
        c->update();
    if (const auto o = processor.getFxOrder(); o != shownOrder)
    {
        shownOrder = o;
        layoutCards(true);
    }
}

void FxPanel::resized()
{
    auto area = getLocalBounds();
    chain.setBounds(area.removeFromTop(kChainHeight));
    layoutCards(false);
}

void FxPanel::layoutCards(bool animate)
{
    constexpr int gap = kotoba::space::md;
    auto area = getLocalBounds();
    area.removeFromTop(kChainHeight + gap);
    const int cw = (area.getWidth() - 2 * gap) / 3, ch = (area.getHeight() - 2 * gap) / 3;
    for (int pos = 0; pos < dsp::fx::kNumFx; ++pos)
    {
        auto& card = *cards[shownOrder[static_cast<size_t>(pos)]];
        // Numbered in signal order: the card's number is its position in the chain.
        card.setModuleNumber(juce::String(pos + 1).paddedLeft('0', 2));
        const juce::Rectangle<int> target(area.getX() + (pos % 3) * (cw + gap), area.getY() + (pos / 3) * (ch + gap),
                                          pos % 3 == 2 ? area.getRight() - (area.getX() + 2 * (cw + gap)) : cw,
                                          pos / 3 == 2 ? area.getBottom() - (area.getY() + 2 * (ch + gap)) : ch);
        if (animate && isShowing())
            juce::Desktop::getInstance().getAnimator().animateComponent(&card, target, 1.0f, 220, false, 0.3, 0.0);
        else
            card.setBounds(target);
    }
}
} // namespace nami::ui
