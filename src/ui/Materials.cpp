#include "ui/Materials.h"

#include <map>

namespace nami::ui::materials
{
namespace
{
// ---- small deterministic noise toolkit -------------------------------------------
inline uint32_t hash(uint32_t x) noexcept
{
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}
inline float hashFloat(uint32_t x) noexcept { return static_cast<float>(hash(x) & 0xffffffu) / 16777215.0f; }
inline float smooth(float t) noexcept { return t * t * (3.0f - 2.0f * t); }

/** 1D value noise in [0, 1]. */
float noise1(float x, uint32_t seed) noexcept
{
    const float fl = std::floor(x);
    const auto i = static_cast<int32_t>(fl);
    const float t = smooth(x - fl);
    const float a = hashFloat(static_cast<uint32_t>(i) * 0x9e3779b1u + seed);
    const float b = hashFloat(static_cast<uint32_t>(i + 1) * 0x9e3779b1u + seed);
    return a + (b - a) * t;
}

/** 2D value noise in [0, 1]. */
float noise2(float x, float y, uint32_t seed) noexcept
{
    const float fx = std::floor(x), fy = std::floor(y);
    const auto ix = static_cast<int32_t>(fx), iy = static_cast<int32_t>(fy);
    const float tx = smooth(x - fx), ty = smooth(y - fy);
    auto h = [seed](int32_t a, int32_t b) {
        return hashFloat(static_cast<uint32_t>(a) * 0x8da6b343u ^ static_cast<uint32_t>(b) * 0xd8163841u ^ seed);
    };
    const float a = h(ix, iy), b = h(ix + 1, iy), c = h(ix, iy + 1), d = h(ix + 1, iy + 1);
    return (a + (b - a) * tx) + ((c + (d - c) * tx) - (a + (b - a) * tx)) * ty;
}

inline juce::uint8 toByte(float v) noexcept
{
    return static_cast<juce::uint8>(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f);
}

/** Small cache of rendered textures keyed by a descriptive string. */
juce::Image cached(const juce::String& key, const std::function<juce::Image()>& make)
{
    static std::map<juce::String, juce::Image> cache;
    if (auto it = cache.find(key); it != cache.end())
        return it->second;
    if (cache.size() > 48)
        cache.clear();
    auto img = make();
    cache[key] = img;
    return img;
}

juce::Image renderBrushed(int w, int h, juce::Colour base, float grain, float scale, uint32_t seed)
{
    juce::Image img(juce::Image::RGB, w, h, false);
    juce::Image::BitmapData px(img, juce::Image::BitmapData::writeOnly);
    const float br = base.getFloatRed(), bg = base.getFloatGreen(), bb = base.getFloatBlue();
    const float lum = 0.2126f * br + 0.7152f * bg + 0.0722f * bb;
    const float sheenGain = 0.25f + 0.75f * lum; // dark anodised metal reflects less
    const float inv = 1.0f / scale; // work in logical units so the grain looks the same at every zoom
    for (int y = 0; y < h; ++y)
    {
        const float ly = static_cast<float>(y) * inv;
        // Each physical row gets its own streak pattern (rows are the brushing tracks).
        const auto row = static_cast<uint32_t>(y) * 0x45d9f3bu + seed;
        const float rowTone = (hashFloat(row) - 0.5f) * 0.35f;
        const float vy = static_cast<float>(y) / static_cast<float>(std::max(1, h - 1));
        for (int x = 0; x < w; ++x)
        {
            const float lx = static_cast<float>(x) * inv;
            const float vx = static_cast<float>(x) / static_cast<float>(std::max(1, w - 1));
            // Streaks: long horizontal correlation, very short vertical one.
            const float streak = (noise1(lx / 180.0f, row) - 0.5f) * 0.6f + (noise1(lx / 23.0f, row ^ 0x1234u) - 0.5f) * 0.4f;
            const float mottling = (noise2(lx / 140.0f, ly / 60.0f, seed ^ 0xabcdu) - 0.5f) * 0.25f;
            // Anisotropic sheen: a broad vertical band (horizontal grain spreads highlights
            // perpendicular to itself), stronger near the top where the light hits.
            const float band = std::exp(-std::pow((vx - 0.28f) / 0.30f, 2.0f));
            const float sheen = (0.10f * band * (1.0f - 0.55f * vy) + 0.05f * (1.0f - vy)) * sheenGain;
            const float grainAmt = grain * (0.8f + 1.2f * band); // streaks show most in the highlight
            const float v = (streak + rowTone) * grainAmt + mottling * grain * 0.6f + sheen;
            px.setPixelColour(x, y, juce::Colour::fromFloatRGBA(br + v, bg + v, bb + v, 1.0f));
        }
    }
    return img;
}

juce::Image renderWalnut(int w, int h, float scale, uint32_t seed)
{
    juce::Image img(juce::Image::RGB, w, h, false);
    juce::Image::BitmapData px(img, juce::Image::BitmapData::writeOnly);
    const auto dark = theme::colour::walnut, light = theme::colour::walnutLight;
    const float inv = 1.0f / scale;
    for (int y = 0; y < h; ++y)
    {
        const float ly = static_cast<float>(y) * inv;
        for (int x = 0; x < w; ++x)
        {
            const float lx = static_cast<float>(x) * inv;
            const float vx = static_cast<float>(x) / static_cast<float>(std::max(1, w - 1));
            // Flowing vertical grain: distorted stripes.
            const float warp = 9.0f * noise2(lx / 30.0f, ly / 160.0f, seed) + 3.0f * noise2(lx / 9.0f, ly / 40.0f, seed ^ 77u);
            const float rings = 0.5f + 0.5f * std::sin((lx + warp) * 0.42f + 2.0f * noise1(ly / 220.0f, seed));
            const float figure = noise2(lx / 6.0f, ly / 90.0f, seed ^ 0x55u);
            float t = 0.08f + 0.62f * std::pow(rings, 4.0f) + 0.30f * figure * figure;
            // Pores: short dark vertical dashes.
            const float pore = noise2(lx * 1.3f, ly / 3.0f, seed ^ 0x999u);
            if (pore > 0.86f)
                t -= (pore - 0.86f) * 2.5f;
            // Satin varnish: lit from the left, rounded edge falls off on the right.
            const float lit = 0.18f * std::exp(-std::pow((vx - 0.25f) / 0.25f, 2.0f)) - 0.22f * std::pow(vx, 3.0f);
            auto c = dark.interpolatedWith(light, std::clamp(t, 0.0f, 1.0f));
            px.setPixelColour(x, y, c.brighter(0.0f).withMultipliedBrightness(1.0f + lit));
        }
    }
    return img;
}

void drawImageIn(juce::Graphics& g, const juce::Image& img, juce::Rectangle<float> area)
{
    g.setOpacity(1.0f); // drawImage uses the current colour's alpha
    g.drawImage(img, area, juce::RectanglePlacement::stretchToFit);
}

juce::String keyFor(const char* kind, juce::Rectangle<float> area, float scale, uint32_t seed, juce::Colour c = {})
{
    return juce::String(kind) + "_" + juce::String(juce::roundToInt(area.getWidth() * scale)) + "x"
           + juce::String(juce::roundToInt(area.getHeight() * scale)) + "_" + juce::String(seed) + "_"
           + c.toString() + "_" + juce::String(scale, 3);
}
} // namespace

// ------------------------------------------------------------------------------------
void drawBrushedMetal(juce::Graphics& g, juce::Rectangle<float> area, juce::Colour base, float grainStrength,
                      float scale, uint32_t seed)
{
    const int w = std::max(1, juce::roundToInt(area.getWidth() * scale));
    const int h = std::max(1, juce::roundToInt(area.getHeight() * scale));
    const auto img = cached(keyFor("metal", area, scale, seed, base) + juce::String(grainStrength),
                            [&] { return renderBrushed(w, h, base, grainStrength, scale, seed); });
    drawImageIn(g, img, area);
}

void drawWalnut(juce::Graphics& g, juce::Rectangle<float> area, float scale, uint32_t seed)
{
    const int w = std::max(1, juce::roundToInt(area.getWidth() * scale));
    const int h = std::max(1, juce::roundToInt(area.getHeight() * scale));
    const auto img = cached(keyFor("walnut", area, scale, seed), [&] { return renderWalnut(w, h, scale, seed); });
    drawImageIn(g, img, area);
    // Edge chamfers: light on the left edge, dark seam on the right.
    g.setColour(juce::Colours::white.withAlpha(0.10f));
    g.fillRect(area.withWidth(1.5f));
    g.setGradientFill(juce::ColourGradient(juce::Colours::transparentBlack, area.getRight() - 6.0f, 0.0f,
                                           juce::Colours::black.withAlpha(0.45f), area.getRight(), 0.0f, false));
    g.fillRect(area.withLeft(area.getRight() - 6.0f));
}

void drawPlate(juce::Graphics& g, juce::Rectangle<float> area, float scale, uint32_t seed)
{
    const float r = theme::kPlateRadius;
    juce::Path plate;
    plate.addRoundedRectangle(area, r);

    // Groove around the plate (the plate sits slightly below the frame).
    g.setColour(juce::Colours::black.withAlpha(0.35f));
    g.fillRoundedRectangle(area.expanded(1.5f), r + 1.5f);
    g.setColour(juce::Colours::white.withAlpha(0.35f)); // lit lower-right lip of the frame
    g.drawRoundedRectangle(area.expanded(2.0f).translated(0.6f, 0.8f), r + 2.0f, 0.8f);

    {
        juce::Graphics::ScopedSaveState s(g);
        g.reduceClipRegion(plate);
        drawBrushedMetal(g, area, theme::colour::graphite, 0.10f, scale, seed);
        // Inner shadow along the top / left (recessed), soft highlight bottom / right.
        g.setGradientFill(juce::ColourGradient(juce::Colours::black.withAlpha(0.45f), area.getX(), area.getY(),
                                               juce::Colours::transparentBlack, area.getX(), area.getY() + 7.0f, false));
        g.fillRect(area.withHeight(7.0f));
        g.setGradientFill(juce::ColourGradient(juce::Colours::black.withAlpha(0.30f), area.getX(), area.getY(),
                                               juce::Colours::transparentBlack, area.getX() + 6.0f, area.getY(), false));
        g.fillRect(area.withWidth(6.0f));
    }
    g.setColour(juce::Colours::white.withAlpha(0.07f));
    g.drawRoundedRectangle(area.reduced(0.5f), r, 1.0f);
}

void drawScrew(juce::Graphics& g, juce::Point<float> c, float d, float angle)
{
    const float r = d * 0.5f;
    // Countersink shadow.
    g.setColour(juce::Colours::black.withAlpha(0.45f));
    g.fillEllipse(c.x - r - 1.0f, c.y - r - 0.5f, d + 2.5f, d + 2.5f);
    // Dome: brighter towards the light.
    juce::ColourGradient dome(juce::Colour(0xffeef0f2), c.x - r * 0.45f, c.y - r * 0.55f, juce::Colour(0xff5e6166),
                              c.x + r * 0.9f, c.y + r * 0.9f, true);
    dome.addColour(0.55, juce::Colour(0xffa9adb2));
    g.setGradientFill(dome);
    g.fillEllipse(c.x - r, c.y - r, d, d);
    g.setColour(juce::Colours::black.withAlpha(0.5f));
    g.drawEllipse(c.x - r, c.y - r, d, d, 0.6f);

    // Phillips cross: dark slot + lit wall on the side facing the light.
    const auto t = juce::AffineTransform::rotation(angle, c.x, c.y);
    const float len = d * 0.62f, w = d * 0.16f;
    juce::Path cross;
    cross.addRoundedRectangle(c.x - len * 0.5f, c.y - w * 0.5f, len, w, w * 0.4f);
    cross.addRoundedRectangle(c.x - w * 0.5f, c.y - len * 0.5f, w, len, w * 0.4f);
    cross.setUsingNonZeroWinding(true);
    g.setColour(juce::Colour(0xff1c1d1f));
    g.fillPath(cross, t);
    g.setColour(juce::Colours::white.withAlpha(0.35f));
    g.strokePath(cross, juce::PathStrokeType(0.5f), t.translated(0.5f, 0.6f));
}

void drawDropShadow(juce::Graphics& g, const juce::Path& shape, float elevation, float opacity)
{
    const juce::DropShadow ds(juce::Colours::black.withAlpha(opacity), juce::roundToInt(elevation * 2.2f),
                              { juce::roundToInt(theme::kShadowDx * elevation * 0.5f),
                                juce::roundToInt(theme::kShadowDy * elevation * 0.5f) });
    ds.drawForPath(g, shape);
}

void drawSilkscreen(juce::Graphics& g, const juce::String& text, juce::Rectangle<float> area,
                    juce::Justification just, juce::Colour colour, theme::Face face, float size)
{
    juce::AttributedString s;
    s.setJustification(just);
    s.append(text.toUpperCase(), theme::font(face, size).withExtraKerningFactor(theme::kLabelTracking), colour);
    juce::TextLayout layout;
    layout.createLayout(s, area.getWidth() + 20.0f);
    const float h = layout.getHeight();
    auto box = area;
    if (just.testFlags(juce::Justification::verticallyCentred))
        box = box.withSizeKeepingCentre(area.getWidth(), h);
    else if (just.testFlags(juce::Justification::bottom))
        box = box.removeFromBottom(h);
    else
        box = box.removeFromTop(h);
    layout.draw(g, box.withWidth(area.getWidth()));
}

void strokeWithGlow(juce::Graphics& g, const juce::Path& p, juce::Colour c, float coreWidth, float glowWidth,
                    float glowAlpha)
{
    constexpr int steps = 5;
    for (int i = steps; i >= 1; --i)
    {
        const float t = static_cast<float>(i) / steps;
        g.setColour(c.withAlpha(glowAlpha * (1.0f - t) * (1.0f - t) + 0.02f));
        g.strokePath(p, juce::PathStrokeType(coreWidth + glowWidth * t, juce::PathStrokeType::curved,
                                             juce::PathStrokeType::rounded));
    }
    g.setColour(c);
    g.strokePath(p, juce::PathStrokeType(coreWidth, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour(c.interpolatedWith(juce::Colours::white, 0.6f).withAlpha(0.8f));
    g.strokePath(p, juce::PathStrokeType(coreWidth * 0.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}
} // namespace nami::ui::materials
