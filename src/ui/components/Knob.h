#pragma once

#include "ui/Theme.h"

namespace nami::ui
{
/** A machined rotary control.

    Interaction (all standard for plug-in knobs):
      - vertical drag (240 px for the full range), Shift = fine (x8 slower)
      - double-click resets to the default value
      - mouse wheel steps (Shift = fine)
      - keyboard: Up/Down/Left/Right step, Page Up/Down coarse, Home = default
    The tooltip shows name, value and unit. Modulation rings show, per routed
    source, the depth (arc from the knob value) and the live modulated value.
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

    struct ModRing
    {
        juce::Colour colour;
        float amount = 0.0f;   ///< normalised depth, -1..1
        float live = -1.0f;    ///< live normalised value, or -1 when unknown
    };

    Knob(const juce::String& label, Size size, bool bipolar = false);

    void setDefaultProportion(float p) noexcept { defaultProportion = p; }
    void setUnit(const juce::String& u) { unit = u; }
    void setModRings(std::vector<ModRing> rings);
    const std::vector<ModRing>& getModRings() const noexcept { return modRings; }

    const juce::String& getLabel() const noexcept { return label; }
    Size getSize() const noexcept { return size; }
    bool isBipolar() const noexcept { return bipolar; }
    float knobDiameter() const noexcept;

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

    juce::String label, unit;
    Size size;
    bool bipolar;
    float defaultProportion = 0.0f;
    float lastDragY = 0.0f;
    float dragProportion = 0.0f; ///< accumulated during a drag so stepped parameters move smoothly
    std::vector<ModRing> modRings;
    bool dropHighlight = false;
};
} // namespace nami::ui
