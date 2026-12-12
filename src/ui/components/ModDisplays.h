#pragma once

#include "dsp/Lfo.h"
#include "plugin/PluginProcessor.h"
#include "ui/Theme.h"

namespace nami::ui
{
/** Inner drawing area (plot) of a display: inset from the frame so handles on the
    edges stay inside. */
inline juce::Rectangle<float> displayInner(juce::Rectangle<float> area) { return area.reduced(12.0f, 10.0f); }

/** Shared look of every display: kotoba display background and frame, plus an even
    grid of `columns` x `rows` cells aligned on displayInner(). */
void drawDisplay(juce::Graphics& g, const juce::Component& c, juce::Rectangle<float> area, int columns, int rows);

// ------------------------------------------------------------------------------------
/** Filter magnitude response (analytic model of the selected type), with the
    live (modulated) cutoff. Drag horizontally = cutoff, vertically = resonance. */
class FilterResponse final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit FilterResponse(NamiProcessor& processor);
    void refresh();
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;

    /** |H(f)| of a filter type (0..9, see FilterType choices) at `freq` for a
        given cutoff / resonance / mix. Exposed for tests. */
    static float magnitude(int type, float freq, float cutoff, float resonance, float mix);

private:
    float xForFreq(float f, juce::Rectangle<float> r) const;
    float freqForX(float x, juce::Rectangle<float> r) const;

    NamiProcessor& processor;
    juce::RangedAudioParameter *cutoffParam, *resonanceParam;
    int type = 1;
    float cutoff = 2000.0f, liveCutoff = -1.0f, resonance = 0.1f, mix = 1.0f;
    bool enabled = true;
    juce::Point<float> dragStart;
    float startCutoff01 = 0.0f, startRes = 0.0f;
};

// ------------------------------------------------------------------------------------
/** Envelope shape (log-ish time axis so short and long segments stay readable),
    with draggable nodes: attack peak (time), decay end (time + sustain level),
    release end (time). A meter on the right shows the live level. */
class EnvelopeDisplay final : public juce::Component, public juce::SettableTooltipClient
{
public:
    EnvelopeDisplay(NamiProcessor& processor, int envIndex);
    void setEnvelope(int envIndex);
    void refresh();
    void paint(juce::Graphics&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;

    /** Time <-> position mapping of one segment (0..1 of its slot). */
    static float timeToPos(float ms);
    static float posToTime(float pos);

private:
    struct Geometry
    {
        juce::Rectangle<float> area;
        juce::Point<float> start, peak, decayEnd, sustainEnd, releaseEnd;
    };
    Geometry geometry() const;
    void drawCurve(juce::Graphics& g, const Geometry& geo) const;
    int hitNode(juce::Point<float> p) const;
    float value(EnvField f) const;
    juce::RangedAudioParameter* param(EnvField f) const;

    NamiProcessor& processor;
    int env;
    std::array<float, kEnvFields> values {};
    float liveLevel = 0.0f;
    int hoverNode = -1, dragNode = -1;
};

// ------------------------------------------------------------------------------------
/** Drawable LFO shape editor.
      drag a point            move it (end points move vertically only)
      double-click empty      add a point
      double-click a point    remove it
      drag a segment (Alt)    bend its curve
      right-click             preset shapes, grid snapping
    The playhead follows the newest voice (or the free-running phase). */
class LfoEditor final : public juce::Component, public juce::SettableTooltipClient
{
public:
    LfoEditor(NamiProcessor& processor, int lfoIndex);
    void setLfo(int lfoIndex);
    void refresh();
    void paint(juce::Graphics&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;

    void showShapeMenu();
    const dsp::LfoShape& getShape() const noexcept { return shape; }

    /** Value (0..1) of a shape at phase 0..1 (same maths as the rendered table). */
    static float evaluate(const dsp::LfoShape& shape, float phase);

private:
    juce::Rectangle<float> plotArea() const { return displayInner(getLocalBounds().toFloat()); }
    juce::Point<float> toScreen(const dsp::LfoShape::Point& p) const;
    int hitPoint(juce::Point<float> pos) const;
    int segmentAt(float x) const;
    void commit();
    float snapX(float x) const;
    float snapY(float y) const;

    NamiProcessor& processor;
    int lfo;
    dsp::LfoShape shape;
    float playhead = -1.0f;
    int hoverPoint = -1, dragPoint = -1, curveSegment = -1;
    float curveStartValue = 0.0f, dragStartY = 0.0f;
    bool snap = true;
    int refreshCounter = 0;
    static constexpr int kGridX = 8, kGridY = 4;
};
} // namespace nami::ui
