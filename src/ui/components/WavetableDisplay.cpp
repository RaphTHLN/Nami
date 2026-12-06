#include "ui/components/WavetableDisplay.h"

namespace nami::ui
{
namespace
{
// 3D stack geometry, as fractions of the plot area.
constexpr float kDepthX = 0.16f;
constexpr float kDepthY = 0.36f;
constexpr float kDepthShrink = 0.18f;
} // namespace

WavetableDisplay::WavetableDisplay()
{
    setInterceptsMouseClicks(false, false);
}

void WavetableDisplay::setWavetable(dsp::WavetablePtr t)
{
    if (t == table)
        return;
    table = std::move(t);
    rebuildFrames();
    repaint();
}

void WavetableDisplay::setPosition(float base, float live)
{
    base = std::clamp(base, 0.0f, 1.0f);
    if (std::abs(base - position) < 1e-4f && std::abs(live - livePosition) < 1e-4f)
        return;
    position = base;
    livePosition = live;
    repaint();
}

void WavetableDisplay::rebuildFrames()
{
    frames.clear();
    if (table == nullptr)
        return;
    const int n = table->getNumFrames();
    const int drawn = std::min(n, kMaxDrawnFrames);
    for (int k = 0; k < drawn; ++k)
        frames.push_back(frameAt(drawn > 1 ? static_cast<float>(k) / static_cast<float>(drawn - 1) : 0.0f));
}

std::vector<float> WavetableDisplay::frameAt(float where) const
{
    std::vector<float> out(kPointsPerFrame, 0.0f);
    if (table == nullptr)
        return out;
    const int n = table->getNumFrames();
    const auto& src = table->getSourceFrames();
    const float fp = std::clamp(where, 0.0f, 1.0f) * static_cast<float>(n - 1);
    const int f0 = std::clamp(static_cast<int>(fp), 0, n - 1);
    const int f1 = std::min(f0 + 1, n - 1);
    const float t = fp - static_cast<float>(f0);
    for (int i = 0; i < kPointsPerFrame; ++i)
    {
        const auto s = static_cast<size_t>(i * dsp::Wavetable::kSize / kPointsPerFrame);
        const float a = src[static_cast<size_t>(f0) * dsp::Wavetable::kSize + s];
        const float c = src[static_cast<size_t>(f1) * dsp::Wavetable::kSize + s];
        out[static_cast<size_t>(i)] = a + (c - a) * t;
    }
    return out;
}

juce::Path WavetableDisplay::framePath(const std::vector<float>& s, juce::Rectangle<float> area, float depth) const
{
    // depth 0 = front (bottom-left), 1 = back (top-right).
    const float w = area.getWidth() * (1.0f - kDepthX) * (1.0f - kDepthShrink * depth);
    const float x0 = area.getX() + area.getWidth() * kDepthX * depth;
    const float amp = area.getHeight() * 0.27f * (1.0f - 0.4f * kDepthShrink * depth);
    const float yc = area.getBottom() - area.getHeight() * 0.30f - area.getHeight() * kDepthY * depth;
    juce::Path p;
    for (size_t i = 0; i < s.size(); ++i)
    {
        const float x = x0 + w * static_cast<float>(i) / static_cast<float>(s.size() - 1);
        const float y = yc - amp * std::clamp(s[i], -1.2f, 1.2f);
        i == 0 ? p.startNewSubPath(x, y) : p.lineTo(x, y);
    }
    return p;
}

void WavetableDisplay::paint(juce::Graphics& g)
{
    using namespace theme;
    const auto b = getLocalBounds().toFloat().reduced(4.0f);
    const auto plot = b.reduced(16.0f, 12.0f);

    // Well, grid and the ghost stack only change with the table: cached bitmap.
    const auto key = "wtStack|" + juce::String::toHexString(static_cast<juce::int64>(reinterpret_cast<juce::pointer_sized_int>(table.get())))
                     + "|" + juce::String(static_cast<int>(frames.size()));
    materials::drawCached(g, b, key, [this, plot, b](juce::Graphics& ig, juce::Rectangle<float> local) {
        juce::Path w;
        w.addRoundedRectangle(local, kWellRadius);
        materials::inset(ig, w, 5.0f);
        ig.reduceClipRegion(w);
        ig.setColour(colour::shadowDark.withAlpha(0.35f));
        for (float x = 16.0f; x < local.getRight() - 8.0f; x += 16.0f)
            for (float y = 14.0f; y < local.getBottom() - 8.0f; y += 16.0f)
                ig.fillEllipse(x - 0.7f, y - 0.7f, 1.4f, 1.4f);
        const auto localPlot = plot.translated(-b.getX(), -b.getY());
        const int count = static_cast<int>(frames.size());
        for (int k = count - 1; k >= 0; --k)
        {
            const float depth = count > 1 ? static_cast<float>(k) / static_cast<float>(count - 1) : 0.0f;
            ig.setColour(colour::traceGhost.withAlpha(0.18f + 0.30f * (1.0f - depth)));
            ig.strokePath(framePath(frames[static_cast<size_t>(k)], localPlot, depth), juce::PathStrokeType(0.9f));
        }
    });

    juce::Path well;
    well.addRoundedRectangle(b, kWellRadius);
    juce::Graphics::ScopedSaveState state(g);
    g.reduceClipRegion(well);

    if (table == nullptr)
        return;
    const float pos = livePosition >= 0.0f ? livePosition : position;
    const auto cur = frameAt(pos);
    const auto p = framePath(cur, plot, pos);

    // Gradient fill between the trace and its zero line.
    const auto zero = framePath(std::vector<float>(kPointsPerFrame, 0.0f), plot, pos).getBounds();
    auto fill = p;
    fill.lineTo(zero.getRight(), zero.getCentreY());
    fill.lineTo(zero.getX(), zero.getCentreY());
    fill.closeSubPath();
    const auto fb = fill.getBounds();
    g.setGradientFill(juce::ColourGradient(colour::accent.withAlpha(0.22f), fb.getX(), fb.getY(),
                                           colour::accent2.withAlpha(0.04f), fb.getX(), fb.getBottom(), false));
    g.fillPath(fill);

    if (livePosition >= 0.0f) // ghost of the un-modulated (knob) position
    {
        g.setColour(colour::accent.withAlpha(0.35f));
        g.strokePath(framePath(frameAt(position), plot, position), juce::PathStrokeType(1.0f));
    }
    materials::strokeWithGlow(g, p, colour::accent.interpolatedWith(colour::accent2, 0.5f), 0.0f, 10.0f, 0.35f);
    g.setGradientFill(materials::accentGradient(p.getBounds()));
    g.strokePath(p, juce::PathStrokeType(2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const int n = table->getNumFrames();
    const int frame = juce::roundToInt(pos * static_cast<float>(n - 1)) + 1;
    materials::drawText(g, "FRAME " + juce::String(frame).paddedLeft('0', 3) + " / " + juce::String(n).paddedLeft('0', 3),
                        b.reduced(16.0f, 10.0f), juce::Justification::topLeft, colour::textDim, Face::Mono, 10.5f, false);
}
} // namespace nami::ui
