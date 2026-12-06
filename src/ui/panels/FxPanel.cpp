#include "ui/panels/FxPanel.h"

namespace nami::ui
{
using namespace theme;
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
FxCard::FxCard(NamiProcessor& p, FxType t) : Module(p, dsp::fx::fxName(t)), type(t)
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

    const bool on = processor.paramValue(dsp::fx::fxEnableParam(type)) > 0.5f;
    if (on != lastOn)
    {
        lastOn = on;
        for (auto& k : knobs)
            k.knob->setAlpha(on ? 1.0f : 0.55f);
    }
    if (type == FxType::Delay)
    {
        const bool synced = processor.paramValue(P::DelaySync) > 0.5f;
        knobs[0].knob->setEnabled(!synced);
        selectors[0]->setEnabled(synced);
    }
}

void FxCard::layoutContent(juce::Rectangle<float> b, juce::Rectangle<float> header)
{
    for (auto it = selectors.rbegin(); it != selectors.rend(); ++it)
    {
        const float w = type == FxType::Phaser ? 112.0f : 120.0f;
        (*it)->setBounds(header.removeFromRight(w).withSizeKeepingCentre(w, 34.0f).toNearestInt());
        header.removeFromRight(4.0f);
    }
    for (auto it = toggles.rbegin(); it != toggles.rend(); ++it)
    {
        const float w = (*it).button->getButtonText().length() > 5 ? 92.0f : 64.0f;
        (*it).button->setBounds(header.removeFromRight(w).withSizeKeepingCentre(w, 34.0f).toNearestInt());
    }

    const size_t n = knobs.size();
    if (n > 6)
    {
        const size_t firstRow = (n + 1) / 2;
        auto top = b.removeFromTop(b.getHeight() * 0.5f);
        const float w = b.getWidth() / static_cast<float>(firstRow);
        for (size_t i = 0; i < n; ++i)
        {
            auto& row = i < firstRow ? top : b;
            knobs[i].knob->setBounds(row.removeFromLeft(w).toNearestInt());
        }
    }
    else
    {
        const float w = b.getWidth() / static_cast<float>(std::max<size_t>(n, 4));
        auto row = b.withSizeKeepingCentre(w * static_cast<float>(n), b.getHeight());
        for (auto& k : knobs)
            k.knob->setBounds(row.removeFromLeft(w).toNearestInt());
    }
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
    const float arrow = 18.0f;
    const float w = (b.getWidth() - arrow * (dsp::fx::kNumFx - 1)) / dsp::fx::kNumFx;
    return { b.getX() + static_cast<float>(pos) * (w + arrow), b.getY(), w, b.getHeight() };
}

int FxOrderStrip::positionAt(float x) const
{
    for (int i = 0; i < dsp::fx::kNumFx; ++i)
        if (x < pillBounds(i).getRight() + 9.0f)
            return i;
    return dsp::fx::kNumFx - 1;
}

void FxOrderStrip::paint(juce::Graphics& g)
{
    // Display order while dragging: the dragged pill removed and re-inserted at dragTo.
    std::vector<int> shown(order.begin(), order.end());
    if (dragFrom >= 0 && dragTo >= 0)
    {
        const int moved = shown[static_cast<size_t>(dragFrom)];
        shown.erase(shown.begin() + dragFrom);
        shown.insert(shown.begin() + dragTo, moved);
    }

    for (int pos = 0; pos < dsp::fx::kNumFx; ++pos)
    {
        const auto r = pillBounds(pos).reduced(2.0f, 6.0f);
        const int fx = shown[static_cast<size_t>(pos)];
        const bool fxOn = on[static_cast<size_t>(fx)];
        const bool isDragged = dragFrom >= 0 && pos == dragTo;
        juce::Path pill;
        pill.addRoundedRectangle(r, r.getHeight() * 0.5f);
        if (isDragged)
            materials::inset(g, pill, 3.0f, colour::surface);
        else
            materials::raised(g, pill, kElevationSmall, true);
        if (hasKeyboardFocus(false) && pos == focusPos && dragFrom < 0)
        {
            g.setColour(colour::accent.withAlpha(0.6f));
            g.strokePath(pill, juce::PathStrokeType(1.2f));
        }

        auto text = r.reduced(12.0f, 0.0f);
        const auto dot = text.removeFromLeft(8.0f).withSizeKeepingCentre(7.0f, 7.0f);
        g.setColour(fxOn ? colour::on : colour::shadowDark.withAlpha(0.6f));
        g.fillEllipse(dot);
        text.removeFromLeft(6.0f);
        materials::drawText(g, dsp::fx::fxName(static_cast<FxType>(fx)), text, juce::Justification::centredLeft,
                            fxOn ? colour::accent : colour::text, Face::Title, 12.0f, false);
        materials::drawText(g, juce::String(pos + 1), text, juce::Justification::centredRight, colour::textDim, Face::Mono,
                            10.0f, false);

        if (pos < dsp::fx::kNumFx - 1)
        {
            const float x = pillBounds(pos).getRight() + 9.0f, y = r.getCentreY();
            juce::Path a;
            a.startNewSubPath(x - 4.0f, y - 4.0f);
            a.lineTo(x + 1.0f, y);
            a.lineTo(x - 4.0f, y + 4.0f);
            g.setColour(colour::textDim);
            g.strokePath(a, juce::PathStrokeType(1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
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
    materials::drawText(g, "Drag to reorder  -  double-click to switch on / off", hint, juce::Justification::centredRight,
                        colour::textDim, Face::Label, 10.0f, false);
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
    chain.refresh();
    for (auto& c : cards)
        c->refresh();
    if (const auto o = processor.getFxOrder(); o != shownOrder)
    {
        shownOrder = o;
        layoutCards(true);
    }
}

void FxPanel::resized()
{
    constexpr int m = Module::kMargin;
    auto area = getLocalBounds().reduced(m);
    chain.setBounds(Module::boundsForCard(area.removeFromTop(96)));
    area.removeFromTop(14);
    layoutCards(false);
}

void FxPanel::layoutCards(bool animate)
{
    constexpr int m = Module::kMargin, gap = 14;
    auto area = getLocalBounds().reduced(m);
    area.removeFromTop(96 + gap);
    const int cw = (area.getWidth() - 2 * gap) / 3, ch = (area.getHeight() - 2 * gap) / 3;
    for (int pos = 0; pos < dsp::fx::kNumFx; ++pos)
    {
        auto& card = *cards[shownOrder[static_cast<size_t>(pos)]];
        const juce::Rectangle<int> r(area.getX() + (pos % 3) * (cw + gap), area.getY() + (pos / 3) * (ch + gap), cw, ch);
        const auto target = Module::boundsForCard(r);
        if (animate && isShowing())
            juce::Desktop::getInstance().getAnimator().animateComponent(&card, target, 1.0f, 220, false, 0.3, 0.0);
        else
            card.setBounds(target);
    }
}
} // namespace nami::ui
