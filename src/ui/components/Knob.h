#pragma once

#include "ui/Theme.h"

namespace nami::ui
{
/** Rotary control drawn like kotoba::Knob (paper body, ink value arc, name in
    Unageo capitals, value in JetBrains Mono below), plus what a synth needs on
    top of it: modulation rings and drag-and-drop of modulation sources.

    Interaction (all standard for plug-in knobs):
      - vertical drag (240 px for the full range), Shift = fine (x8 slower)
      - double-click resets to the default value
      - mouse wheel steps (Shift = fine)
      - keyboard: Up/Down/Left/Right step, Page Up/Down coarse, Home = default
    The tooltip shows name, value and the routed modulations. Modulation rings
    show, per routed source, the depth (thin ink arc outside the knob, from the
    knob value) and the live modulated value (square marker). Rings are told
    apart by their line pattern (solid, dashed, dotted), never by colour.
    Modulation sources dragged from a ModSourceHandle can be dropped on the knob
    (see onModSourceDropped); right-click opens onContextMenu. */
class Knob : public juce::Slider, public juce::DragAndDropTarget
{
public:
    enum class Size
    {
        Small,
        Medium,
        Large
    };

    /** Stacked: knob, name, value (default). Inline: name and value right of the knob (header). */
    enum class Layout
    {
        Stacked,
        Inline
    };

    struct ModRing
    {
        ModSource source = ModSource::None;
        float amount = 0.0f;   ///< normalised depth, -1..1
        float live = -1.0f;    ///< live normalised value, or -1 when unknown
    };

    Knob(const juce::String& label, Size size, bool bipolar = false);

    void setDefaultProportion(float p) noexcept { defaultProportion = p; }
    void setUnit(const juce::String& u) { unit = u; }
    /** Text of the value line (default: the parameter's own text). */
    void setValueFormatter(std::function<juce::String(double)> f) { formatter = std::move(f); repaint(); }
    juce::String getValueText() const;
    void setLayout(Layout l) { layout = l; repaint(); }
    void setModRings(std::vector<ModRing> rings);
    const std::vector<ModRing>& getModRings() const noexcept { return modRings; }

    const juce::String& getLabel() const noexcept { return label; }
    Size getSize() const noexcept { return size; }
    bool isBipolar() const noexcept { return bipolar; }
    /** Design diameter (kotoba::size::knobSm / knobMd / knobLg); shrinks to fit the bounds. */
    float knobDiameter() const noexcept;
    /** Height of knob + name + value at the design diameter. */
    int getIdealHeight() const;

    /** Bounds of the knob body inside the component (label excluded). */
    juce::Rectangle<float> getKnobBounds() const;

    juce::String getTooltip() override;
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed(const juce::KeyPress&) override;
    void focusGained(FocusChangeType) override { repaint(); }
    void focusLost(FocusChangeType) override { repaint(); }

    // Drag-and-drop of modulation sources ("modsrc:<index>" descriptions).
    std::function<void(ModSource)> onModSourceDropped;
    std::function<void()> onContextMenu;
    bool isInterestedInDragSource(const SourceDetails&) override;
    void itemDragEnter(const SourceDetails&) override;
    void itemDragExit(const SourceDetails&) override;
    void itemDropped(const SourceDetails&) override;
    bool isDropHighlighted() const noexcept { return dropHighlight; }

    /** Parses a drag description; ModSource::None when it is not a mod source. */
    static ModSource sourceFromDescription(const juce::var& description);
    static juce::String descriptionFor(ModSource s) { return "modsrc:" + juce::String(static_cast<int>(s)); }

    static constexpr float kDragPixels = 240.0f;
    static constexpr float kFineFactor = 8.0f;

private:
    void nudge(float deltaProportion);

    const kotoba::TextStyle& labelStyle() const noexcept;
    void paintRings(juce::Graphics&, juce::Rectangle<float> body, float pos, float startAngle, float endAngle) const;

    juce::String label, unit;
    std::function<juce::String(double)> formatter;
    Size size;
    Layout layout = Layout::Stacked;
    bool bipolar;
    float defaultProportion = 0.0f;
    float lastDragY = 0.0f;
    float dragProportion = 0.0f; ///< accumulated during a drag so stepped parameters move smoothly
    std::vector<ModRing> modRings;
    bool dropHighlight = false;
};
} // namespace nami::ui
