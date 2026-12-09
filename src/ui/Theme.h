#pragma once

#include "state/ModulationIds.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <map>

/** Design tokens: every colour, size and font used by the UI lives here.

    Style: neumorphic / futuristic. One soft lavender-grey surface; elements are
    either raised (light shadow top-left, dark shadow bottom-right) or inset
    (the same shadows inside the shape). Colour is reserved for state and data:
    indigo -> cyan accent gradient for values, glowing traces, coloured
    modulation rings. Coordinates are logical pixels of the design canvas; the
    editor scales everything with one transform (75 % .. 200 %). */
namespace nami::ui::theme
{
// ---- Light: one source, top-left ---------------------------------------------------
inline constexpr float kLightAngle = -0.785f; ///< radians, JUCE convention (0 = up, clockwise)

// ---- Colours ------------------------------------------------------------------------
namespace colour
{
inline const juce::Colour surface { 0xffe4e6ee };      ///< the one material everything is moulded from
inline const juce::Colour surfaceDeep { 0xffdadde8 };  ///< floor of inset wells
inline const juce::Colour shadowDark { 0xffa3abc8 };   ///< bottom-right shadow (bluish, never grey-black)
inline const juce::Colour shadowLight { 0xffffffff };  ///< top-left highlight

inline const juce::Colour text { 0xff555a7c };         ///< labels: 5.6:1 on surface
inline const juce::Colour textStrong { 0xff393d5e };   ///< titles, values: 9.1:1
inline const juce::Colour textDim { 0xff7f84a3 };      ///< captions only: 3.4:1 (large / non-essential text)

inline const juce::Colour accent { 0xff6c63ff };       ///< indigo
inline const juce::Colour accent2 { 0xff2ec5f2 };      ///< cyan (gradient end, glows)
inline const juce::Colour on { 0xff22c55e };           ///< power / active green
inline const juce::Colour warn { 0xffff9f1c };
inline const juce::Colour danger { 0xfff0443a };

inline const juce::Colour trace { 0xff6c63ff };        ///< display traces
inline const juce::Colour traceGhost { 0xffa9a6e8 };
} // namespace colour

/** Ring colour of a modulation source (matrix rows, drag handles, knob rings). */
inline juce::Colour modSourceColour(ModSource s)
{
    switch (s)
    {
    case ModSource::Env1: case ModSource::Env2: case ModSource::Env3: case ModSource::Env4:
        return juce::Colour(0xffff9f1c); // orange
    case ModSource::Lfo1: case ModSource::Lfo2: case ModSource::Lfo3: case ModSource::Lfo4:
        return juce::Colour(0xff2ec5f2); // cyan
    case ModSource::Macro1: case ModSource::Macro2: case ModSource::Macro3: case ModSource::Macro4:
        return juce::Colour(0xffc04cfd); // magenta
    case ModSource::Velocity: case ModSource::Note: case ModSource::Aftertouch: case ModSource::Slide:
        return juce::Colour(0xff22c55e); // green
    case ModSource::ModWheel: case ModSource::PitchBend:
        return juce::Colour(0xfff0443a); // red
    case ModSource::Random:
        return juce::Colour(0xffe6b800); // gold
    default:
        return colour::accent;
    }
}

// ---- Depth (neumorphic elevation) ----------------------------------------------------
inline constexpr float kElevationCard = 9.0f;   ///< module cards
inline constexpr float kElevationControl = 5.0f; ///< knobs, buttons
inline constexpr float kElevationSmall = 3.0f;

// ---- Geometry ------------------------------------------------------------------------
inline constexpr int kDesignWidth = 1280;
inline constexpr int kDesignHeight = 920;
inline constexpr float kMinScale = 0.75f, kMaxScale = 2.0f;

inline constexpr float kCardRadius = 22.0f;
inline constexpr float kWellRadius = 14.0f;
inline constexpr float kModuleTitleHeight = 34.0f;

inline constexpr float kKnobLarge = 62.0f;
inline constexpr float kKnobMedium = 46.0f;
inline constexpr float kKnobSmall = 34.0f;
inline constexpr float kKnobLabelHeight = 15.0f;
inline constexpr float kKnobSweep = 0.75f * juce::MathConstants<float>::pi; ///< +-135 deg

inline constexpr int kAnimationHz = 60;

// ---- Type ----------------------------------------------------------------------------
enum class Face
{
    Label, ///< Montserrat SemiBold
    Title, ///< Montserrat Bold
    Mono   ///< Noto Sans Mono: numeric read-outs
};

/** Fonts are embedded (SIL OFL) so the UI looks identical on every OS. */
juce::Font font(Face face, float height);

/** The embedded typefaces and the image cache of materials::drawCached().
    Never kept in static storage: hosts such as FL Studio unload the plug-in after
    JUCE has shut down its font and graphics back-ends (DirectWrite / Direct2D), and
    a static juce::Typeface or juce::Image released at that point crashes the host.
    Reached through a juce::SharedResourcePointer; the editor holds one, so
    everything is built once per editor session and released with the last editor. */
struct SharedUiResources
{
    SharedUiResources();
    juce::Typeface::Ptr label, title, mono;
    std::map<juce::String, juce::Image> imageCache;
};

inline constexpr float kLabelSize = 10.0f;
inline constexpr float kTitleSize = 15.0f;
inline constexpr float kLabelTracking = 0.06f;
} // namespace nami::ui::theme
