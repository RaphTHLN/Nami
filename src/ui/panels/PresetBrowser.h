#pragma once

#include "state/PresetLibrary.h"
#include "ui/panels/SynthPanels.h"

namespace nami::ui
{
/** Loads / steps / saves presets through the library; shared by the header bar
    and the browser so both always agree on the current entry. */
class PresetController
{
public:
    explicit PresetController(NamiProcessor& p) : processor(p) {}

    PresetLibrary& library() noexcept { return lib; }
    void load(int entryIndex);
    /** Steps through the current browser query (wraps around). */
    void step(int delta);
    int currentIndex() const;
    void toggleFavourite();
    /** Asks for name / category / author, then writes a user preset. */
    void saveAs(juce::Component* parent);

    PresetLibrary::Query query;
    std::function<void()> onChange;

private:
    void onDialogClosed(int result);

    NamiProcessor& processor;
    PresetLibrary lib;
    std::unique_ptr<juce::AlertWindow> dialog;
    JUCE_DECLARE_WEAK_REFERENCEABLE(PresetController)
};

/** Header preset bar: favourite star, name (click: browser), ‹ ›, Save. */
class PresetBar final : public juce::Component
{
public:
    PresetBar(NamiProcessor&, PresetController&);
    std::function<void()> onOpenBrowser;
    void refresh();
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseUp(const juce::MouseEvent&) override;

private:
    juce::Rectangle<float> nameArea() const;
    NamiProcessor& processor;
    PresetController& presets;
    juce::TextButton fav { juce::CharPointer_UTF8("\xe2\x98\x86") }, prev { juce::CharPointer_UTF8("\xe2\x80\xb9") },
        next { juce::CharPointer_UTF8("\xe2\x80\xba") }, save { "Save" };
    juce::String name, category;
};

/** Full browser overlay: search, category list, tag filter, favourites, list. */
class PresetBrowser final : public juce::Component, private juce::ListBoxModel
{
public:
    PresetBrowser(NamiProcessor&, PresetController&);
    void show();
    void hide();
    void update();

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    bool keyPressed(const juce::KeyPress&) override;

private:
    int getNumRows() override { return static_cast<int>(results.size()); }
    void paintListBoxItem(int row, juce::Graphics&, int width, int height, bool selected) override;
    void listBoxItemClicked(int row, const juce::MouseEvent&) override;
    void listBoxItemDoubleClicked(int row, const juce::MouseEvent&) override;
    void returnKeyPressed(int row) override;
    juce::Rectangle<float> cardBounds() const;

    NamiProcessor& processor;
    PresetController& presets;
    juce::TextEditor search;
    TabStrip categories;
    juce::TextButton tagButton { juce::CharPointer_UTF8("Tag: any \xe2\x96\xbe") }, saveButton { "Save current" },
        close { juce::CharPointer_UTF8("\xc3\x97") };
    juce::ListBox list { "Presets", this };
    std::vector<int> results;
};
} // namespace nami::ui
