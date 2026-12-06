#pragma once

#include "plugin/PluginProcessor.h"
#include "ui/components/Knob.h"
#include "ui/Materials.h"

namespace nami::ui
{
// ---- Bound widgets -------------------------------------------------------------------

/** Knob + APVTS attachment + the modulation destination it represents. */
struct BoundKnob
{
    std::unique_ptr<Knob> knob;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    P param = P::Count;
};

/** Creates a knob bound to `param` (default, unit and bipolarity come from the
    parameter spec). Modulatable parameters accept dropped mod sources and get a
    right-click menu to remove their routings. */
BoundKnob makeKnob(juce::AudioProcessorValueTreeState& state, P param, const juce::String& label, Knob::Size size);

/** Refreshes the modulation rings of `knobs` from the matrix parameters and the
    engine's live values (message thread, called by the editor's timer). */
void updateModRings(NamiProcessor& proc, const std::vector<BoundKnob*>& knobs);

/** Pill toggle ("→ Filter", "Sync", "Ping-pong"): inset and accent-coloured when on. */
struct BoundToggle
{
    std::unique_ptr<juce::TextButton> button;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
};
BoundToggle makeToggle(juce::AudioProcessorValueTreeState& state, P param, const juce::String& text);

/** Round power switch bound to a Bool parameter. */
struct BoundPower
{
    std::unique_ptr<juce::ToggleButton> button;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
};
BoundPower makePower(juce::AudioProcessorValueTreeState& state, P param);

// ---- Choice selector -------------------------------------------------------------------

/** Inset read-out pill showing the current choice of a Choice/Int parameter.
    Click (or Enter / Space) opens the list; optional ‹ › arrows step through it;
    the mouse wheel steps too. `menuBuilder` can replace the flat list (e.g. the
    grouped destination menu of the matrix). */
class ChoiceSelector final : public juce::Component, public juce::SettableTooltipClient
{
public:
    ChoiceSelector(juce::AudioProcessorValueTreeState& state, P param, bool withArrows = false,
                   const juce::String& caption = {});
    ~ChoiceSelector() override;

    using MenuBuilder = std::function<juce::PopupMenu(int currentIndex)>; ///< item ids are index + 1
    void setMenuBuilder(MenuBuilder b) { menuBuilder = std::move(b); }
    /** Overrides the text shown for an index (default: the parameter's choice names). */
    void setTextFunction(std::function<juce::String(int)> f) { textFunction = std::move(f); repaint(); }

    int getIndex() const noexcept { return index; }
    void setIndex(int newIndex);
    void step(int delta);

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed(const juce::KeyPress&) override;
    void focusGained(FocusChangeType) override { repaint(); }
    void focusLost(FocusChangeType) override { repaint(); }
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

private:
    void showMenu();
    juce::Rectangle<float> pillBounds() const;

    juce::RangedAudioParameter& parameter;
    juce::ParameterAttachment attachment;
    juce::StringArray choices;
    juce::String caption;
    int index = 0, count = 1;
    MenuBuilder menuBuilder;
    std::function<juce::String(int)> textFunction;
    std::unique_ptr<juce::TextButton> prev, next;
    float wheelAccumulator = 0.0f;
};

// ---- Modulation sources ---------------------------------------------------------------

/** Small round handle in the source's colour: drag it onto any knob to route the
    source there (creates a matrix slot). */
class ModSourceHandle final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit ModSourceHandle(ModSource s = ModSource::None);
    void setSource(ModSource s);
    ModSource getSource() const noexcept { return source; }
    void paint(juce::Graphics&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseEnter(const juce::MouseEvent&) override { repaint(); }
    void mouseExit(const juce::MouseEvent&) override { repaint(); }
    void mouseUp(const juce::MouseEvent&) override { repaint(); }

private:
    ModSource source;
};

/** Matrix helpers (message thread; they set parameters with host notification). */
namespace routing
{
juce::String sourceName(ModSource s);
juce::String destinationName(int destIndex);
/** Grouped menu of destinations (item id = destination index + 1). */
juce::PopupMenu destinationMenu(int currentIndex);
/** Menu of sources (item id = source index + 1). */
juce::PopupMenu sourceMenu(int currentIndex, bool allowNone);

/** Routes `src` to `destIndex`: reuses the slot already doing it, else the first
    empty slot. Returns the slot, or -1 when the matrix is full. */
int add(juce::AudioProcessorValueTreeState& state, ModSource src, int destIndex, float amount = 0.5f);
/** Clears a slot (source, aux and destination back to None, amount 0). */
void clear(juce::AudioProcessorValueTreeState& state, int slot);
/** Slots (source != None) targeting `destIndex`. */
std::vector<int> slotsFor(juce::AudioProcessorValueTreeState& state, int destIndex);

void setParam(juce::AudioProcessorValueTreeState& state, P p, float plainValue);
float getParam(juce::AudioProcessorValueTreeState& state, P p);
} // namespace routing
} // namespace nami::ui
