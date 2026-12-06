#include "ui/components/CrtDisplay.h"

namespace nami::ui
{
namespace
{
// 3D stack geometry, as fractions of the screen.
constexpr float kDepthX = 0.20f;
constexpr float kDepthY = 0.34f;
constexpr float kDepthShrink = 0.22f;
} // namespace

CrtDisplay::CrtDisplay()
{
    setOpaque(false);
    setInterceptsMouseClicks(false, false);
}

void CrtDisplay::setWavetable(dsp::WavetablePtr t)
{
    if (t == table)
        return;
    table = std::move(t);
    rebuildFrames();
    repaint();
}

void CrtDisplay::setPosition(float base, float live)
{
    if (std::abs(base - position) < 1e-4f && std::abs(live - livePosition) < 1e-4f)
        return;
    position = std::clamp(base, 0.0f, 1.0f);
    livePosition = live;
    repaint();
}

void CrtDisplay::rebuildFrames()
{
    frames.clear();
    frameIndex.clear();
    if (table == nullptr)
        return;
    const int n = table->getNumFrames();
    const int drawn = std::min(n, kMaxDrawnFrames);
    const auto& src = table->getSourceFrames();
    for (int k = 0; k < drawn; ++k)
    {
        const int f = drawn > 1 ? juce::roundToInt(static_cast<float>(k) * static_cast<float>(n - 1) / static_cast<float>(drawn - 1)) : 0;
        std::vector<float> pts(kPointsPerFrame);
        for (int i = 0; i < kPointsPerFrame; ++i)
        {
            const auto s = static_cast<size_t>(f) * dsp::Wavetable::kSize
                           + static_cast<size_t>(i * dsp::Wavetable::kSize / kPointsPerFrame);
            pts[static_cast<size_t>(i)] = src[s];
        }
        frames.push_back(std::move(pts));
        frameIndex.push_back(f);
    }
}

juce::Path CrtDisplay::framePath(const std::vector<float>& s, juce::Rectangle<float> area, float depth) const
{
    // depth 0 = front (bottom-left), 1 = back (top-right).
    const float w = area.getWidth() * (1.0f - kDepthX) * (1.0f - kDepthShrink * depth);
    const float x0 = area.getX() + area.getWidth() * kDepthX * depth;
    const float amp = area.getHeight() * 0.27f * (1.0f - 0.3f * kDepthShrink * depth);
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

void CrtDisplay::paint(juce::Graphics& g)
{
    using namespace theme;
    const auto b = getLocalBounds().toFloat();
    const float bezelR = 10.0f;

    // Bezel: moulded black surround, lit edge top-left.
    g.setColour(juce::Colours::black.withAlpha(0.5f));
    g.fillRoundedRectangle(b.translated(1.0f, 1.5f), bezelR);
    juce::ColourGradient bezel(juce::Colour(0xff3a3c3f), b.getX(), b.getY(), juce::Colour(0xff0c0d0e), b.getRight(),
                               b.getBottom(), false);
    g.setGradientFill(bezel);
    g.fillRoundedRectangle(b, bezelR);

    // Tube face (slightly curved: big corner radius, darker edges).
    const auto screen = b.reduced(7.0f);
    juce::Path face;
    face.addRoundedRectangle(screen, 14.0f);
    juce::Graphics::ScopedSaveState state(g);
    g.reduceClipRegion(face);

    juce::ColourGradient glow(colour::crtGlass.brighter(0.35f).withMultipliedSaturation(1.4f), screen.getCentreX(),
                              screen.getCentreY(), colour::crtGlass, screen.getX(), screen.getY(), true);
    g.setGradientFill(glow);
    g.fillRect(screen);

    // Graticule.
    g.setColour(colour::crtPhosphorDim.withAlpha(0.18f));
    for (int i = 1; i < 8; ++i)
    {
        const float x = screen.getX() + screen.getWidth() * static_cast<float>(i) / 8.0f;
        g.drawVerticalLine(juce::roundToInt(x), screen.getY(), screen.getBottom());
    }
    for (int i = 1; i < 4; ++i)
    {
        const float y = screen.getY() + screen.getHeight() * static_cast<float>(i) / 4.0f;
        g.drawHorizontalLine(juce::roundToInt(y), screen.getX(), screen.getRight());
    }

    // 3D frame stack, back to front.
    const auto plot = screen.reduced(12.0f, 8.0f);
    const int count = static_cast<int>(frames.size());
    const int numTableFrames = table != nullptr ? table->getNumFrames() : 1;
    for (int k = count - 1; k >= 0; --k)
    {
        const float depth = count > 1 ? static_cast<float>(k) / static_cast<float>(count - 1) : 0.0f;
        const auto p = framePath(frames[static_cast<size_t>(k)], plot, depth);
        g.setColour(colour::crtPhosphor.withAlpha(0.10f + 0.22f * (1.0f - depth)));
        g.strokePath(p, juce::PathStrokeType(1.0f));
    }

    // Current frame (live position if modulated), drawn on top with bloom.
    if (table != nullptr)
    {
        const float pos = livePosition >= 0.0f ? livePosition : position;
        const auto& src = table->getSourceFrames();
        auto frameAt = [&](float where) {
            const float fp = where * static_cast<float>(numTableFrames - 1);
            const int f0 = std::clamp(static_cast<int>(fp), 0, numTableFrames - 1);
            const int f1 = std::min(f0 + 1, numTableFrames - 1);
            const float t = fp - static_cast<float>(f0);
            std::vector<float> out(kPointsPerFrame);
            for (int i = 0; i < kPointsPerFrame; ++i)
            {
                const auto s = static_cast<size_t>(i * dsp::Wavetable::kSize / kPointsPerFrame);
                const float a = src[static_cast<size_t>(f0) * dsp::Wavetable::kSize + s];
                const float c = src[static_cast<size_t>(f1) * dsp::Wavetable::kSize + s];
                out[static_cast<size_t>(i)] = a + (c - a) * t;
            }
            return out;
        };
        const float fpos = pos * static_cast<float>(numTableFrames - 1);
        const auto cur = frameAt(pos);
        const auto p = framePath(cur, plot, pos);
        // Faint fill between the trace and its zero line gives the frame some body.
        auto fill = p;
        const auto zero = framePath(std::vector<float>(kPointsPerFrame, 0.0f), plot, pos).getBounds();
        fill.lineTo(zero.getRight(), zero.getCentreY());
        fill.lineTo(zero.getX(), zero.getCentreY());
        fill.closeSubPath();
        g.setColour(colour::crtPhosphor.withAlpha(0.08f));
        g.fillPath(fill);
        if (livePosition >= 0.0f) // ghost at the un-modulated (knob) position
        {
            g.setColour(colour::crtPhosphor.withAlpha(0.45f));
            g.strokePath(framePath(frameAt(position), plot, position), juce::PathStrokeType(0.9f));
        }
        materials::strokeWithGlow(g, p, colour::crtPhosphor, 1.8f, 9.0f, 0.30f);

        // Read-out in phosphor text.
        g.setColour(colour::crtPhosphor.withAlpha(0.85f));
        g.setFont(font(Face::Mono, 10.5f));
        g.drawText("FRAME " + juce::String(juce::roundToInt(fpos) + 1).paddedLeft('0', 3) + "/"
                       + juce::String(numTableFrames).paddedLeft('0', 3),
                   screen.reduced(10.0f, 6.0f), juce::Justification::topLeft);
    }

    // Scanlines.
    g.setColour(juce::Colours::black.withAlpha(0.22f));
    for (float y = screen.getY(); y < screen.getBottom(); y += 2.0f)
        g.fillRect(screen.getX(), y, screen.getWidth(), 0.7f);

    // Vignette (tube curvature) and glass reflection from the top-left light.
    juce::ColourGradient vignette(juce::Colours::transparentBlack, screen.getCentreX(), screen.getCentreY(),
                                  juce::Colours::black.withAlpha(0.65f), screen.getX(), screen.getY(), true);
    vignette.addColour(0.65, juce::Colours::transparentBlack);
    g.setGradientFill(vignette);
    g.fillRect(screen);
    juce::ColourGradient refl(juce::Colours::white.withAlpha(0.13f), screen.getX(), screen.getY(),
                              juce::Colours::transparentWhite, screen.getX() + screen.getWidth() * 0.45f,
                              screen.getY() + screen.getHeight() * 0.6f, false);
    g.setGradientFill(refl);
    juce::Path sheen;
    sheen.addEllipse(screen.getX() - screen.getWidth() * 0.2f, screen.getY() - screen.getHeight() * 0.5f,
                     screen.getWidth() * 0.9f, screen.getHeight() * 0.95f);
    g.fillPath(sheen);
}
} // namespace nami::ui
