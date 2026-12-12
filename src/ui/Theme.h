#pragma once

#include "state/ModulationIds.h"

#include <juce_gui_basics/juce_gui_basics.h>
#include <kotoba_ui/kotoba_ui.h>

/** Layout constants and drawing helpers of the Nami UI.

    Colours, type and component styles come from the Kotoba Audio design system
    (module kotoba_ui): cream paper, black ink, grey hairlines, square corners.
    Every colour is a semantic role read from kotoba::paletteFor(component), every
    font a style of the kotoba::type scale; nothing is hard-coded here.
    Coordinates are logical pixels of the design canvas; the editor scales
    everything with one transform (75 % .. 200 %). */
namespace nami::ui::theme
{
// ---- Geometry ------------------------------------------------------------------------
inline constexpr int kDesignWidth = 1280;
inline constexpr int kDesignHeight = 920;
inline constexpr float kMinScale = 0.75f, kMaxScale = 2.0f;

inline constexpr float kKnobSweep = 0.75f * juce::MathConstants<float>::pi; ///< +-135 deg, as kotoba::Knob

inline constexpr int kAnimationHz = 60;

// ---- Type ----------------------------------------------------------------------------
/** True when `text` is a value rather than a word: no letters ("1", "-1", "1/4", "100 %"),
    or a number followed by its unit ("1/8 T", "+12 st").
    Values are set in JetBrains Mono, words in Unageo. */
bool isValueText(const juce::String& text);

/** Draws one line in a style of the kotoba type scale (case applied), fitted to `area`. */
void drawText(juce::Graphics& g, const juce::Component& c, const juce::String& text, juce::Rectangle<float> area,
              juce::Justification just, juce::Colour colour, const kotoba::TextStyle& style);

/** Width of `text` in a style (case applied). */
float textWidth(const juce::Component& c, const juce::String& text, const kotoba::TextStyle& style);

/** Section caption inside a panel ("TUNE", "UNISON"): caption style, muted. */
void drawCaption(juce::Graphics& g, const juce::Component& c, juce::Rectangle<float> area, const juce::String& text);

/** Short label of a modulation source on handles and drag images ("E1", "L2", "M3"). */
juce::String shortSourceName(ModSource s);

// ---- Icons ---------------------------------------------------------------------------
/** Line icons drawn as paths (the fonts have no star or triangle glyphs). */
enum class Icon
{
    ChevronLeft,
    ChevronRight,
    ChevronDown,
    Close,
    Star,
    StarFilled,
    Info,
    Move
};
void drawIcon(juce::Graphics& g, Icon icon, juce::Rectangle<float> area, juce::Colour colour);
} // namespace nami::ui::theme
