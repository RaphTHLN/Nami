#pragma once

#include "state/ModulationIds.h"

#include <juce_gui_basics/juce_gui_basics.h>

/** Design tokens: every colour, size and font used by the UI lives here.
    Coordinates are in logical pixels of the 1280 x 800 design canvas; the
    editor scales everything with one transform (75 % .. 200 %). */
namespace nami::ui::theme
{
// ---- Light ----------------------------------------------------------------------
/** Single light source, top-left. Shadows fall towards +x / +y. */
inline const juce::Point<float> kLightDir { -0.62f, -0.78f };
inline constexpr float kShadowDx = 2.0f, kShadowDy = 3.0f;
/** Angle (radians, JUCE convention: 0 = up, clockwise) the light comes from. */
inline constexpr float kLightAngle = -0.67f;

// ---- Materials ------------------------------------------------------------------
namespace colour
{
inline const juce::Colour aluminium { 0xffb7babd };     ///< raw brushed frame
inline const juce::Colour aluminiumDark { 0xff8d9094 };
inline const juce::Colour graphite { 0xff2a2c2f };      ///< anodised module plates
inline const juce::Colour graphiteLight { 0xff3d4043 };
inline const juce::Colour walnut { 0xff2e1a10 };
inline const juce::Colour walnutLight { 0xff6e4126 };
inline const juce::Colour silkscreen { 0xffe9dfc4 };    ///< cream print (on graphite: 11.6:1)
inline const juce::Colour silkscreenDim { 0xffb3aa93 }; ///< secondary print (on graphite: 6.4:1)
inline const juce::Colour engraveDark { 0xff1b1c1e };   ///< dark print / engraving on aluminium (9.5:1)
inline const juce::Colour shadow { 0xff000000 };

// Knobs
inline const juce::Colour knobMetal { 0xffc9ccd0 };
inline const juce::Colour knobSkirt { 0xff8a8d91 };
inline const juce::Colour knobIndicator { 0xff121314 };

// Displays
inline const juce::Colour crtGlass { 0xff020b05 };
inline const juce::Colour crtPhosphor { 0xff6bff8f };
inline const juce::Colour crtPhosphorDim { 0xff1f7a3a };
inline const juce::Colour lcdBack { 0xff1d1206 };
inline const juce::Colour lcdAmber { 0xffffb03a };
inline const juce::Colour lcdGhost { 0xff3a2a12 };

// LEDs
inline const juce::Colour ledRed { 0xffff3b2e };
inline const juce::Colour ledAmber { 0xffffa726 };
inline const juce::Colour ledGreen { 0xff5dff6a };
} // namespace colour

/** Ring colour of a modulation source (matrix rows, drag handles, knob rings). */
inline juce::Colour modSourceColour(ModSource s)
{
    switch (s)
    {
    case ModSource::Env1: case ModSource::Env2: case ModSource::Env3: case ModSource::Env4:
        return juce::Colour(0xffffb03a); // amber
    case ModSource::Lfo1: case ModSource::Lfo2: case ModSource::Lfo3: case ModSource::Lfo4:
        return juce::Colour(0xff5ec8ff); // cyan
    case ModSource::Macro1: case ModSource::Macro2: case ModSource::Macro3: case ModSource::Macro4:
        return juce::Colour(0xffd58bff); // violet
    case ModSource::Velocity: case ModSource::Note: case ModSource::Aftertouch: case ModSource::Slide:
        return juce::Colour(0xff7dffb0); // mint
    case ModSource::ModWheel: case ModSource::PitchBend:
        return juce::Colour(0xffff7a6b); // coral
    case ModSource::Random:
        return juce::Colour(0xfff4f07a); // pale yellow
    default:
        return juce::Colours::white;
    }
}

// ---- Geometry -------------------------------------------------------------------
inline constexpr int kDesignWidth = 1280;
inline constexpr int kDesignHeight = 800;
inline constexpr float kMinScale = 0.75f, kMaxScale = 2.0f;

inline constexpr float kWalnutWidth = 34.0f;
inline constexpr float kPlateRadius = 6.0f;
inline constexpr float kPlateInset = 8.0f;     ///< frame aluminium visible around a module plate
inline constexpr float kModuleTitleHeight = 26.0f;

inline constexpr float kKnobLarge = 64.0f;
inline constexpr float kKnobMedium = 46.0f;
inline constexpr float kKnobSmall = 34.0f;
inline constexpr float kKnobLabelHeight = 14.0f;
inline constexpr float kKnobSweep = 0.80f * juce::MathConstants<float>::pi; ///< +-144 deg

inline constexpr int kAnimationHz = 60;

// ---- Type -----------------------------------------------------------------------
enum class Face
{
    Label,      ///< silkscreen labels (semi-condensed semibold, tracked caps)
    Title,      ///< module titles (condensed bold)
    Mono        ///< LCD / numeric read-outs
};

/** Fonts are embedded (Noto, SIL OFL) so the panel looks identical on every OS. */
juce::Font font(Face face, float height);

inline constexpr float kLabelSize = 9.5f;
inline constexpr float kTitleSize = 13.0f;
inline constexpr float kLabelTracking = 0.08f;
} // namespace nami::ui::theme
