#pragma once

#include "ui/Theme.h"

namespace nami::ui
{
/** Neumorphic drawing primitives. Every element is moulded from the same
    surface: `raised` pushes a shape out (light shadow top-left, dark shadow
    bottom-right), `inset` presses it in (the same shadows inside the shape). */
namespace materials
{
/** Editor background: flat surface with very soft large discs (depth cue). */
void drawBackdrop(juce::Graphics& g, juce::Rectangle<float> area);

/** Raised shape with dual soft shadows. `convex` adds a dome gradient (buttons,
    knobs); flat cards keep a subtle top-left sheen only. */
void raised(juce::Graphics& g, const juce::Path& shape, float elevation, bool convex = false,
            juce::Colour fill = theme::colour::surface);

/** Inset (pressed) shape: floor colour plus inner dual shadows. */
void inset(juce::Graphics& g, const juce::Path& shape, float depth, juce::Colour floor = theme::colour::surfaceDeep);

/** Text in one of the theme faces; `caps` gives tracked uppercase captions. */
void drawText(juce::Graphics& g, const juce::String& text, juce::Rectangle<float> area, juce::Justification just,
              juce::Colour colour = theme::colour::text, theme::Face face = theme::Face::Label,
              float size = theme::kLabelSize, bool caps = true);

/** Additive glow for emissive traces: soft wide strokes under a crisp core. */
void strokeWithGlow(juce::Graphics& g, const juce::Path& p, juce::Colour c, float coreWidth, float glowWidth,
                    float glowAlpha);

/** Indigo -> cyan gradient across `area` (values, traces). */
juce::ColourGradient accentGradient(juce::Rectangle<float> area);

/** Draws `painter`'s output through a bitmap cache keyed by `key`, the area's
    size and the physical pixel scale. Blurred shadows are expensive and most
    widgets repaint at up to 60 Hz while their relief never changes: anything
    static (wells, domes, insets) goes through here. `painter` draws in local
    coordinates (0, 0, area width, area height). Message thread only. */
void drawCached(juce::Graphics& g, juce::Rectangle<float> area, const juce::String& key,
                const std::function<void(juce::Graphics&, juce::Rectangle<float>)>& painter);

/** Cached inset rounded rectangle (corner = min(radius, h / 2)). */
void insetRounded(juce::Graphics& g, juce::Rectangle<float> r, float radius, float depth,
                  juce::Colour floor = theme::colour::surfaceDeep);

/** Standard power glyph (IEC 5009). */
void drawPowerIcon(juce::Graphics& g, juce::Point<float> centre, float size, juce::Colour colour, float stroke = 1.6f);
} // namespace materials
} // namespace nami::ui
