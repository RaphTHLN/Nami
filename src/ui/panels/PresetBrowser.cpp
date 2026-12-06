#include "ui/panels/PresetBrowser.h"

namespace nami::ui
{
using namespace theme;

namespace
{
juce::StringArray categoryTabs()
{
    juce::StringArray names { juce::String("All"), juce::String(juce::CharPointer_UTF8("\xe2\x98\x85")) };
    names.addArray(presetCategories());
    return names;
}
} // namespace

// ====================================================================================
void PresetController::load(int index)
{
    if (const auto data = lib.load(index))
    {
        processor.applyPreset(*data);
        if (onChange)
            onChange();
    }
}

int PresetController::currentIndex() const
{
    const auto name = processor.getCurrentPresetName();
    const auto& entries = lib.getEntries();
    for (size_t i = 0; i < entries.size(); ++i)
        if (entries[i].name == name)
            return static_cast<int>(i);
    return -1;
}

void PresetController::step(int delta)
{
    auto results = lib.search(query);
    if (results.empty())
        results = lib.search({});
    if (results.empty())
        return;
    const int cur = currentIndex();
    const auto it = std::find(results.begin(), results.end(), cur);
    int pos = it == results.end() ? (delta > 0 ? -1 : 0) : static_cast<int>(it - results.begin());
    pos = ((pos + delta) % static_cast<int>(results.size()) + static_cast<int>(results.size())) % static_cast<int>(results.size());
    load(results[static_cast<size_t>(pos)]);
}

void PresetController::toggleFavourite()
{
    if (const int i = currentIndex(); i >= 0)
    {
        lib.setFavourite(i, !lib.getEntries()[static_cast<size_t>(i)].favourite);
        if (onChange)
            onChange();
    }
}

void PresetController::saveAs(juce::Component* parent)
{
    dialog = std::make_unique<juce::AlertWindow>("Save preset", "Saved in " + lib.getUserPresetFolder().getFullPathName(),
                                                 juce::MessageBoxIconType::NoIcon, parent);
    const auto current = processor.capturePreset();
    dialog->addTextEditor("name", current.name.isNotEmpty() ? current.name : "My preset", "Name");
    dialog->addComboBox("category", presetCategories(), "Category");
    if (auto* combo = dialog->getComboBoxComponent("category"))
        combo->setSelectedItemIndex(std::max(0, presetCategories().indexOf(current.category)), juce::dontSendNotification);
    dialog->addTextEditor("author", current.author, "Author");
    dialog->addTextEditor("tags", current.tags.joinIntoString(", "), "Tags (comma separated)");
    dialog->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
    dialog->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    dialog->enterModalState(true, juce::ModalCallbackFunction::create([this](int result) {
                                if (result == 1 && dialog != nullptr)
                                {
                                    auto preset = processor.capturePreset();
                                    preset.name = dialog->getTextEditorContents("name").trim();
                                    if (preset.name.isEmpty())
                                        preset.name = "Untitled";
                                    preset.category = dialog->getComboBoxComponent("category")->getText();
                                    preset.author = dialog->getTextEditorContents("author").trim();
                                    preset.tags = juce::StringArray::fromTokens(dialog->getTextEditorContents("tags"), ",", "");
                                    preset.tags.trim();
                                    preset.tags.removeEmptyStrings();
                                    lib.save(preset);
                                    lib.rescan();
                                    processor.applyPreset(preset); // also sets the current name
                                    if (onChange)
                                        onChange();
                                }
                                dialog.reset();
                            }),
                            false);
}

// ====================================================================================
PresetBar::PresetBar(NamiProcessor& p, PresetController& c) : processor(p), presets(c)
{
    fav.setTooltip("Favourite");
    prev.setTooltip("Previous preset");
    next.setTooltip("Next preset");
    save.setTooltip("Save the current sound as a user preset");
    fav.onClick = [this] { presets.toggleFavourite(); };
    prev.onClick = [this] { presets.step(-1); };
    next.onClick = [this] { presets.step(1); };
    save.onClick = [this] { presets.saveAs(getTopLevelComponent()); };
    for (auto* b : { &fav, &prev, &next, &save })
        addAndMakeVisible(*b);
    setTitle("Preset");
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
    refresh();
}

void PresetBar::refresh()
{
    auto n = processor.getCurrentPresetName();
    juce::String cat;
    bool isFav = false;
    if (const int i = presets.currentIndex(); i >= 0)
    {
        const auto& e = presets.library().getEntries()[static_cast<size_t>(i)];
        cat = e.category;
        isFav = e.favourite;
    }
    if (n.isEmpty())
        n = "Init";
    fav.setButtonText(isFav ? juce::CharPointer_UTF8("\xe2\x98\x85") : juce::CharPointer_UTF8("\xe2\x98\x86"));
    fav.setToggleState(isFav, juce::dontSendNotification);
    if (n != name || cat != category)
    {
        name = n;
        category = cat;
        setDescription("Current preset: " + name);
        repaint();
    }
}

juce::Rectangle<float> PresetBar::nameArea() const
{
    auto b = getLocalBounds().toFloat();
    b.removeFromLeft(static_cast<float>(fav.getRight()));
    b.removeFromRight(static_cast<float>(getWidth() - prev.getX()));
    return b;
}

void PresetBar::resized()
{
    auto b = getLocalBounds();
    save.setBounds(b.removeFromRight(70));
    next.setBounds(b.removeFromRight(40));
    prev.setBounds(b.removeFromRight(40));
    b.removeFromRight(4);
    fav.setBounds(b.removeFromLeft(44).reduced(2, 2).translated(4, 0));
}

void PresetBar::paint(juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().withTrimmedRight(static_cast<float>(getWidth() - prev.getX() + 2)).reduced(2.0f, 3.0f);
    materials::insetRounded(g, r, r.getHeight() * 0.5f, 3.0f);

    auto text = nameArea().reduced(8.0f, 0.0f);
    // Browse chevron.
    const auto chev = text.removeFromRight(10.0f).withSizeKeepingCentre(8.0f, 4.5f);
    juce::Path v;
    v.startNewSubPath(chev.getX(), chev.getY());
    v.lineTo(chev.getCentreX(), chev.getBottom());
    v.lineTo(chev.getRight(), chev.getY());
    g.setColour(colour::textDim);
    g.strokePath(v, juce::PathStrokeType(1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    if (category.isNotEmpty())
    {
        auto cat = text.removeFromRight(90.0f);
        materials::drawText(g, category, cat, juce::Justification::centredRight, colour::textDim);
    }
    materials::drawText(g, name, text, juce::Justification::centredLeft, colour::textStrong, Face::Title, 14.0f, false);
}

void PresetBar::mouseUp(const juce::MouseEvent& e)
{
    if (nameArea().contains(e.position) && onOpenBrowser)
        onOpenBrowser();
}

// ====================================================================================
PresetBrowser::PresetBrowser(NamiProcessor& p, PresetController& c)
    : processor(p), presets(c), categories(categoryTabs(), "Category")
{
    setVisible(false);
    setWantsKeyboardFocus(true);
    setTitle("Preset browser");

    search.setTextToShowWhenEmpty("Search name, author, tag...", colour::textDim);
    search.setFont(font(Face::Label, 14.0f));
    search.setIndents(16, 9);
    search.onTextChange = [this] {
        presets.query.text = search.getText();
        update();
    };
    search.onEscapeKey = [this] { hide(); };
    search.setTitle("Search presets");

    categories.onChange = [this](int i) {
        presets.query.favouritesOnly = i == 1;
        presets.query.category = i >= 2 ? presetCategories()[i - 2] : juce::String();
        update();
    };

    tagButton.onClick = [this] {
        juce::PopupMenu menu;
        menu.addItem(1, "Any tag", true, presets.query.tag.isEmpty());
        const auto tags = presets.library().getAllTags();
        for (int i = 0; i < tags.size(); ++i)
            menu.addItem(i + 2, tags[i], true, tags[i] == presets.query.tag);
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&tagButton),
                           [safe = juce::Component::SafePointer<PresetBrowser>(this), tags](int r) {
                               if (safe == nullptr || r <= 0)
                                   return;
                               safe->presets.query.tag = r == 1 ? juce::String() : tags[r - 2];
                               safe->tagButton.setButtonText(juce::String("Tag: ") + (r == 1 ? juce::String("any") : tags[r - 2])
                                                             + juce::String(juce::CharPointer_UTF8(" \xe2\x96\xbe")));
                               safe->update();
                           });
    };
    saveButton.onClick = [this] { presets.saveAs(getTopLevelComponent()); };
    close.setTooltip("Close (Esc)");
    close.onClick = [this] { hide(); };

    list.setRowHeight(36);
    list.setColour(juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    list.setOutlineThickness(0);

    for (juce::Component* comp : std::initializer_list<juce::Component*> { &search, &categories, &tagButton, &saveButton,
                                                                            &close, &list })
        addAndMakeVisible(comp);
}

void PresetBrowser::show()
{
    if (auto* parent = getParentComponent())
        setBounds(parent->getLocalBounds());
    presets.library().rescan();
    update();
    setVisible(true);
    toFront(true);
    search.grabKeyboardFocus();
}

void PresetBrowser::hide()
{
    setVisible(false);
}

void PresetBrowser::update()
{
    results = presets.library().search(presets.query);
    list.updateContent();
    const int cur = presets.currentIndex();
    const auto it = std::find(results.begin(), results.end(), cur);
    if (it != results.end())
    {
        list.selectRow(static_cast<int>(it - results.begin()), true, true);
    }
    else
        list.deselectAllRows();
    list.repaint();
    repaint();
}

juce::Rectangle<float> PresetBrowser::cardBounds() const
{
    const auto b = getLocalBounds().toFloat();
    return juce::Rectangle<float>(std::min(880.0f, b.getWidth() - 40.0f), std::min(620.0f, b.getHeight() - 40.0f))
        .withCentre(b.getCentre());
}

void PresetBrowser::resized()
{
    auto card = cardBounds().reduced(24.0f, 18.0f);
    auto header = card.removeFromTop(46.0f);
    close.setBounds(header.removeFromRight(46.0f).toNearestInt());
    header.removeFromRight(8.0f);
    saveButton.setBounds(header.removeFromRight(130.0f).toNearestInt());
    header.removeFromLeft(110.0f); // title
    search.setBounds(header.withSizeKeepingCentre(header.getWidth(), 40.0f).reduced(8.0f, 0.0f).toNearestInt());

    card.removeFromTop(10.0f);
    auto filters = card.removeFromTop(40.0f);
    tagButton.setBounds(filters.removeFromRight(150.0f).toNearestInt());
    categories.setBounds(filters.toNearestInt());
    card.removeFromTop(12.0f);
    card.removeFromBottom(22.0f);
    list.setBounds(card.reduced(6.0f).toNearestInt());
}

void PresetBrowser::paint(juce::Graphics& g)
{
    g.fillAll(colour::surface.withAlpha(0.82f));
    const auto card = cardBounds();
    juce::Path cardPath;
    cardPath.addRoundedRectangle(card, kCardRadius);
    materials::raised(g, cardPath, kElevationCard);
    auto inner = card.reduced(24.0f, 18.0f);
    materials::drawText(g, "Presets", inner.removeFromTop(46.0f).withWidth(110.0f), juce::Justification::centredLeft,
                        colour::textStrong, Face::Title, 18.0f, false);

    juce::Path well;
    well.addRoundedRectangle(list.getBounds().toFloat().expanded(6.0f), kWellRadius);
    materials::inset(g, well, 4.0f);

    materials::drawText(g, juce::String(results.size()) + " presets  -  click to load, double-click to load and close, right-click a user preset to delete",
                        card.reduced(30.0f, 14.0f).removeFromBottom(16.0f), juce::Justification::centredLeft,
                        colour::textDim, Face::Label, 10.0f, false);
}

void PresetBrowser::paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool selected)
{
    if (row < 0 || row >= static_cast<int>(results.size()))
        return;
    const auto& e = presets.library().getEntries()[static_cast<size_t>(results[static_cast<size_t>(row)])];
    auto r = juce::Rectangle<float>(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height)).reduced(4.0f, 2.0f);
    if (selected)
    {
        g.setColour(colour::accent.withAlpha(0.12f));
        g.fillRoundedRectangle(r, 10.0f);
    }
    r.reduce(10.0f, 0.0f);
    materials::drawText(g, e.favourite ? juce::CharPointer_UTF8("\xe2\x98\x85") : juce::CharPointer_UTF8("\xe2\x98\x86"),
                        r.removeFromLeft(24.0f), juce::Justification::centredLeft,
                        e.favourite ? colour::warn : colour::textDim, Face::Label, 14.0f, false);
    materials::drawText(g, e.name, r.removeFromLeft(r.getWidth() * 0.34f), juce::Justification::centredLeft,
                        selected ? colour::accent : colour::textStrong, Face::Title, 13.0f, false);
    materials::drawText(g, e.category, r.removeFromLeft(110.0f), juce::Justification::centredLeft, colour::text);
    materials::drawText(g, e.author + (e.isFactory ? "" : "  (user)"), r.removeFromLeft(170.0f),
                        juce::Justification::centredLeft, colour::textDim, Face::Label, 11.0f, false);
    materials::drawText(g, e.tags.joinIntoString("  "), r, juce::Justification::centredLeft, colour::textDim, Face::Mono,
                        10.0f, false);
}

