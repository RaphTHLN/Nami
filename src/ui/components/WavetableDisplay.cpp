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
    const auto& p = kotoba::paletteFor(*this);
    const auto inner = kotoba::display::paintBackground(g, getLocalBounds().toFloat(), p);
    const auto plot = inner.reduced(16.0f, 12.0f);

    // Faint grey stack of every frame, back to front (cached bitmap).
    const float scale = std::max(1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    const auto key = juce::String::toHexString(static_cast<juce::int64>(reinterpret_cast<juce::pointer_sized_int>(table.get())))
                     + "|" + juce::String(static_cast<int>(frames.size())) + "|" + inner.toString() + "|"
                     + juce::String(scale, 3);
    if (key != stackKey)
    {
        stackKey = key;
        stackImage = juce::Image(juce::Image::ARGB, std::max(1, juce::roundToInt(inner.getWidth() * scale)),
                                 std::max(1, juce::roundToInt(inner.getHeight() * scale)), true);
        juce::Graphics ig(stackImage);
        ig.addTransform(juce::AffineTransform::translation(-inner.getX(), -inner.getY()).scaled(scale));
        const int count = static_cast<int>(frames.size());
        for (int k = count - 1; k >= 0; --k)
        {
            const float depth = count > 1 ? static_cast<float>(k) / static_cast<float>(count - 1) : 0.0f;
            ig.setColour(p.textMuted.withAlpha(0.12f + 0.28f * (1.0f - depth)));
            ig.strokePath(framePath(frames[static_cast<size_t>(k)], plot, depth), juce::PathStrokeType(0.8f));
        }
    }
    g.drawImage(stackImage, inner, juce::RectanglePlacement::stretchToFit);

    if (table == nullptr)
        return;
    juce::Graphics::ScopedSaveState state(g);
    g.reduceClipRegion(inner.toNearestInt());

    const float pos = livePosition >= 0.0f ? livePosition : position;
    const auto cur = framePath(frameAt(pos), plot, pos);
    const auto zero = framePath(std::vector<float>(kPointsPerFrame, 0.0f), plot, pos).getBounds();
    if (livePosition >= 0.0f) // the un-modulated (knob) position
        kotoba::display::paintCurve(g, framePath(frameAt(position), plot, position), p, std::nanf(""), true);
    kotoba::display::paintCurve(g, cur, p, zero.getCentreY());

    const int n = table->getNumFrames();
    const int frame = juce::roundToInt(pos * static_cast<float>(n - 1)) + 1;
    theme::drawText(g, *this, "FRAME", inner.reduced(10.0f, 6.0f).withHeight(14.0f), juce::Justification::centredLeft,
                    p.textMuted, kotoba::type::caption);
    theme::drawText(g, *this, juce::String(frame).paddedLeft('0', 3) + " / " + juce::String(n).paddedLeft('0', 3),
                    inner.reduced(10.0f, 6.0f).withHeight(14.0f).withTrimmedLeft(44.0f), juce::Justification::centredLeft,
                    p.textMuted, kotoba::type::valueSm);
}
} // namespace nami::ui
