#include "ui/panels/PresetBrowser.h"

namespace nami::ui
{
namespace
{
juce::StringArray categoryTabs()
{
    juce::StringArray names { juce::String("All"), juce::String("Favourites") };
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
    // The dialog is a desktop window: give it the editor's (Kotoba) LookAndFeel.
    if (parent != nullptr)
        dialog->setLookAndFeel(&parent->getLookAndFeel());
    const auto current = processor.capturePreset();
    dialog->addTextEditor("name", current.name.isNotEmpty() ? current.name : "My preset", "Name");
    dialog->addComboBox("category", presetCategories(), "Category");
    if (auto* combo = dialog->getComboBoxComponent("category"))
        combo->setSelectedItemIndex(std::max(0, presetCategories().indexOf(current.category)), juce::dontSendNotification);
    dialog->addTextEditor("author", current.author, "Author");
    dialog->addTextEditor("tags", current.tags.joinIntoString(", "), "Tags (comma separated)");
    dialog->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
    dialog->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    // The modal callback also runs (with 0) when the dialog is deleted with the editor,
    // after this controller is gone: only touch it through a weak reference.
    dialog->enterModalState(true, juce::ModalCallbackFunction::create([weak = juce::WeakReference<PresetController>(this)](int result) {
                                auto* self = weak.get();
                                if (self == nullptr)
                                    return;
                                self->onDialogClosed(result);
                            }),
                            false);
}

void PresetController::onDialogClosed(int result)
{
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
}

// ====================================================================================
PresetBar::PresetBar(NamiProcessor& p, PresetController& c) : processor(p), presets(c)
{
    kotoba::setVariant(save, kotoba::ButtonVariant::ink);
    save.setTooltip("Save the current sound as a user preset");
    fav.onClick = [this] { presets.toggleFavourite(); };
    prev.onClick = [this] { presets.step(-1); };
    next.onClick = [this] { presets.step(1); };
    save.onClick = [this] { presets.saveAs(getTopLevelComponent()); };
    for (juce::Component* b : std::initializer_list<juce::Component*> { &fav, &prev, &next, &save })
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
    fav.setIcon(isFav ? theme::Icon::StarFilled : theme::Icon::Star);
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
    return juce::Rectangle<float>(static_cast<float>(fav.getRight() - 1), 0.0f,
                                  static_cast<float>(prev.getX() - fav.getRight() + 2), static_cast<float>(getHeight()));
}

void PresetBar::resized()
{
    // [star][name ............ v][<][>]  [SAVE]: one ink frame, hairline joints.
    auto b = getLocalBounds();
    const int h = b.getHeight();
    save.setBounds(b.removeFromRight(72));
    b.removeFromRight(kotoba::space::sm);
    next.setBounds(b.removeFromRight(h));
    prev.setBounds(b.removeFromRight(h - 1).withWidth(h));
    fav.setBounds(b.removeFromLeft(h));
}

void PresetBar::paint(juce::Graphics& g)
{
    const auto& p = kotoba::paletteFor(*this);
    const auto r = nameArea();
    g.setColour(isMouseOver(false) ? p.bgHover : p.bg);
    g.fillRect(r);
    g.setColour(p.frame);
    g.drawRect(r, static_cast<float>(kotoba::size::border));

    auto text = r.reduced(static_cast<float>(kotoba::space::md), 0.0f);
    theme::drawIcon(g, theme::Icon::ChevronDown, text.removeFromRight(12.0f), p.text);
    text.removeFromRight(static_cast<float>(kotoba::space::sm));
    if (category.isNotEmpty())
    {
        const auto w = theme::textWidth(*this, category, kotoba::type::caption) + 8.0f;
        theme::drawText(g, *this, category, text.removeFromRight(w), juce::Justification::centredRight, p.textMuted,
                        kotoba::type::caption);
    }
    theme::drawText(g, *this, name, text, juce::Justification::centredLeft, p.text, kotoba::type::body);
}

void PresetBar::mouseUp(const juce::MouseEvent& e)
{
    if (nameArea().contains(e.position) && onOpenBrowser)
        onOpenBrowser();
}

// ====================================================================================
PresetBrowser::PresetBrowser(NamiProcessor& p, PresetController& c)
    : processor(p), presets(c), categories(categoryTabs(), "Category", true)
{
    setVisible(false);
    setWantsKeyboardFocus(true);
    setTitle("Preset browser");

    search.setTextToShowWhenEmpty("Search name, author, tag...", kotoba::paletteFor(*this).textMuted);
    search.setFont(kotoba::fontFor(*this, kotoba::type::body));
    search.setIndents(kotoba::space::md, 9);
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
        showMenu(menu, tagButton, [safe = juce::Component::SafePointer<PresetBrowser>(this), tags](int r) {
            if (safe == nullptr || r <= 0)
                return;
            safe->presets.query.tag = r == 1 ? juce::String() : tags[r - 2];
            safe->tagButton.setButtonText(juce::String("Tag: ") + (r == 1 ? juce::String("any") : tags[r - 2]));
            safe->update();
        });
    };
    saveButton.onClick = [this] { presets.saveAs(getTopLevelComponent()); };
    kotoba::setVariant(saveButton, kotoba::ButtonVariant::ink);
    kotoba::setVariant(close, kotoba::ButtonVariant::ghost);
    close.onClick = [this] { hide(); };

