#include "ui/components/ModDisplays.h"

#include <complex>

namespace nami::ui
{
using namespace theme;

void drawDisplayWell(juce::Graphics& g, juce::Rectangle<float> area, int columns, int rows)
{
    materials::drawCached(g, area, "displayWell|" + juce::String(columns) + "x" + juce::String(rows),
                          [columns, rows](juce::Graphics& ig, juce::Rectangle<float> local) {
                              juce::Path well;
                              well.addRoundedRectangle(local, kWellRadius);
                              materials::inset(ig, well, 5.0f);
                              const auto inner = displayInner(local);
                              ig.setColour(colour::shadowDark.withAlpha(0.35f));
                              for (int c = 0; c <= columns; ++c)
                                  for (int r = 0; r <= rows; ++r)
                                      ig.fillEllipse(juce::Rectangle<float>(2.0f, 2.0f).withCentre(
                                          { inner.getX() + inner.getWidth() * static_cast<float>(c) / static_cast<float>(columns),
                                            inner.getY() + inner.getHeight() * static_cast<float>(r) / static_cast<float>(rows) }));
                          });
}

namespace
{
/** Fills under `curve` (closed down to `baseline`) and strokes it with a glow. */
void drawTrace(juce::Graphics& g, const juce::Path& curve, juce::Rectangle<float> area, float baseline, float alpha = 1.0f)
{
    juce::Path fill(curve);
    fill.lineTo(curve.getCurrentPosition().x, baseline);
    fill.lineTo(curve.getBounds().getX(), baseline);
    fill.closeSubPath();
    juce::ColourGradient grad(colour::accent2.withAlpha(0.22f * alpha), area.getX(), area.getY(),
                              colour::accent.withAlpha(0.02f), area.getX(), area.getBottom(), false);
    g.setGradientFill(grad);
    g.fillPath(fill);
    materials::strokeWithGlow(g, curve, colour::accent.withAlpha(alpha), 0.0f, 9.0f, 0.3f * alpha);
    g.setGradientFill(materials::accentGradient(area));
    g.setOpacity(alpha);
    g.strokePath(curve, juce::PathStrokeType(2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setOpacity(1.0f);
}

void drawNode(juce::Graphics& g, juce::Point<float> p, bool active)
{
    const float r = active ? 6.0f : 4.5f;
    g.setColour(colour::shadowLight);
    g.fillEllipse(juce::Rectangle<float>(r * 2.0f + 3.0f, r * 2.0f + 3.0f).withCentre(p));
    g.setColour(active ? colour::accent2 : colour::accent);
    g.fillEllipse(juce::Rectangle<float>(r * 2.0f, r * 2.0f).withCentre(p));
}

void setNormalised(juce::RangedAudioParameter* p, float v01)
{
    p->setValueNotifyingHost(std::clamp(v01, 0.0f, 1.0f));
}
} // namespace

// ====================================================================================
FilterResponse::FilterResponse(NamiProcessor& p)
    : processor(p),
      cutoffParam(p.getState().getParameter(paramSpec(P::FilterCutoff).id)),
      resonanceParam(p.getState().getParameter(paramSpec(P::FilterResonance).id))
{
    setTooltip("Drag: cutoff (horizontal) and resonance (vertical). Double-click: reset");
    setTitle("Filter response");
    setMouseCursor(juce::MouseCursor::CrosshairCursor);
}

float FilterResponse::magnitude(int type, float freq, float fc, float res, float mix)
{
    using C = std::complex<float>;
    const C s(0.0f, freq / std::max(fc, 1.0f));
    const bool steep = type % 2 == 1;
    C h(1.0f, 0.0f);
    if (type < 8)
    {
        const float k = 2.0f - 1.98f * std::clamp(res, 0.0f, 1.0f); // same damping as the SVF
        const C den = s * s + k * s + 1.0f;
        switch (type / 2)
        {
        case 0: h = 1.0f / den; break;               // low-pass
        case 1: h = s * s / den; break;              // high-pass
        case 2: h = k * s / den; break;              // band-pass (unity peak)
        default: h = (s * s + 1.0f) / den; break;    // notch
        }
        if (steep) // 24 dB: a second, less resonant stage
        {
            const C den2 = s * s + 1.414f * s + 1.0f;
            switch (type / 2)
            {
            case 0: h *= 1.0f / den2; break;
            case 1: h *= s * s / den2; break;
            case 2: h *= 1.414f * s / den2; break;
            default: h *= (s * s + 1.0f) / den2; break;
            }
        }
    }
    else
    {
        const float k = 4.0f * std::clamp(res, 0.0f, 1.0f);
        const C p = 1.0f + s;
        const C p4 = p * p * p * p;
        // Ladder: 4 one-pole stages in a feedback loop (2-pole variant: tap after stage 2).
        h = steep ? (1.0f + 0.5f * k) / (p4 + k) : (1.0f + 0.25f * k) / (p * p + 0.25f * k);
    }
    const C out = mix * h + (1.0f - mix);
    return std::abs(out);
}

void FilterResponse::refresh()
{
    const int t = juce::roundToInt(processor.paramValue(P::FilterType));
    const float c = processor.paramValue(P::FilterCutoff);
    const float r = processor.paramValue(P::FilterResonance);
    const float m = processor.paramValue(P::FilterMix);
    const bool on = processor.paramValue(P::FilterOn) > 0.5f;
    const float live01 = processor.getEngine().getLiveModValue(modDestinationIndex(P::FilterCutoff));
    const float lc = live01 >= 0.0f ? paramRange(P::FilterCutoff).convertFrom0to1(live01) : -1.0f;
    if (t != type || std::abs(c - cutoff) > 0.01f || std::abs(r - resonance) > 1e-4f || std::abs(m - mix) > 1e-4f
        || on != enabled || std::abs(lc - liveCutoff) > 0.5f)
    {
        type = t;
        cutoff = c;
        resonance = r;
        mix = m;
        enabled = on;
        liveCutoff = lc;
        repaint();
    }
}

float FilterResponse::xForFreq(float f, juce::Rectangle<float> r) const
{
    return r.getX() + r.getWidth() * std::log(f / 20.0f) / std::log(1000.0f);
}

float FilterResponse::freqForX(float x, juce::Rectangle<float> r) const
{
    return 20.0f * std::pow(1000.0f, std::clamp((x - r.getX()) / r.getWidth(), 0.0f, 1.0f));
}

void FilterResponse::paint(juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat();
    drawDisplayWell(g, area, 9, 4);
    const auto r = displayInner(area);

    // Decade lines + labels.
    for (float f : { 100.0f, 1000.0f, 10000.0f })
    {
        const float x = xForFreq(f, r);
        g.setColour(colour::shadowDark.withAlpha(0.3f));
        g.drawVerticalLine(juce::roundToInt(x), r.getY(), r.getBottom());
        materials::drawText(g, f >= 1000.0f ? juce::String(juce::roundToInt(f / 1000.0f)) + "k" : juce::String(juce::roundToInt(f)),
                            juce::Rectangle<float>(x + 3.0f, r.getBottom() - 12.0f, 30.0f, 12.0f),
                            juce::Justification::centredLeft, colour::textDim, Face::Mono, 9.0f, false);
    }

    // dB scale: +18 (top) .. -42 (bottom); 0 dB line.
    auto yForDb = [&](float db) { return juce::jmap(std::clamp(db, -42.0f, 18.0f), 18.0f, -42.0f, r.getY(), r.getBottom()); };
    g.setColour(colour::shadowDark.withAlpha(0.3f));
    g.drawHorizontalLine(juce::roundToInt(yForDb(0.0f)), r.getX(), r.getRight());

    const float fc = liveCutoff > 0.0f ? liveCutoff : cutoff;
    auto curveFor = [&](float cut) {
        juce::Path p;
        const int n = std::max(32, juce::roundToInt(r.getWidth() / 2.0f));
        for (int i = 0; i <= n; ++i)
        {
            const float x = r.getX() + r.getWidth() * static_cast<float>(i) / static_cast<float>(n);
            const float db = juce::Decibels::gainToDecibels(magnitude(type, freqForX(x, r), cut, resonance, mix), -60.0f);
            const float y = yForDb(db);
            i == 0 ? p.startNewSubPath(x, y) : p.lineTo(x, y);
        }
        return p;
    };

    const float alpha = enabled ? 1.0f : 0.35f;
    if (liveCutoff > 0.0f && std::abs(liveCutoff - cutoff) > 1.0f)
    {
        g.setColour(colour::traceGhost.withAlpha(0.7f * alpha));
        g.strokePath(curveFor(cutoff), juce::PathStrokeType(1.2f));
    }
    drawTrace(g, curveFor(fc), r, r.getBottom(), alpha);

    const float cx = xForFreq(std::clamp(fc, 20.0f, 20000.0f), r);
    const float cy = yForDb(juce::Decibels::gainToDecibels(magnitude(type, fc, fc, resonance, mix), -60.0f));
    drawNode(g, { cx, cy }, isMouseOverOrDragging());

    const auto label = (fc >= 1000.0f ? juce::String(fc / 1000.0f, 2) + " kHz" : juce::String(juce::roundToInt(fc)) + " Hz");
    materials::drawText(g, label, r.withHeight(14.0f), juce::Justification::centredRight, colour::accent, Face::Mono,
                        10.0f, false);
    if (!enabled)
        materials::drawText(g, "Bypassed", r.withHeight(14.0f), juce::Justification::centredLeft, colour::textDim);
}

void FilterResponse::mouseDown(const juce::MouseEvent& e)
{
    dragStart = e.position;
    startCutoff01 = cutoffParam->getValue();
    startRes = resonanceParam->getValue();
    cutoffParam->beginChangeGesture();
    resonanceParam->beginChangeGesture();
}

void FilterResponse::mouseDrag(const juce::MouseEvent& e)
{
    const auto r = displayInner(getLocalBounds().toFloat());
    const float fine = e.mods.isShiftDown() ? 0.15f : 1.0f;
    const float targetHz = freqForX(xForFreq(paramRange(P::FilterCutoff).convertFrom0to1(startCutoff01), r)
                                        + (e.position.x - dragStart.x) * fine,
                                    r);
    setNormalised(cutoffParam, paramRange(P::FilterCutoff).convertTo0to1(std::clamp(targetHz, 20.0f, 20000.0f)));
    setNormalised(resonanceParam, startRes + (dragStart.y - e.position.y) / r.getHeight() * fine);
}

void FilterResponse::mouseUp(const juce::MouseEvent&)
{
    cutoffParam->endChangeGesture();
    resonanceParam->endChangeGesture();
}

void FilterResponse::mouseDoubleClick(const juce::MouseEvent&)
{
    for (auto* p : { cutoffParam, resonanceParam })
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost(p->getDefaultValue());
        p->endChangeGesture();
    }
}

// ====================================================================================
EnvelopeDisplay::EnvelopeDisplay(NamiProcessor& p, int envIndex) : processor(p), env(envIndex)
{
    setTitle("Envelope shape");
    setTooltip("Drag the points to edit attack, decay / sustain and release");
    refresh();
}

void EnvelopeDisplay::setEnvelope(int envIndex)
{
    env = envIndex;
    refresh();
    repaint();
}

float EnvelopeDisplay::timeToPos(float ms)
{
    return std::log1p(std::max(ms, 0.0f) / 2.0f) / std::log1p(16000.0f);
}

float EnvelopeDisplay::posToTime(float pos)
{
    return 2.0f * std::expm1(std::clamp(pos, 0.0f, 1.0f) * std::log1p(16000.0f));
}

juce::RangedAudioParameter* EnvelopeDisplay::param(EnvField f) const
{
    return processor.getState().getParameter(paramSpec(envParam(env, f)).id);
}

float EnvelopeDisplay::value(EnvField f) const
{
    return values[static_cast<size_t>(f)];
}

void EnvelopeDisplay::refresh()
{
    bool changed = false;
    for (int f = 0; f < kEnvFields; ++f)
    {
        const float v = processor.paramValue(envParam(env, static_cast<EnvField>(f)));
        if (std::abs(v - values[static_cast<size_t>(f)]) > 1e-5f)
        {
            values[static_cast<size_t>(f)] = v;
            changed = true;
        }
    }
    const float live = processor.getEngine().getLiveSourceValue(static_cast<ModSource>(static_cast<int>(ModSource::Env1) + env));
    if (std::abs(live - liveLevel) > 0.004f)
    {
        liveLevel = live;
        changed = true;
    }
    if (changed)
        repaint();
}

EnvelopeDisplay::Geometry EnvelopeDisplay::geometry() const
{
    Geometry geo;
    auto area = displayInner(getLocalBounds().toFloat());
    area.removeFromRight(14.0f); // live meter
    geo.area = area;
    const float slot = area.getWidth() * 0.27f, hold = area.getWidth() * 0.19f;
    const float top = area.getY() + 4.0f, bottom = area.getBottom();
    const float sus = bottom - (bottom - top) * value(EnvField::Sustain);
    geo.start = { area.getX(), bottom };
    geo.peak = { geo.start.x + slot * timeToPos(value(EnvField::Attack)), top };
    geo.decayEnd = { geo.peak.x + slot * timeToPos(value(EnvField::Decay)), sus };
    geo.sustainEnd = { geo.decayEnd.x + hold, sus };
    geo.releaseEnd = { geo.sustainEnd.x + slot * timeToPos(value(EnvField::Release)), bottom };
    return geo;
}

void EnvelopeDisplay::drawCurve(juce::Graphics& g, const Geometry& geo) const
{
    auto segment = [](juce::Path& p, juce::Point<float> a, juce::Point<float> b, float curve) {
        const float k = 7.0f * std::clamp(curve, -1.0f, 1.0f);
        const int n = std::max(2, juce::roundToInt((b.x - a.x) / 2.0f));
        for (int i = 1; i <= n; ++i)
        {
            const float t = static_cast<float>(i) / static_cast<float>(n);
            const float s = std::abs(k) < 1e-3f ? t : (std::exp(k * t) - 1.0f) / (std::exp(k) - 1.0f);
            p.lineTo(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * s);
        }
    };
    juce::Path curve;
    curve.startNewSubPath(geo.start);
    segment(curve, geo.start, geo.peak, value(EnvField::AttackCurve));
    segment(curve, geo.peak, geo.decayEnd, value(EnvField::DecayCurve));
    curve.lineTo(geo.sustainEnd);
    segment(curve, geo.sustainEnd, geo.releaseEnd, value(EnvField::ReleaseCurve));
    drawTrace(g, curve, geo.area, geo.area.getBottom());

    // Sustain hold marker.
    const float dash[] = { 3.0f, 3.0f };
    juce::Path hold;
    hold.startNewSubPath(geo.sustainEnd.x, geo.area.getY());
    hold.lineTo(geo.sustainEnd.x, geo.area.getBottom());
    juce::Path dashed;
    juce::PathStrokeType(1.0f).createDashedStroke(dashed, hold, dash, 2);
    g.setColour(colour::textDim.withAlpha(0.5f));
    g.fillPath(dashed);

}

int EnvelopeDisplay::hitNode(juce::Point<float> p) const
{
    const auto geo = geometry();
    const juce::Point<float> nodes[] = { geo.peak, geo.decayEnd, geo.releaseEnd };
    int best = -1;
    float bestD = 12.0f;
    for (int i = 0; i < 3; ++i)
        if (const float d = nodes[i].getDistanceFrom(p); d < bestD)
        {
            best = i;
            bestD = d;
        }
    return best;
}

void EnvelopeDisplay::paint(juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    const auto geo = geometry();
    juce::String key("envTrace");
    for (float v : values)
        key << "|" << juce::String(v, 4);
    materials::drawCached(g, bounds, key, [this, geo, bounds](juce::Graphics& ig, juce::Rectangle<float>) {
        ig.addTransform(juce::AffineTransform::translation(-bounds.getX(), -bounds.getY()));
        drawDisplayWell(ig, bounds, 8, 4);
        drawCurve(ig, geo);
    });

    const juce::Point<float> nodes[] = { geo.peak, geo.decayEnd, geo.releaseEnd };
    for (int i = 0; i < 3; ++i)
        drawNode(g, nodes[i], i == hoverNode || i == dragNode);

    // Live level meter (right edge).
    const auto inner = displayInner(bounds);
    auto meter = inner.withTrimmedLeft(inner.getWidth() - 6.0f);
    g.setColour(colour::shadowDark.withAlpha(0.25f));
    g.fillRoundedRectangle(meter, 3.0f);
    const auto lit = meter.withTrimmedTop(meter.getHeight() * (1.0f - std::clamp(liveLevel, 0.0f, 1.0f)));
    g.setColour(modSourceColour(ModSource::Env1));
    g.fillRoundedRectangle(lit, 3.0f);

    if (env == 0)
        materials::drawText(g, "Amp", inner.withHeight(14.0f).withTrimmedRight(14.0f), juce::Justification::centredRight,
                            colour::textDim);
}

void EnvelopeDisplay::mouseMove(const juce::MouseEvent& e)
{
    const int h = hitNode(e.position);
    if (h != hoverNode)
    {
        hoverNode = h;
        setMouseCursor(h >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }
}

void EnvelopeDisplay::mouseExit(const juce::MouseEvent&)
{
    hoverNode = -1;
    repaint();
}

void EnvelopeDisplay::mouseDown(const juce::MouseEvent& e)
{
    dragNode = hitNode(e.position);
    if (dragNode < 0)
        return;
    const EnvField fields[] = { EnvField::Attack, EnvField::Decay, EnvField::Release };
    param(fields[dragNode])->beginChangeGesture();
    if (dragNode == 1)
        param(EnvField::Sustain)->beginChangeGesture();
}

void EnvelopeDisplay::mouseDrag(const juce::MouseEvent& e)
{
    if (dragNode < 0)
        return;
    const auto geo = geometry();
    const float slot = geo.area.getWidth() * 0.27f;
    const EnvField fields[] = { EnvField::Attack, EnvField::Decay, EnvField::Release };
    const float originX = dragNode == 0 ? geo.start.x : (dragNode == 1 ? geo.peak.x : geo.sustainEnd.x);
    const float ms = posToTime((e.position.x - originX) / slot);
    auto* p = param(fields[dragNode]);
    setNormalised(p, p->convertTo0to1(ms));
    if (dragNode == 1)
    {
        const float level = (geo.area.getBottom() - e.position.y) / (geo.area.getBottom() - geo.area.getY() - 4.0f);
        setNormalised(param(EnvField::Sustain), level);
    }
    refresh();
}

void EnvelopeDisplay::mouseUp(const juce::MouseEvent&)
{
    if (dragNode < 0)
        return;
    const EnvField fields[] = { EnvField::Attack, EnvField::Decay, EnvField::Release };
    param(fields[dragNode])->endChangeGesture();
    if (dragNode == 1)
        param(EnvField::Sustain)->endChangeGesture();
    dragNode = -1;
    repaint();
}

// ====================================================================================
LfoEditor::LfoEditor(NamiProcessor& p, int lfoIndex) : processor(p), lfo(lfoIndex)
{
    shape = processor.getLfoShape(lfo);
    setTitle("LFO shape editor");
    setTooltip("Drag points; double-click to add / remove; Alt-drag a segment to bend it; right-click for shapes");
}

void LfoEditor::setLfo(int lfoIndex)
{
    lfo = lfoIndex;
    shape = processor.getLfoShape(lfo);
    repaint();
}

float LfoEditor::evaluate(const dsp::LfoShape& s, float x)
{
    const auto& pts = s.points;
    if (pts.empty())
        return 0.5f;
    size_t seg = 0;
    while (seg + 2 < pts.size() && x >= pts[seg + 1].x)
        ++seg;
    const auto& a = pts[seg];
    const auto& b = pts[std::min(seg + 1, pts.size() - 1)];
    const float w = b.x - a.x;
    const float p = w > 1.0e-6f ? std::clamp((x - a.x) / w, 0.0f, 1.0f) : 1.0f;
    return a.y + (b.y - a.y) * dsp::curveShape(p, a.curve);
}

void LfoEditor::refresh()
{
    // Pick up external changes (preset load, automation of another instance...) a few times a second.
    if (dragPoint < 0 && curveSegment < 0 && ++refreshCounter >= 15)
    {
        refreshCounter = 0;
        if (auto current = processor.getLfoShape(lfo); !(current == shape))
        {
            shape = std::move(current);
            repaint();
        }
    }
    const float ph = processor.getEngine().getLiveLfoPhase(lfo);
    if (std::abs(ph - playhead) > 1e-4f)
    {
        const auto r = plotArea();
        auto column = [&](float phase) {
            return juce::Rectangle<float>(r.getX() + r.getWidth() * phase - 10.0f, 0.0f, 20.0f, static_cast<float>(getHeight()));
        };
        if (playhead >= 0.0f)
            repaint(column(playhead).getSmallestIntegerContainer());
        playhead = ph;
        if (playhead >= 0.0f)
            repaint(column(playhead).getSmallestIntegerContainer());
    }
}

juce::Point<float> LfoEditor::toScreen(const dsp::LfoShape::Point& p) const
{
    const auto r = plotArea();
    return { r.getX() + r.getWidth() * p.x, r.getBottom() - r.getHeight() * p.y };
}

int LfoEditor::hitPoint(juce::Point<float> pos) const
{
    int best = -1;
    float bestD = 10.0f;
    for (size_t i = 0; i < shape.points.size(); ++i)
        if (const float d = toScreen(shape.points[i]).getDistanceFrom(pos); d < bestD)
        {
            best = static_cast<int>(i);
            bestD = d;
        }
    return best;
}

int LfoEditor::segmentAt(float x) const
{
    const auto r = plotArea();
    const float px = std::clamp((x - r.getX()) / r.getWidth(), 0.0f, 1.0f);
    for (size_t i = 0; i + 1 < shape.points.size(); ++i)
        if (px >= shape.points[i].x && px <= shape.points[i + 1].x && shape.points[i + 1].x > shape.points[i].x)
            return static_cast<int>(i);
    return -1;
}

float LfoEditor::snapX(float x) const
{
    return snap ? std::round(x * kGridX * 2.0f) / (kGridX * 2.0f) : x;
}

float LfoEditor::snapY(float y) const
{
    return snap ? std::round(y * kGridY * 2.0f) / (kGridY * 2.0f) : y;
}

void LfoEditor::commit()
{
    processor.setLfoShape(lfo, shape);
}

void LfoEditor::paint(juce::Graphics& g)
{
    const auto r = plotArea();
    // Well + glowing trace: cached per shape (the playhead repaints at 60 Hz).
    materials::drawCached(g, getLocalBounds().toFloat(), "lfoTrace|" + juce::String(shape.toString().hashCode64()),
                          [this](juce::Graphics& ig, juce::Rectangle<float> local) {
                              drawDisplayWell(ig, local, kGridX, kGridY);
                              const auto lr = displayInner(local);
                              juce::Path curve;
                              const int n = std::max(64, juce::roundToInt(lr.getWidth()));
                              for (int i = 0; i <= n; ++i)
                              {
                                  const float x = static_cast<float>(i) / static_cast<float>(n);
                                  const juce::Point<float> p { lr.getX() + lr.getWidth() * x,
                                                               lr.getBottom() - lr.getHeight() * evaluate(shape, x) };
                                  i == 0 ? curve.startNewSubPath(p) : curve.lineTo(p);
                              }
                              drawTrace(ig, curve, lr, lr.getBottom());
                          });

    for (size_t i = 0; i < shape.points.size(); ++i)
        drawNode(g, toScreen(shape.points[i]), static_cast<int>(i) == hoverPoint || static_cast<int>(i) == dragPoint);

    // Segment curve handles (midpoints), only while hovering the editor.
    if (isMouseOver(true))
        for (size_t i = 0; i + 1 < shape.points.size(); ++i)
        {
            const auto& a = shape.points[i];
            const auto& b = shape.points[i + 1];
            if (b.x - a.x < 0.02f)
                continue;
            const float mx = (a.x + b.x) * 0.5f;
            const juce::Point<float> m { r.getX() + r.getWidth() * mx, r.getBottom() - r.getHeight() * evaluate(shape, mx) };
            g.setColour(colour::accent.withAlpha(static_cast<int>(i) == curveSegment ? 0.9f : 0.45f));
            g.drawEllipse(juce::Rectangle<float>(7.0f, 7.0f).withCentre(m), 1.3f);
        }

    if (playhead >= 0.0f)
    {
        const float x = r.getX() + r.getWidth() * playhead;
        const juce::Point<float> p { x, r.getBottom() - r.getHeight() * evaluate(shape, playhead) };
        g.setColour(modSourceColour(ModSource::Lfo1).withAlpha(0.35f));
        g.drawVerticalLine(juce::roundToInt(x), r.getY(), r.getBottom());
        g.setColour(modSourceColour(ModSource::Lfo1).withAlpha(0.3f));
        g.fillEllipse(juce::Rectangle<float>(16.0f, 16.0f).withCentre(p));
        g.setColour(modSourceColour(ModSource::Lfo1));
        g.fillEllipse(juce::Rectangle<float>(7.0f, 7.0f).withCentre(p));
    }
}

void LfoEditor::mouseMove(const juce::MouseEvent& e)
{
    const int h = hitPoint(e.position);
    if (h != hoverPoint)
    {
        hoverPoint = h;
        repaint();
    }
    setMouseCursor(h >= 0 ? juce::MouseCursor::DraggingHandCursor
                          : (e.mods.isAltDown() ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::NormalCursor));
}

void LfoEditor::mouseExit(const juce::MouseEvent&)
{
    hoverPoint = -1;
    repaint();
}

void LfoEditor::mouseDown(const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        showShapeMenu();
        return;
    }
    dragPoint = hitPoint(e.position);
    curveSegment = -1;
    if (dragPoint < 0)
    {
        curveSegment = segmentAt(e.position.x);
        if (curveSegment >= 0)
        {
            curveStartValue = shape.points[static_cast<size_t>(curveSegment)].curve;
            dragStartY = e.position.y;
        }
    }
}

void LfoEditor::mouseDrag(const juce::MouseEvent& e)
{
    const auto r = plotArea();
    if (dragPoint >= 0)
    {
        auto& pts = shape.points;
        const auto i = static_cast<size_t>(dragPoint);
        float y = snapY(std::clamp((r.getBottom() - e.position.y) / r.getHeight(), 0.0f, 1.0f));
        if (i != 0 && i != pts.size() - 1)
        {
            const float x = snapX(std::clamp((e.position.x - r.getX()) / r.getWidth(), 0.0f, 1.0f));
            pts[i].x = std::clamp(x, pts[i - 1].x, pts[i + 1].x);
        }
        pts[i].y = y;
        repaint();
        commit();
    }
    else if (curveSegment >= 0)
    {
        auto& pts = shape.points;
        const auto i = static_cast<size_t>(curveSegment);
        const float dir = pts[i + 1].y >= pts[i].y ? 1.0f : -1.0f;
        pts[i].curve = std::clamp(curveStartValue + dir * (e.position.y - dragStartY) / 80.0f, -1.0f, 1.0f);
        repaint();
        commit();
    }
}

void LfoEditor::mouseUp(const juce::MouseEvent&)
{
    if (dragPoint >= 0 || curveSegment >= 0)
        commit();
    dragPoint = curveSegment = -1;
    repaint();
}

void LfoEditor::mouseDoubleClick(const juce::MouseEvent& e)
{
    const auto r = plotArea();
    auto& pts = shape.points;
    if (const int h = hitPoint(e.position); h >= 0)
    {
        if (h > 0 && h < static_cast<int>(pts.size()) - 1)
            pts.erase(pts.begin() + h);
        else
            return;
    }
    else if (const int seg = segmentAt(e.position.x); seg >= 0 && e.mods.isAltDown())
    {
        pts[static_cast<size_t>(seg)].curve = 0.0f;
    }
    else if (static_cast<int>(pts.size()) < dsp::LfoShape::kMaxPoints)
    {
        const float x = snapX(std::clamp((e.position.x - r.getX()) / r.getWidth(), 0.001f, 0.999f));
        const float y = snapY(std::clamp((r.getBottom() - e.position.y) / r.getHeight(), 0.0f, 1.0f));
        pts.push_back({ x, y, 0.0f });
        shape.sanitise();
    }
    hoverPoint = -1;
    repaint();
    commit();
}

void LfoEditor::showShapeMenu()
{
    juce::PopupMenu menu;
    menu.addSectionHeader("LFO " + juce::String(lfo + 1) + " shape");
    menu.addItem(1, "Sine");
    menu.addItem(2, "Triangle");
    menu.addItem(3, "Saw up");
    menu.addItem(4, "Saw down");
    menu.addItem(5, "Square");
    menu.addSeparator();
    menu.addItem(6, "Invert");
    menu.addItem(7, "Flip horizontally");
    menu.addSeparator();
    menu.addItem(8, "Snap to grid", true, snap);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this),
                       [safe = juce::Component::SafePointer<LfoEditor>(this)](int result) {
                           if (safe == nullptr || result <= 0)
                               return;
                           auto& s = safe->shape;
                           switch (result)
                           {
                           case 1: s = dsp::LfoShape::sine(); break;
                           case 2: s = dsp::LfoShape::triangle(); break;
                           case 3: s = dsp::LfoShape::sawUp(); break;
                           case 4: s = dsp::LfoShape::sawDown(); break;
                           case 5: s = dsp::LfoShape::square(); break;
                           case 6:
                               for (auto& p : s.points)
                                   p.y = 1.0f - p.y;
                               break;
                           case 7:
                           {
                               dsp::LfoShape flipped;
                               for (auto it = s.points.rbegin(); it != s.points.rend(); ++it)
                                   flipped.points.push_back({ 1.0f - it->x, it->y, 0.0f });
                               // A segment's curve belongs to its start point: mirror it onto the new start.
                               for (size_t i = 0; i + 1 < flipped.points.size(); ++i)
                                   flipped.points[i].curve = -s.points[s.points.size() - 2 - i].curve;
                               s = flipped;
                               break;
                           }
                           case 8: safe->snap = !safe->snap; return;
                           default: return;
                           }
                           s.sanitise();
                           safe->commit();
                           safe->repaint();
                       });
}
} // namespace nami::ui
