#pragma once

#include "ui/Theme.h"

namespace nami::ui
{
/** Procedural surface materials. Textures are rendered once per (size, scale)
    into cached images; all functions are message-thread only. */
namespace materials
{
/** Brushed aluminium: horizontal grain (long horizontal correlation, short
    vertical) plus an anisotropic sheen band that brightens towards the light. */
void drawBrushedMetal(juce::Graphics& g, juce::Rectangle<float> area, juce::Colour base, float grainStrength,
                      float scale, uint32_t seed);

/** Walnut side cheek: flowing grain lines, pores, satin varnish highlight. */
void drawWalnut(juce::Graphics& g, juce::Rectangle<float> area, float scale, uint32_t seed);

/** A recessed anodised module plate (bevel lit from the top-left). */
void drawPlate(juce::Graphics& g, juce::Rectangle<float> area, float scale, uint32_t seed);

/** Phillips screw head, slot rotated by `angle`. */
void drawScrew(juce::Graphics& g, juce::Point<float> centre, float diameter, float angle);

/** Soft drop shadow of a shape lit from the top-left. */
void drawDropShadow(juce::Graphics& g, const juce::Path& shape, float elevation, float opacity = 0.45f);

/** Tracked, uppercase silkscreen text. */
void drawSilkscreen(juce::Graphics& g, const juce::String& text, juce::Rectangle<float> area,
                    juce::Justification just, juce::Colour colour = theme::colour::silkscreen,
                    theme::Face face = theme::Face::Label, float size = theme::kLabelSize);

/** Additive glow (bloom) for emissive elements: concentric soft strokes. */
void strokeWithGlow(juce::Graphics& g, const juce::Path& p, juce::Colour c, float coreWidth, float glowWidth,
                    float glowAlpha);
} // namespace materials
} // namespace nami::ui