    list.setRowHeight(34);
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
    return juce::Rectangle<float>(std::min(960.0f, b.getWidth() - 40.0f), std::min(640.0f, b.getHeight() - 40.0f))
        .withCentre(b.getCentre());
}

void PresetBrowser::resized()
{
    auto card = cardBounds().reduced(1.0f);
    auto header = card.removeFromTop(static_cast<float>(kotoba::size::pluginHeaderHeight)).reduced(
        static_cast<float>(kotoba::space::lg), 0.0f);
    const float h = static_cast<float>(kotoba::size::controlHeight);
    close.setBounds(header.removeFromRight(h).withSizeKeepingCentre(h, h).toNearestInt());
    header.removeFromRight(static_cast<float>(kotoba::space::sm));
    saveButton.setBounds(header.removeFromRight(140.0f).withSizeKeepingCentre(140.0f, h).toNearestInt());
    header.removeFromRight(static_cast<float>(kotoba::space::md));
    header.removeFromLeft(120.0f); // title
    search.setBounds(header.withSizeKeepingCentre(header.getWidth(), h).toNearestInt());

    card.reduce(static_cast<float>(kotoba::space::lg), 0.0f);
    card.removeFromTop(static_cast<float>(kotoba::space::lg));
    auto filters = card.removeFromTop(static_cast<float>(kotoba::size::controlHeightCompact));
    tagButton.setBounds(filters.removeFromRight(150.0f).toNearestInt());
    filters.removeFromRight(static_cast<float>(kotoba::space::md));
    categories.setBounds(filters.toNearestInt());
    card.removeFromTop(static_cast<float>(kotoba::space::md));
    card.removeFromBottom(40.0f);
    list.setBounds(card.reduced(1.0f).toNearestInt());
}

void PresetBrowser::paint(juce::Graphics& g)
{
    const auto& p = kotoba::paletteFor(*this);
    g.fillAll(p.scrim);
    const auto card = cardBounds();
    g.setColour(p.bg);
    g.fillRect(card);
    g.setColour(p.frame);
    g.drawRect(card, static_cast<float>(kotoba::size::border));

    const auto headerH = static_cast<float>(kotoba::size::pluginHeaderHeight);
    theme::drawText(g, *this, "Presets", card.withHeight(headerH).reduced(static_cast<float>(kotoba::space::lg), 0.0f),
                    juce::Justification::centredLeft, p.text, kotoba::type::heading);
    g.setColour(p.line);
    g.fillRect(card.getX() + 1.0f, card.getY() + headerH, card.getWidth() - 2.0f, 1.0f);

    // List frame and footer.
    g.setColour(p.frame);
    g.drawRect(list.getBounds().toFloat().expanded(1.0f), static_cast<float>(kotoba::size::border));
    auto footer = card.reduced(static_cast<float>(kotoba::space::lg), 0.0f).removeFromBottom(40.0f);
    theme::drawText(g, *this, juce::String(results.size()) + (results.size() == 1 ? " preset" : " presets"),
                    footer.removeFromLeft(90.0f), juce::Justification::centredLeft, p.text, kotoba::type::valueSm);
    theme::drawText(g, *this, "Click to load, double-click to load and close, right-click for favourites and delete",
                    footer, juce::Justification::centredLeft, p.textMuted, kotoba::type::caption);
}

void PresetBrowser::paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool selected)
{
    if (row < 0 || row >= static_cast<int>(results.size()))
        return;
    const auto& p = kotoba::paletteFor(*this);
    const auto& e = presets.library().getEntries()[static_cast<size_t>(results[static_cast<size_t>(row)])];
    auto r = juce::Rectangle<float>(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height));
    if (selected)
    {
        g.setColour(p.bgHover);
        g.fillRect(r);
        g.setColour(p.value);
        g.fillRect(r.withWidth(3.0f));
    }
    g.setColour(p.lineSubtle);
    g.fillRect(r.removeFromBottom(1.0f));
    r.reduce(static_cast<float>(kotoba::space::sm), 0.0f);
    theme::drawIcon(g, e.favourite ? theme::Icon::StarFilled : theme::Icon::Star, r.removeFromLeft(28.0f),
                    e.favourite ? p.text : p.textMuted);
    r.removeFromLeft(8.0f);
    theme::drawText(g, *this, e.name, r.removeFromLeft(r.getWidth() * 0.32f), juce::Justification::centredLeft, p.text,
                    kotoba::type::body);
    theme::drawText(g, *this, e.category, r.removeFromLeft(110.0f), juce::Justification::centredLeft, p.textMuted,
                    kotoba::type::caption);
    theme::drawText(g, *this, e.author + (e.isFactory ? "" : "  (user)"), r.removeFromLeft(180.0f),
                    juce::Justification::centredLeft, p.textMuted, kotoba::type::body);
    theme::drawText(g, *this, e.tags.joinIntoString(juce::String(juce::CharPointer_UTF8("  \xc2\xb7  "))), r,
                    juce::Justification::centredLeft, p.textMuted, kotoba::type::body);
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
        showMenu(menu, list, [safe = juce::Component::SafePointer<PresetBrowser>(this), index](int r) {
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
        }, true);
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