void PresetBrowser::listBoxItemClicked(int row, const juce::MouseEvent& e)
{
    if (row < 0 || row >= static_cast<int>(results.size()))
        return;
    const int index = results[static_cast<size_t>(row)];
    const auto& entry = presets.library().getEntries()[static_cast<size_t>(index)];
    if (e.mods.isPopupMenu())
    {
        juce::PopupMenu menu;
        menu.addItem(1, entry.favourite ? "Remove from favourites" : "Add to favourites");
        menu.addItem(2, "Delete", !entry.isFactory);
        menu.showMenuAsync(juce::PopupMenu::Options(), [safe = juce::Component::SafePointer<PresetBrowser>(this), index](int r) {
            if (safe == nullptr)
                return;
            auto& lib = safe->presets.library();
            if (r == 1)
                lib.setFavourite(index, !lib.getEntries()[static_cast<size_t>(index)].favourite);
            else if (r == 2)
            {
                lib.remove(index);
                lib.rescan();
            }
            safe->update();
        });
        return;
    }
    // Click on the star toggles the favourite; elsewhere loads.
    if (e.position.x < 44.0f)
    {
        presets.library().setFavourite(index, !entry.favourite);
        update();
        return;
    }
    presets.load(index);
    list.repaint();
}

void PresetBrowser::listBoxItemDoubleClicked(int row, const juce::MouseEvent&)
{
    if (row >= 0 && row < static_cast<int>(results.size()))
    {
        presets.load(results[static_cast<size_t>(row)]);
        hide();
    }
}

void PresetBrowser::returnKeyPressed(int row)
{
    if (row >= 0 && row < static_cast<int>(results.size()))
    {
        presets.load(results[static_cast<size_t>(row)]);
        hide();
    }
}

void PresetBrowser::mouseDown(const juce::MouseEvent& e)
{
    if (!cardBounds().contains(e.position))
        hide();
}

bool PresetBrowser::keyPressed(const juce::KeyPress& k)
{
    if (k == juce::KeyPress::escapeKey)
    {
        hide();
        return true;
    }
    return false;
}
} // namespace nami::ui
